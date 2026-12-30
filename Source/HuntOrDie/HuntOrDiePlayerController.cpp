// Copyright Epic Games, Inc. All Rights Reserved.


#include "HuntOrDiePlayerController.h"
#include "Components/AudioComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Engine/LocalPlayer.h"
#include "InputMappingContext.h"
#include "HuntOrDieCameraManager.h"
#include "Blueprint/UserWidget.h"
#include "Domain/Character/PlayerComponent/PlayerCombatComponent/PlayerCombatComponent.h"
#include "Domain/Network/HuntOrDieSessionSubsystem.h"
#include "Domain/Team/HuntOrDiePlayerState.h"
#include "Domain/Widget/HUD/PlayerHUD/PlayerHUD.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HuntOrDie.h"
#include "HuntOrDieGameMode.h"
#include "Widgets/Input/SVirtualJoystick.h"

AHuntOrDiePlayerController::AHuntOrDiePlayerController()
{
	// set the player camera manager class
	PlayerCameraManagerClass = AHuntOrDieCameraManager::StaticClass();
}

void AHuntOrDiePlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (IsLocalPlayerController())
	{
		FInputModeGameOnly InputMode;
		SetInputMode(InputMode);
		bShowMouseCursor = false;

		if (const UGameInstance* GI = GetGameInstance())
		{
			if (const UHuntOrDieSessionSubsystem* Sub = GI->GetSubsystem<UHuntOrDieSessionSubsystem>())
			{
				ServerSetChosenDisplayName(Sub->GetLocalPlayerTeamName());
			}
		}

		if (GameplayMusicComponent == nullptr)
		{
			if (USoundBase* GameMusic = LoadObject<USoundBase>(nullptr, TEXT("/Game/Meusick/white_records-dark-gladiator-epic-background-music-for-video-stories-37-second-490015.white_records-dark-gladiator-epic-background-music-for-video-stories-37-second-490015")))
			{
				GameplayMusicComponent = UGameplayStatics::SpawnSound2D(this, GameMusic, 0.447f);
			}
		}
	}

	// only spawn touch controls on local player controllers
	if (IsLocalPlayerController() && ShouldUseTouchControls())
	{
		// spawn the mobile controls widget
		MobileControlsWidget = CreateWidget<UUserWidget>(this, MobileControlsWidgetClass);

		if (MobileControlsWidget)
		{
			// add the controls to the player screen
			MobileControlsWidget->AddToPlayerScreen(0);

		} else {

			UE_LOG(LogHuntOrDie, Error, TEXT("Could not spawn mobile controls widget."));

		}

	}
}

void AHuntOrDiePlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (GameplayMusicComponent != nullptr)
	{
		GameplayMusicComponent->Stop();
		GameplayMusicComponent = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void AHuntOrDiePlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	// only add IMCs for local player controllers
	if (IsLocalPlayerController())
	{
		// Add Input Mapping Context
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			for (UInputMappingContext* CurrentContext : DefaultMappingContexts)
			{
				Subsystem->AddMappingContext(CurrentContext, 0);
			}

			// only add these IMCs if we're not using mobile touch input
			if (!ShouldUseTouchControls())
			{
				for (UInputMappingContext* CurrentContext : MobileExcludedMappingContexts)
				{
					Subsystem->AddMappingContext(CurrentContext, 0);
				}
			}
		}
	}

	if (IsLocalPlayerController() && InputComponent != nullptr)
	{
		FInputKeyBinding& PauseBinding = InputComponent->BindKey(PauseMenuKey, IE_Pressed, this, &AHuntOrDiePlayerController::OnPauseKeyPressed);
		PauseBinding.bConsumeInput = true;

		FInputKeyBinding& WheelPressBinding = InputComponent->BindKey(RadialWheelKey, IE_Pressed, this, &AHuntOrDiePlayerController::OnRadialWheelPressed);
		WheelPressBinding.bConsumeInput = true;

		FInputKeyBinding& WheelReleaseBinding = InputComponent->BindKey(RadialWheelKey, IE_Released, this, &AHuntOrDiePlayerController::OnRadialWheelReleased);
		WheelReleaseBinding.bConsumeInput = true;
	}
}

bool AHuntOrDiePlayerController::ShouldUseTouchControls() const
{
	// are we on a mobile platform? Should we force touch?
	return SVirtualJoystick::ShouldDisplayTouchInterface() || bForceTouchControls;
}

void AHuntOrDiePlayerController::ClientOnPlayerDied_Implementation(int32 InitialCountdownSeconds)
{
	SetIgnoreMoveInput(true);
	SetIgnoreLookInput(true);

	if (APlayerHUD* PlayerHUD = GetHUD<APlayerHUD>())
	{
		PlayerHUD->ShowDeathCountdown(InitialCountdownSeconds);
	}
}

void AHuntOrDiePlayerController::ClientUpdateDeathCountdown_Implementation(int32 SecondsRemaining)
{
	if (APlayerHUD* PlayerHUD = GetHUD<APlayerHUD>())
	{
		PlayerHUD->ShowDeathCountdown(SecondsRemaining);
	}
}

void AHuntOrDiePlayerController::ClientOnPlayerRespawned_Implementation()
{
	ResetIgnoreMoveInput();
	ResetIgnoreLookInput();
	SetIgnoreMoveInput(false);
	SetIgnoreLookInput(false);

	FInputModeGameOnly InputMode;
	SetInputMode(InputMode);
	bShowMouseCursor = false;

	if (APlayerHUD* PlayerHUD = GetHUD<APlayerHUD>())
	{
		PlayerHUD->ShowRespawnedAndRestoreHUD(2.0f);
	}
}

void AHuntOrDiePlayerController::ClientNotifyPlayerLeft_Implementation(const FString& Message)
{
	if (APlayerHUD* PlayerHUD = GetHUD<APlayerHUD>())
	{
		PlayerHUD->ShowPlayerLeftNotice(Message);
	}
}

void AHuntOrDiePlayerController::OnPauseKeyPressed()
{
	if (APlayerHUD* PlayerHUD = GetHUD<APlayerHUD>())
	{
		PlayerHUD->TogglePauseMenu();
	}
}

void AHuntOrDiePlayerController::OnRadialWheelPressed()
{
	if (APlayerHUD* PlayerHUD = GetHUD<APlayerHUD>())
	{
		if (!PlayerHUD->IsPauseMenuOpen())
		{
			PlayerHUD->OpenRadialWheel();
		}
	}
}

void AHuntOrDiePlayerController::ServerSetChosenDisplayName_Implementation(const FString& InDisplayName)
{
	if (AHuntOrDiePlayerState* HDPS = GetPlayerState<AHuntOrDiePlayerState>())
	{
		HDPS->SetChosenDisplayNameServer(InDisplayName);
	}
}

void AHuntOrDiePlayerController::OnRadialWheelReleased()
{
	if (APlayerHUD* PlayerHUD = GetHUD<APlayerHUD>())
	{
		if (PlayerHUD->IsRadialWheelOpen())
		{
			PlayerHUD->CloseRadialWheel(true);
		}
	}
}

void AHuntOrDiePlayerController::KillSelf()
{
	ServerKillSelf();
}

void AHuntOrDiePlayerController::ServerKillSelf_Implementation()
{
	if (APawn* ControlledPawn = GetPawn())
	{
		if (UPlayerCombatComponent* Combat = ControlledPawn->FindComponentByClass<UPlayerCombatComponent>())
		{
			UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] KillSelf invoked on '%s'"), *GetNameSafe(ControlledPawn));
			Combat->Die();
		}
	}
}

void AHuntOrDiePlayerController::SetMatchTime(int32 Seconds)
{
	ServerSetMatchTime(Seconds);
}

void AHuntOrDiePlayerController::ServerSetMatchTime_Implementation(int32 Seconds)
{
	if (UWorld* World = GetWorld())
	{
		if (AHuntOrDieGameMode* GM = World->GetAuthGameMode<AHuntOrDieGameMode>())
		{
			GM->DebugSetRemainingMatchSecondsServer(Seconds);
		}
	}
}
