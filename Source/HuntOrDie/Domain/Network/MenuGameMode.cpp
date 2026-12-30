#include "MenuGameMode.h"
#include "Blueprint/UserWidget.h"
#include "Domain/Network/HuntOrDieSessionSubsystem.h"
#include "Domain/Network/MenuGameState.h"
#include "Domain/Widget/Menu/LanMenuWidget.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "HuntOrDie.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

void AMenuPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (!IsLocalPlayerController())
	{
		return;
	}

	TSubclassOf<UUserWidget> ClassToSpawn = MenuWidgetClass;
	if (ClassToSpawn == nullptr)
	{
		ClassToSpawn = LoadClass<UUserWidget>(nullptr, TEXT("/Game/Domain/Widgets/Menu/WBP_Menu.WBP_Menu_C"));
	}
	if (ClassToSpawn == nullptr)
	{
		ClassToSpawn = ULanMenuWidget::StaticClass();
	}

	if (ClassToSpawn != nullptr)
	{
		MenuWidgetInstance = CreateWidget<UUserWidget>(this, ClassToSpawn);
		if (MenuWidgetInstance != nullptr)
		{
			MenuWidgetInstance->AddToViewport(10);
		}
	}

	FInputModeUIOnly InputMode;
	if (MenuWidgetInstance != nullptr)
	{
		InputMode.SetWidgetToFocus(MenuWidgetInstance->TakeWidget());
	}
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);
	bShowMouseCursor = true;

	if (const UGameInstance* GI = GetGameInstance())
	{
		if (const UHuntOrDieSessionSubsystem* Sub = GI->GetSubsystem<UHuntOrDieSessionSubsystem>())
		{
			ServerSetMenuTeamName(Sub->GetLocalPlayerTeamName());
		}
	}
}

void AMenuPlayerController::ServerSetMenuTeamName_Implementation(const FString& InTeamName)
{
	if (UWorld* World = GetWorld())
	{
		if (AMenuGameMode* MGM = World->GetAuthGameMode<AMenuGameMode>())
		{
			MGM->SetPlayerTeamName(this, InTeamName);
		}
	}
}

void AMenuPlayerController::ServerSetMenuReady_Implementation(bool bReady)
{
	if (UWorld* World = GetWorld())
	{
		if (AMenuGameMode* MGM = World->GetAuthGameMode<AMenuGameMode>())
		{
			MGM->SetPlayerReady(this, bReady);
		}
	}
}

void AMenuPlayerController::ServerCancelMenuLobby_Implementation()
{
	if (UWorld* World = GetWorld())
	{
		if (AMenuGameMode* MGM = World->GetAuthGameMode<AMenuGameMode>())
		{
			MGM->CancelLobby(this);
		}
	}
}

void AMenuPlayerController::ClientOnLobbyCanceled_Implementation()
{
	if (ULanMenuWidget* MenuWidget = Cast<ULanMenuWidget>(MenuWidgetInstance))
	{
		MenuWidget->HandleLobbyCanceledByServer();
	}
	else if (const UGameInstance* GI = GetGameInstance())
	{
		if (UHuntOrDieSessionSubsystem* Sub = GI->GetSubsystem<UHuntOrDieSessionSubsystem>())
		{
			Sub->CancelAndLeaveLobby();
		}
	}
}

AMenuGameMode::AMenuGameMode()
{
	DefaultPawnClass = nullptr;
	HUDClass = nullptr;
	PlayerControllerClass = AMenuPlayerController::StaticClass();
	GameStateClass = AMenuGameState::StaticClass();
	bUseSeamlessTravel = false;
}

void AMenuGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	const bool bHasLobbyOption = UGameplayStatics::HasOption(Options, TEXT("hod_lobby"));
	bool bSubsystemLobby = false;
	if (const UGameInstance* GI = GetGameInstance())
	{
		if (const UHuntOrDieSessionSubsystem* Sub = GI->GetSubsystem<UHuntOrDieSessionSubsystem>())
		{
			bSubsystemLobby = Sub->HasHostActivatedLobby();
		}
	}

	bLobbyExplicitlyActivated = bHasLobbyOption || bSubsystemLobby;

	UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] MenuGameMode::InitGame Map=%s Options=%s NetMode=%d LobbyActivated=%s"),
		*MapName, *Options, GetWorld() ? static_cast<int32>(GetWorld()->GetNetMode()) : -1,
		bLobbyExplicitlyActivated ? TEXT("true") : TEXT("false"));
}

void AMenuGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);

	AMenuGameState* MGS = GetGameState<AMenuGameState>();
	const UWorld* World = GetWorld();
	if (MGS == nullptr || World == nullptr)
	{
		return;
	}

	if (const UGameInstance* GI = GetGameInstance())
	{
		if (const UHuntOrDieSessionSubsystem* Sub = GI->GetSubsystem<UHuntOrDieSessionSubsystem>())
		{
			MGS->LobbyRoomName = Sub->GetPendingRoomName();
			MGS->TargetPlayerCount = Sub->GetConfiguredMaxPlayers();
			MGS->HostLocalIP = Sub->GetLocalIPAddress();
		}
	}

	MGS->bIsLobbyActive = bLobbyExplicitlyActivated;
	MGS->RefreshConnectedPlayersServer();

	const FString PlayerName = (NewPlayer && NewPlayer->PlayerState) ? NewPlayer->PlayerState->GetPlayerName() : TEXT("Unknown");
	const int32 PlayerId = (NewPlayer && NewPlayer->PlayerState) ? NewPlayer->PlayerState->GetPlayerId() : -1;
	UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Lobby PostLogin: Player='%s' (ID=%d), NetMode=%d, Count=%d/%d, LobbyActive=%s"),
		*PlayerName, PlayerId, static_cast<int32>(World->GetNetMode()),
		MGS->PlayerArray.Num(), MGS->TargetPlayerCount, MGS->bIsLobbyActive ? TEXT("true") : TEXT("false"));

	if (!MGS->bIsLobbyActive)
	{
		UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Lobby PostLogin: Host has not clicked Create (Host) yet — skipping countdown/travel."));
		return;
	}

	UpdateLobbyAndMaybeStartCountdown();
}

void AMenuGameMode::Logout(AController* Exiting)
{
	Super::Logout(Exiting);

	if (AMenuGameState* MGS = GetGameState<AMenuGameState>())
	{
		MGS->RefreshConnectedPlayersServer();
		if (MGS->PlayerArray.Num() < MGS->TargetPlayerCount && !bTravelingToMatch)
		{
			if (UWorld* World = GetWorld())
			{
				World->GetTimerManager().ClearTimer(LobbyCountdownTimerHandle);
			}
			MGS->CountdownSeconds = -1;
			MGS->BroadcastLobbyUpdated();
			UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Lobby Logout: player left, countdown canceled (Count=%d/%d)."),
				MGS->PlayerArray.Num(), MGS->TargetPlayerCount);
		}
	}
}

void AMenuGameMode::SetPlayerTeamName(APlayerController* PC, const FString& InTeamName)
{
	AMenuGameState* MGS = GetGameState<AMenuGameState>();
	if (MGS == nullptr || PC == nullptr || PC->PlayerState == nullptr)
	{
		return;
	}

	const FString Sanitized = UHuntOrDieSessionSubsystem::SanitizeAlphanumericTeamName(InTeamName);
	MGS->SetPlayerTeamNameServer(PC->PlayerState, Sanitized);
	UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Lobby TeamName Set: Player='%s' -> TeamName='%s'"),
		*PC->PlayerState->GetPlayerName(), *Sanitized);
}

void AMenuGameMode::SetPlayerReady(APlayerController* PC, bool bReady)
{
	AMenuGameState* MGS = GetGameState<AMenuGameState>();
	if (MGS == nullptr || PC == nullptr || PC->PlayerState == nullptr || !MGS->bIsLobbyActive)
	{
		return;
	}

	MGS->SetPlayerReadyServer(PC->PlayerState, bReady);
	UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Lobby Ready Toggle: Player='%s', Ready=%s, AllReady=%s"),
		*PC->PlayerState->GetPlayerName(),
		bReady ? TEXT("true") : TEXT("false"),
		MGS->AreAllPlayersReady() ? TEXT("true") : TEXT("false"));

	if (!bReady)
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(LobbyCountdownTimerHandle);
			World->GetTimerManager().ClearTimer(LaunchTravelTimerHandle);
		}
		bTravelingToMatch = false;
		MGS->bMatchLaunching = false;
		MGS->CountdownSeconds = -1;
		MGS->BroadcastLobbyUpdated();
		MGS->ForceNetUpdate();
		return;
	}

	UpdateLobbyAndMaybeStartCountdown();
}

void AMenuGameMode::CancelLobby(APlayerController* RequestingPC)
{
	UWorld* World = GetWorld();
	AMenuGameState* MGS = GetGameState<AMenuGameState>();
	if (World == nullptr || MGS == nullptr)
	{
		return;
	}

	World->GetTimerManager().ClearTimer(LobbyCountdownTimerHandle);
	World->GetTimerManager().ClearTimer(LaunchTravelTimerHandle);
	bTravelingToMatch = false;
	MGS->ResetAllReadyStatesServer();

	const FString Requester = (RequestingPC && RequestingPC->PlayerState) ? RequestingPC->PlayerState->GetPlayerName() : TEXT("Unknown");
	UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Lobby Canceled by '%s' -> stepping both players back"), *Requester);

	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (AMenuPlayerController* MPC = Cast<AMenuPlayerController>(It->Get()))
		{
			if (!MPC->IsLocalPlayerController())
			{
				MPC->ClientOnLobbyCanceled();
			}
		}
	}

	if (AMenuPlayerController* HostPC = Cast<AMenuPlayerController>(World->GetFirstPlayerController()))
	{
		HostPC->ClientOnLobbyCanceled();
	}
}

void AMenuGameMode::UpdateLobbyAndMaybeStartCountdown()
{
	AMenuGameState* MGS = GetGameState<AMenuGameState>();
	UWorld* World = GetWorld();
	if (MGS == nullptr || World == nullptr || !MGS->bIsLobbyActive || bTravelingToMatch)
	{
		return;
	}

	if (MGS->PlayerArray.Num() >= MGS->TargetPlayerCount && MGS->AreAllPlayersReady() && MGS->CountdownSeconds < 0)
	{
		MGS->CountdownSeconds = 5;
		MGS->BroadcastLobbyUpdated();
		MGS->ForceNetUpdate();

		UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Lobby Countdown Started (All Ready): %d -> 0 (Players=%d/%d)"),
			MGS->CountdownSeconds, MGS->PlayerArray.Num(), MGS->TargetPlayerCount);

		World->GetTimerManager().SetTimer(
			LobbyCountdownTimerHandle,
			this,
			&AMenuGameMode::HandleCountdownTick,
			1.0f,
			true
		);
	}
}

void AMenuGameMode::HandleCountdownTick()
{
	AMenuGameState* MGS = GetGameState<AMenuGameState>();
	UWorld* World = GetWorld();
	if (MGS == nullptr || World == nullptr)
	{
		return;
	}

	if (MGS->CountdownSeconds > 0)
	{
		MGS->CountdownSeconds -= 1;
		MGS->BroadcastLobbyUpdated();
		MGS->ForceNetUpdate();
		UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Lobby Countdown Tick: %d"), MGS->CountdownSeconds);
	}

	if (MGS->CountdownSeconds <= 0 && !bTravelingToMatch)
	{
		bTravelingToMatch = true;
		World->GetTimerManager().ClearTimer(LobbyCountdownTimerHandle);
		MGS->bMatchLaunching = true;
		MGS->BroadcastLobbyUpdated();
		MGS->ForceNetUpdate();

		UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Lobby Countdown reached 0 -> Showing 'Stay Alive!' then ServerTravel"));
		World->GetTimerManager().SetTimer(
			LaunchTravelTimerHandle,
			this,
			&AMenuGameMode::ExecuteServerTravelToMatch,
			1.0f,
			false
		);
	}
}

void AMenuGameMode::ExecuteServerTravelToMatch()
{
	if (UWorld* World = GetWorld())
	{
		UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] ServerTravel -> /Game/FirstPerson/Lvl_FirstPerson?listen"));
		World->ServerTravel(TEXT("/Game/FirstPerson/Lvl_FirstPerson?listen"));
	}
}
