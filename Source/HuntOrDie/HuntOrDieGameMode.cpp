// Copyright Epic Games, Inc. All Rights Reserved.

#include "HuntOrDieGameMode.h"
#include "Domain/Network/HuntOrDieSessionSubsystem.h"
#include "Domain/Team/HuntOrDieGameState.h"
#include "Domain/Team/HuntOrDiePlayerState.h"
#include "Domain/Widget/HUD/PlayerHUD/PlayerHUD.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "HuntOrDie.h"
#include "HuntOrDiePlayerController.h"
#include "TimerManager.h"

AHuntOrDieGameMode::AHuntOrDieGameMode()
{
	HUDClass = APlayerHUD::StaticClass();
	PlayerStateClass = AHuntOrDiePlayerState::StaticClass();
	GameStateClass = AHuntOrDieGameState::StaticClass();
}

void AHuntOrDieGameMode::BeginPlay()
{
	Super::BeginPlay();

	OvertimeCount = 0;
	if (AHuntOrDieGameState* HDGS = GetGameState<AHuntOrDieGameState>())
	{
		HDGS->SetMatchConfigServer(MatchDurationSeconds, TargetSausagesPerPlayer);
	}

	UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Match Started: Duration=%ds, OvertimeDuration=%ds, TargetSausagesPerPlayer=%d"),
		MatchDurationSeconds, OvertimeDurationSeconds, TargetSausagesPerPlayer);

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			MatchTimerHandle,
			this,
			&AHuntOrDieGameMode::HandleMatchTimerTick,
			1.0f,
			true
		);
	}
}

void AHuntOrDieGameMode::PostLogin(APlayerController* NewPlayer)
{
	AssignBalancedTeam(NewPlayer);
	Super::PostLogin(NewPlayer);
}

void AHuntOrDieGameMode::Logout(AController* Exiting)
{
	Super::Logout(Exiting);

	if (!HasAuthority() || Exiting == nullptr)
	{
		return;
	}

	FString PlayerName = Exiting->PlayerState ? Exiting->PlayerState->GetPlayerName() : GetNameSafe(Exiting);
	if (const AHuntOrDiePlayerState* HDPS = Exiting->GetPlayerState<AHuntOrDiePlayerState>())
	{
		if (!HDPS->GetChosenDisplayName().IsEmpty())
		{
			PlayerName = HDPS->GetChosenDisplayName();
		}
	}

	const FString LeaveMsg = FString::Printf(TEXT("%s left the game."), *PlayerName);
	UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Player Left: %s"), *LeaveMsg);

	if (UWorld* World = GetWorld())
	{
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			if (AHuntOrDiePlayerController* RemainingPC = Cast<AHuntOrDiePlayerController>(It->Get()))
			{
				if (RemainingPC != Exiting)
				{
					RemainingPC->ClientNotifyPlayerLeft(LeaveMsg);
				}
			}
		}
	}
}

EHuntOrDieTeam AHuntOrDieGameMode::AssignBalancedTeam(APlayerController* NewPlayer)
{
	if (NewPlayer == nullptr)
	{
		return EHuntOrDieTeam::None;
	}

	AHuntOrDiePlayerState* HDPS = NewPlayer->GetPlayerState<AHuntOrDiePlayerState>();
	if (HDPS == nullptr)
	{
		return EHuntOrDieTeam::None;
	}

	if (HDPS->GetTeam() != EHuntOrDieTeam::None)
	{
		return HDPS->GetTeam();
	}

	EHuntOrDieTeam AssignedTeam = EHuntOrDieTeam::TeamA;
	if (NewPlayer->IsLocalPlayerController())
	{
		AssignedTeam = EHuntOrDieTeam::TeamA;
	}
	else if (const AHuntOrDieGameState* HDGS = GetGameState<AHuntOrDieGameState>())
	{
		const int32 TeamACount = HDGS->GetTeamPlayerCount(EHuntOrDieTeam::TeamA);
		const int32 TeamBCount = HDGS->GetTeamPlayerCount(EHuntOrDieTeam::TeamB);
		if (TeamACount < TeamBCount)
		{
			AssignedTeam = EHuntOrDieTeam::TeamA;
		}
		else if (TeamBCount < TeamACount)
		{
			AssignedTeam = EHuntOrDieTeam::TeamB;
		}
		else
		{
			AssignedTeam = FMath::RandBool() ? EHuntOrDieTeam::TeamA : EHuntOrDieTeam::TeamB;
		}
	}

	HDPS->SetTeamServer(AssignedTeam);
	const FString Reason = NewPlayer->IsLocalPlayerController() ? TEXT("Host (LocalPlayer)") : TEXT("Joining Client / Balanced");
	UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Lvl_FirstPerson PostLogin: Player='%s', PlayerStateClass='%s', PlayerStateObj='%s', AssignedTeam=%s, Reason=%s"),
		*HDPS->GetPlayerName(),
		*GetNameSafe(HDPS->GetClass()),
		*GetNameSafe(HDPS),
		AssignedTeam == EHuntOrDieTeam::TeamA ? TEXT("TeamA") : TEXT("TeamB"),
		*Reason);

	return AssignedTeam;
}

AActor* AHuntOrDieGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	if (Player != nullptr)
	{
		if (AHuntOrDiePlayerState* HDPS = Player->GetPlayerState<AHuntOrDiePlayerState>())
		{
			if (HDPS->GetTeam() == EHuntOrDieTeam::None)
			{
				if (APlayerController* PC = Cast<APlayerController>(Player))
				{
					AssignBalancedTeam(PC);
				}
			}

			const EHuntOrDieTeam Team = HDPS->GetTeam();
			if (Team != EHuntOrDieTeam::None)
			{
				const FName DesiredTag = (Team == EHuntOrDieTeam::TeamA) ? FName(TEXT("TeamA")) : FName(TEXT("TeamB"));
				TArray<AActor*> MatchingStarts;
				for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
				{
					APlayerStart* Start = *It;
					if (Start != nullptr && Start->PlayerStartTag == DesiredTag)
					{
						MatchingStarts.Add(Start);
					}
				}

				if (MatchingStarts.Num() > 0)
				{
					AActor* Chosen = MatchingStarts[FMath::RandRange(0, MatchingStarts.Num() - 1)];
					UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] ChoosePlayerStart: Player='%s', AssignedTeam=%s, ChosenStart='%s', Tag='%s', Loc=%s"),
						*HDPS->GetPlayerName(),
						Team == EHuntOrDieTeam::TeamA ? TEXT("TeamA") : TEXT("TeamB"),
						*GetNameSafe(Chosen),
						*DesiredTag.ToString(),
						*Chosen->GetActorLocation().ToString());
					return Chosen;
				}
			}
		}
	}

	AActor* Fallback = Super::ChoosePlayerStart_Implementation(Player);
	UE_LOG(LogHuntOrDie, Warning, TEXT("[HOD-TRACE] ChoosePlayerStart: FALLBACK used for '%s' -> Start='%s', Loc=%s"),
		*GetNameSafe(Player), *GetNameSafe(Fallback), Fallback ? *Fallback->GetActorLocation().ToString() : TEXT("None"));
	return Fallback;
}

void AHuntOrDieGameMode::NotifyPlayerDied(AController* DeadController)
{
	if (!HasAuthority() || DeadController == nullptr)
	{
		return;
	}

	if (ActiveRespawns.Contains(DeadController))
	{
		return;
	}

	UWorld* World = GetWorld();
	if (World == nullptr)
	{
		return;
	}

	FRespawnEntry& Entry = ActiveRespawns.Add(DeadController);
	Entry.SecondsRemaining = 3;

	const FString PlayerName = DeadController->PlayerState ? DeadController->PlayerState->GetPlayerName() : GetNameSafe(DeadController);
	UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Respawn Countdown Start: Player='%s', Remaining=%d"), *PlayerName, Entry.SecondsRemaining);

	if (AHuntOrDiePlayerController* HDPC = Cast<AHuntOrDiePlayerController>(DeadController))
	{
		HDPC->ClientOnPlayerDied(Entry.SecondsRemaining);
	}

	const FTimerDelegate TickDelegate = FTimerDelegate::CreateUObject(
		this,
		&AHuntOrDieGameMode::HandleRespawnCountdownTick,
		TWeakObjectPtr<AController>(DeadController)
	);
	World->GetTimerManager().SetTimer(Entry.TimerHandle, TickDelegate, 1.0f, true);
}

void AHuntOrDieGameMode::HandleRespawnCountdownTick(TWeakObjectPtr<AController> ControllerPtr)
{
	UWorld* World = GetWorld();
	AController* DeadController = ControllerPtr.Get();
	if (World == nullptr || DeadController == nullptr)
	{
		if (FRespawnEntry* StaleEntry = ActiveRespawns.Find(ControllerPtr))
		{
			if (World != nullptr)
			{
				World->GetTimerManager().ClearTimer(StaleEntry->TimerHandle);
			}
			ActiveRespawns.Remove(ControllerPtr);
		}
		return;
	}

	FRespawnEntry* Entry = ActiveRespawns.Find(ControllerPtr);
	if (Entry == nullptr)
	{
		return;
	}

	--Entry->SecondsRemaining;
	const FString PlayerName = DeadController->PlayerState ? DeadController->PlayerState->GetPlayerName() : GetNameSafe(DeadController);
	UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Respawn Countdown Tick: Player='%s', Remaining=%d"), *PlayerName, Entry->SecondsRemaining);

	if (Entry->SecondsRemaining > 0)
	{
		if (AHuntOrDiePlayerController* HDPC = Cast<AHuntOrDiePlayerController>(DeadController))
		{
			HDPC->ClientUpdateDeathCountdown(Entry->SecondsRemaining);
		}
		return;
	}

	World->GetTimerManager().ClearTimer(Entry->TimerHandle);
	ActiveRespawns.Remove(ControllerPtr);
	RespawnDeadPlayer(DeadController);
}

void AHuntOrDieGameMode::RespawnDeadPlayer(AController* Controller)
{
	if (!HasAuthority() || Controller == nullptr)
	{
		return;
	}

	const FString PlayerName = Controller->PlayerState ? Controller->PlayerState->GetPlayerName() : GetNameSafe(Controller);
	UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Respawning Player='%s'"), *PlayerName);

	if (APawn* OldPawn = Controller->GetPawn())
	{
		Controller->UnPossess();
		OldPawn->SetLifeSpan(5.0f);
	}

	RestartPlayer(Controller);

	if (AHuntOrDiePlayerController* HDPC = Cast<AHuntOrDiePlayerController>(Controller))
	{
		HDPC->ClientOnPlayerRespawned();
	}
}

void AHuntOrDieGameMode::HandleMatchTimerTick()
{
	AHuntOrDieGameState* HDGS = GetGameState<AHuntOrDieGameState>();
	if (HDGS == nullptr || HDGS->IsMatchOver())
	{
		return;
	}

	const int32 NewRemaining = HDGS->GetRemainingMatchSeconds() - 1;
	HDGS->SetRemainingMatchSecondsServer(NewRemaining);

	if (NewRemaining > 0)
	{
		return;
	}

	const int32 ScoreA = HDGS->GetTeamScore(EHuntOrDieTeam::TeamA);
	const int32 ScoreB = HDGS->GetTeamScore(EHuntOrDieTeam::TeamB);
	UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Match Timer Reached 0: TeamAScore=%d, TeamBScore=%d, OvertimeCount=%d"),
		ScoreA, ScoreB, OvertimeCount);

	if (ScoreA > ScoreB)
	{
		EndMatchWithWinner(EHuntOrDieTeam::TeamA);
	}
	else if (ScoreB > ScoreA)
	{
		EndMatchWithWinner(EHuntOrDieTeam::TeamB);
	}
	else
	{
		++OvertimeCount;
		HDGS->TriggerOvertimeServer(OvertimeDurationSeconds, OvertimeCount);
		UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Match Tied (%d vs %d) -> Overtime #%d started (+%ds)!"),
			ScoreA, ScoreB, OvertimeCount, OvertimeDurationSeconds);
	}
}

void AHuntOrDieGameMode::EndMatchWithWinner(EHuntOrDieTeam Winner)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(MatchTimerHandle);
	}

	if (AHuntOrDieGameState* HDGS = GetGameState<AHuntOrDieGameState>())
	{
		HDGS->FinishMatchServer(Winner);
		UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Match Winner Announced: %s (TeamAScore=%d, TeamBScore=%d, Overtimes=%d)"),
			Winner == EHuntOrDieTeam::TeamA ? TEXT("TeamA") : TEXT("TeamB"),
			HDGS->GetTeamScore(EHuntOrDieTeam::TeamA),
			HDGS->GetTeamScore(EHuntOrDieTeam::TeamB),
			OvertimeCount);
	}
}

void AHuntOrDieGameMode::DebugSetRemainingMatchSecondsServer(int32 Seconds)
{
	if (!HasAuthority())
	{
		return;
	}

	if (AHuntOrDieGameState* HDGS = GetGameState<AHuntOrDieGameState>())
	{
		const int32 Clamped = FMath::Max(1, Seconds);
		HDGS->SetRemainingMatchSecondsServer(Clamped);
		UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] DebugSetRemainingMatchSeconds: %ds"), Clamped);
	}
}
