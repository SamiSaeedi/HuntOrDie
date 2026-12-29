#include "PlayerHUD.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"
#include "Domain/Character/PlayerComponent/InventoryComponent/InventoryComponent.h"
#include "Domain/Network/HuntOrDieSessionSubsystem.h"
#include "Domain/Widget/HUD/DeathRespawnWidget/DeathRespawnWidget.h"
#include "Domain/Widget/HUD/PauseMenuWidget/PauseMenuWidget.h"
#include "Domain/Widget/HUD/RadialWheelWidget/RadialWheelWidget.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HuntOrDie.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

APlayerHUD::APlayerHUD()
{
	static ConstructorHelpers::FClassFinder<UUserWidget> InGameWidgetFinder(TEXT("/Game/Domain/Widgets/Widget/WBP_InGame.WBP_InGame_C"));
	if (InGameWidgetFinder.Succeeded())
	{
		InGameWidgetClass = InGameWidgetFinder.Class;
	}

	static ConstructorHelpers::FClassFinder<UUserWidget> SausageDeliveryHUDWidgetFinder(TEXT("/Game/Domain/Widgets/Widget/WBP_SausageDeliveryHUD.WBP_SausageDeliveryHUD_C"));
	if (SausageDeliveryHUDWidgetFinder.Succeeded())
	{
		SausageDeliveryHUDWidgetClass = SausageDeliveryHUDWidgetFinder.Class;
	}

	DeathRespawnWidgetClass = UDeathRespawnWidget::StaticClass();
	PauseMenuWidgetClass = UPauseMenuWidget::StaticClass();
	RadialWheelWidgetClass = URadialWheelWidget::StaticClass();

	static ConstructorHelpers::FClassFinder<UPauseMenuWidget> PauseFinder(TEXT("/Game/Domain/Widgets/Widget/WBP_PauseMenu.WBP_PauseMenu_C"));
	if (PauseFinder.Succeeded())
	{
		PauseMenuWidgetClass = PauseFinder.Class;
	}

	static ConstructorHelpers::FClassFinder<URadialWheelWidget> WheelFinder(TEXT("/Game/Domain/Widgets/Widget/WBP_RadialWheel.WBP_RadialWheel_C"));
	if (WheelFinder.Succeeded())
	{
		RadialWheelWidgetClass = WheelFinder.Class;
	}
}

void APlayerHUD::BeginPlay()
{
	Super::BeginPlay();

	if (APlayerController* OwningPlayerController = GetOwningPlayerController())
	{
		OwningPlayerController->OnPossessedPawnChanged.AddUniqueDynamic(this, &APlayerHUD::HandlePossessedPawnChanged);
		RebuildGameplayHUDWidgets(true);
	}
}

void APlayerHUD::RebuildGameplayHUDWidgets(bool bStartVisible)
{
	APlayerController* OwningPlayerController = GetOwningPlayerController();
	if (OwningPlayerController == nullptr)
	{
		return;
	}

	if (IsValid(InGameWidget))
	{
		InGameWidget->RemoveFromParent();
		InGameWidget = nullptr;
	}

	if (IsValid(SausageDeliveryHUDWidget))
	{
		SausageDeliveryHUDWidget->RemoveFromParent();
		SausageDeliveryHUDWidget = nullptr;
	}

	const ESlateVisibility InitialVis = bStartVisible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed;

	if (InGameWidgetClass)
	{
		InGameWidget = CreateWidget<UUserWidget>(OwningPlayerController, InGameWidgetClass);
		if (InGameWidget)
		{
			InGameWidget->AddToViewport();
			InGameWidget->SetVisibility(InitialVis);
			HideLegacyLinearHotbar(InGameWidget);
		}
	}

	if (SausageDeliveryHUDWidgetClass)
	{
		SausageDeliveryHUDWidget = CreateWidget<UUserWidget>(OwningPlayerController, SausageDeliveryHUDWidgetClass);
		if (SausageDeliveryHUDWidget)
		{
			SausageDeliveryHUDWidget->AddToViewport();
			SausageDeliveryHUDWidget->SetVisibility(InitialVis);
		}
	}

	if (!IsValid(RadialWheelWidget))
	{
		TSubclassOf<URadialWheelWidget> WheelClass = RadialWheelWidgetClass ? RadialWheelWidgetClass : TSubclassOf<URadialWheelWidget>(URadialWheelWidget::StaticClass());
		RadialWheelWidget = CreateWidget<URadialWheelWidget>(OwningPlayerController, WheelClass);
		if (RadialWheelWidget)
		{
			RadialWheelWidget->AddToViewport(30);
			RadialWheelWidget->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	if (IsValid(RadialWheelWidget))
	{
		RadialWheelWidget->BindToPawn(OwningPlayerController->GetPawn());
	}
}

void APlayerHUD::HideLegacyLinearHotbar(UUserWidget* TargetInGameWidget)
{
	if (!IsValid(TargetInGameWidget) || TargetInGameWidget->WidgetTree == nullptr)
	{
		return;
	}

	TargetInGameWidget->WidgetTree->ForEachWidget([](UWidget* Widget)
	{
		if (Widget != nullptr)
		{
			const FString Name = Widget->GetName();
			if (Name.Contains(TEXT("Hotbar")) || Name.Contains(TEXT("SlotBox")) || Name.Contains(TEXT("InventoryBox")))
			{
				Widget->SetVisibility(ESlateVisibility::Collapsed);
			}
		}
	});
}

void APlayerHUD::HandlePossessedPawnChanged(APawn* OldPawn, APawn* NewPawn)
{
	if (NewPawn == nullptr || OldPawn == NewPawn)
	{
		return;
	}

	const UWorld* World = GetWorld();
	const bool bBannerActive = (World != nullptr && World->GetTimerManager().IsTimerActive(RespawnBannerTimerHandle));
	const bool bDeathScreenVisible = IsValid(DeathRespawnWidget) && DeathRespawnWidget->GetVisibility() == ESlateVisibility::Visible && !bBannerActive;
	const bool bShouldBeVisible = !bBannerActive && !bDeathScreenVisible;

	RebuildGameplayHUDWidgets(bShouldBeVisible);

	const UInventoryComponent* NewInv = NewPawn->FindComponentByClass<UInventoryComponent>();
	UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] PlayerHUD Rebind: OldPawn='%s' -> NewPawn='%s', NewInventory='%s', Visible=%s"),
		*GetNameSafe(OldPawn),
		*GetNameSafe(NewPawn),
		*GetNameSafe(NewInv),
		bShouldBeVisible ? TEXT("true") : TEXT("false"));
}

void APlayerHUD::SetGameplayHUDVisible(bool bVisible)
{
	const ESlateVisibility TargetVis = bVisible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed;
	if (IsValid(InGameWidget))
	{
		InGameWidget->SetVisibility(TargetVis);
	}
	if (IsValid(SausageDeliveryHUDWidget))
	{
		SausageDeliveryHUDWidget->SetVisibility(TargetVis);
	}
}

void APlayerHUD::ShowDeathCountdown(int32 SecondsRemaining)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RespawnBannerTimerHandle);
	}

	SetGameplayHUDVisible(false);

	if (!IsValid(DeathRespawnWidget))
	{
		if (APlayerController* OwningPC = GetOwningPlayerController())
		{
			TSubclassOf<UDeathRespawnWidget> ClassToSpawn = DeathRespawnWidgetClass ? DeathRespawnWidgetClass : TSubclassOf<UDeathRespawnWidget>(UDeathRespawnWidget::StaticClass());
			DeathRespawnWidget = CreateWidget<UDeathRespawnWidget>(OwningPC, ClassToSpawn);
			if (DeathRespawnWidget)
			{
				DeathRespawnWidget->AddToViewport(50);
			}
		}
	}

	if (IsValid(DeathRespawnWidget))
	{
		DeathRespawnWidget->ShowDeathCountdown(SecondsRemaining);
	}
}

void APlayerHUD::ShowRespawnedAndRestoreHUD(float BannerDuration)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RespawnBannerTimerHandle);
		World->GetTimerManager().SetTimer(
			RespawnBannerTimerHandle,
			this,
			&APlayerHUD::FinishRespawnBanner,
			FMath::Max(0.5f, BannerDuration),
			false
		);
	}

	if (IsValid(DeathRespawnWidget))
	{
		DeathRespawnWidget->ShowRespawnedMessage();
	}
	else
	{
		SetGameplayHUDVisible(true);
	}
}

void APlayerHUD::FinishRespawnBanner()
{
	if (IsValid(DeathRespawnWidget))
	{
		DeathRespawnWidget->HideDeathScreen();
	}
	SetGameplayHUDVisible(true);
}

void APlayerHUD::TogglePauseMenu()
{
	APlayerController* OwningPC = GetOwningPlayerController();
	if (OwningPC == nullptr)
	{
		return;
	}

	if (IsRadialWheelOpen())
	{
		CloseRadialWheel(false);
	}

	if (!IsValid(PauseMenuWidget))
	{
		TSubclassOf<UPauseMenuWidget> PauseClass = PauseMenuWidgetClass ? PauseMenuWidgetClass : TSubclassOf<UPauseMenuWidget>(UPauseMenuWidget::StaticClass());
		PauseMenuWidget = CreateWidget<UPauseMenuWidget>(OwningPC, PauseClass);
		if (PauseMenuWidget)
		{
			PauseMenuWidget->AddToViewport(45);
			PauseMenuWidget->SetVisibility(ESlateVisibility::Collapsed);
			PauseMenuWidget->OnResumeRequested.AddUniqueDynamic(this, &APlayerHUD::HandlePauseResumeRequested);
		}
	}

	if (!IsValid(PauseMenuWidget))
	{
		return;
	}

	const bool bOpening = (PauseMenuWidget->GetVisibility() != ESlateVisibility::Visible);
	if (bOpening)
	{
		PauseMenuWidget->ResetToMainView();
		PauseMenuWidget->SetVisibility(ESlateVisibility::Visible);
		FInputModeGameAndUI InputMode;
		InputMode.SetWidgetToFocus(PauseMenuWidget->TakeWidget());
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		OwningPC->SetInputMode(InputMode);
		OwningPC->bShowMouseCursor = true;
		OwningPC->SetIgnoreMoveInput(true);
		OwningPC->SetIgnoreLookInput(true);
		UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] PauseMenu OPENED"));
	}
	else
	{
		HandlePauseResumeRequested();
	}
}

void APlayerHUD::HandlePauseResumeRequested()
{
	APlayerController* OwningPC = GetOwningPlayerController();
	if (IsValid(PauseMenuWidget))
	{
		PauseMenuWidget->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (OwningPC != nullptr)
	{
		FInputModeGameOnly InputMode;
		OwningPC->SetInputMode(InputMode);
		OwningPC->bShowMouseCursor = false;
		OwningPC->SetIgnoreMoveInput(false);
		OwningPC->SetIgnoreLookInput(false);
	}
	UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] PauseMenu CLOSED (Resume)"));
}

bool APlayerHUD::IsPauseMenuOpen() const
{
	return IsValid(PauseMenuWidget) && PauseMenuWidget->GetVisibility() == ESlateVisibility::Visible;
}

void APlayerHUD::OpenRadialWheel()
{
	APlayerController* OwningPC = GetOwningPlayerController();
	if (OwningPC == nullptr || IsPauseMenuOpen())
	{
		return;
	}

	if (!IsValid(RadialWheelWidget))
	{
		TSubclassOf<URadialWheelWidget> WheelClass = RadialWheelWidgetClass ? RadialWheelWidgetClass : TSubclassOf<URadialWheelWidget>(URadialWheelWidget::StaticClass());
		RadialWheelWidget = CreateWidget<URadialWheelWidget>(OwningPC, WheelClass);
		if (RadialWheelWidget)
		{
			RadialWheelWidget->AddToViewport(30);
			RadialWheelWidget->BindToPawn(OwningPC->GetPawn());
		}
	}

	if (IsValid(RadialWheelWidget))
	{
		RadialWheelWidget->OpenWheel();
		FInputModeGameAndUI InputMode;
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::LockInFullscreen);
		OwningPC->SetInputMode(InputMode);
		OwningPC->bShowMouseCursor = true;
		OwningPC->SetIgnoreLookInput(true);
		UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] RadialWheel OPENED"));
	}
}

void APlayerHUD::CloseRadialWheel(bool bConfirmHovered)
{
	APlayerController* OwningPC = GetOwningPlayerController();
	if (IsValid(RadialWheelWidget))
	{
		RadialWheelWidget->CloseWheel(bConfirmHovered);
	}
	if (OwningPC != nullptr && !IsPauseMenuOpen())
	{
		FInputModeGameOnly InputMode;
		OwningPC->SetInputMode(InputMode);
		OwningPC->bShowMouseCursor = false;
		OwningPC->SetIgnoreLookInput(false);
	}
	UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] RadialWheel CLOSED (Confirm=%s)"), bConfirmHovered ? TEXT("true") : TEXT("false"));
}

bool APlayerHUD::IsRadialWheelOpen() const
{
	return IsValid(RadialWheelWidget) && RadialWheelWidget->GetVisibility() == ESlateVisibility::Visible;
}

void APlayerHUD::ShowPlayerLeftNotice(const FString& Message)
{
	PlayerLeftMessageCached = Message;
	PlayerLeftCountdownSeconds = 3;

	if (APlayerController* OwningPC = GetOwningPlayerController())
	{
		if (!IsValid(PlayerLeftToastWidget))
		{
			PlayerLeftToastWidget = CreateWidget<UUserWidget>(OwningPC, UDeathRespawnWidget::StaticClass());
			if (PlayerLeftToastWidget)
			{
				PlayerLeftToastWidget->AddToViewport(60);
			}
		}

		if (IsValid(PlayerLeftToastWidget))
		{
			if (UTextBlock* Title = Cast<UTextBlock>(PlayerLeftToastWidget->GetWidgetFromName(TEXT("DeathTitleText"))))
			{
				Title->SetText(FText::FromString(PlayerLeftMessageCached));
				Title->SetColorAndOpacity(FSlateColor(FLinearColor(0.95f, 0.78f, 0.25f, 1.f)));
			}
			if (UTextBlock* Sub = Cast<UTextBlock>(PlayerLeftToastWidget->GetWidgetFromName(TEXT("DeathCountdownText"))))
			{
				Sub->SetVisibility(ESlateVisibility::Visible);
				Sub->SetText(FText::FromString(FString::Printf(TEXT("Returning to Main Menu in %d..."), PlayerLeftCountdownSeconds)));
			}
			PlayerLeftToastWidget->SetVisibility(ESlateVisibility::Visible);
		}
	}

	UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] PlayerLeft Countdown Started: '%s' -> 3..0"), *PlayerLeftMessageCached);

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PlayerLeftToastTimerHandle);
		World->GetTimerManager().SetTimer(
			PlayerLeftToastTimerHandle,
			this,
			&APlayerHUD::HandlePlayerLeftCountdownTick,
			1.0f,
			true
		);
	}
}

void APlayerHUD::HandlePlayerLeftCountdownTick()
{
	--PlayerLeftCountdownSeconds;
	UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] PlayerLeft Countdown Tick: %d"), FMath::Max(0, PlayerLeftCountdownSeconds));

	if (IsValid(PlayerLeftToastWidget))
	{
		if (UTextBlock* Sub = Cast<UTextBlock>(PlayerLeftToastWidget->GetWidgetFromName(TEXT("DeathCountdownText"))))
		{
			Sub->SetText(FText::FromString(FString::Printf(TEXT("Returning to Main Menu in %d..."), FMath::Max(0, PlayerLeftCountdownSeconds))));
		}
	}

	if (PlayerLeftCountdownSeconds <= 0)
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(PlayerLeftToastTimerHandle);
		}
		if (const UGameInstance* GI = GetGameInstance())
		{
			if (UHuntOrDieSessionSubsystem* Sub = GI->GetSubsystem<UHuntOrDieSessionSubsystem>())
			{
				Sub->CancelAndLeaveLobby();
				return;
			}
		}
		UGameplayStatics::OpenLevel(GetWorld(), FName(TEXT("/Game/FirstPerson/Maps/Menu")), true);
	}
}
