// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Domain/Team/TeamTypes.h"
#include "GameFramework/GameModeBase.h"
#include "HuntOrDieGameMode.generated.h"

/**
 *  GameMode handling balanced team assignment and camp-based spawning.
 */
UCLASS(abstract)
class AHuntOrDieGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AHuntOrDieGameMode();

	virtual void BeginPlay() override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;

	/** Starts a server-authoritative 3..0 respawn countdown for a dead player. */
	void NotifyPlayerDied(AController* DeadController);

	/** Debug/test helper to jump remaining match time on the server. */
	void DebugSetRemainingMatchSecondsServer(int32 Seconds);

	/** Ends the match immediately with Winner and replicates announcement to all clients. */
	void EndMatchWithWinner(EHuntOrDieTeam Winner);

protected:
	struct FRespawnEntry
	{
		FTimerHandle TimerHandle;
		int32 SecondsRemaining = 3;
	};

	TMap<TWeakObjectPtr<AController>, FRespawnEntry> ActiveRespawns;

	void HandleRespawnCountdownTick(TWeakObjectPtr<AController> ControllerPtr);
	void RespawnDeadPlayer(AController* Controller);

	/** Default match duration in seconds (600s = 10 minutes). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Match", meta = (ClampMin = "5"))
	int32 MatchDurationSeconds = 600;

	/** Overtime duration added on a tie (60s = 1 minute). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Match", meta = (ClampMin = "5"))
	int32 OvertimeDurationSeconds = 60;

	/** Target number of sausages required to win the match. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Match", meta = (ClampMin = "1"))
	int32 TargetSausagesPerPlayer = 5;

	FTimerHandle MatchTimerHandle;
	int32 OvertimeCount = 0;

	void HandleMatchTimerTick();

	/** Configurable even match size (2, 4, or 6). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Match", meta = (ClampMin = "2", ClampMax = "6"))
	int32 MaxPlayers = 2;

	/** Assigns Host -> TeamA, first client -> TeamB, and distributes extra players evenly/randomly. */
	EHuntOrDieTeam AssignBalancedTeam(APlayerController* NewPlayer);
};



