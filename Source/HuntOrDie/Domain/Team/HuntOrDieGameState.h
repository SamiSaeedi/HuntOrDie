#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "TeamTypes.h"
#include "HuntOrDieGameState.generated.h"

class AHuntOrDiePlayerState;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnTeamScoreChanged, EHuntOrDieTeam, Team, int32, NewScore);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMatchStateChanged);

/**
 * Replicated GameState tracking total sausage scores per team,
 * match timer, sausage target, overtime, and winner announcement.
 */
UCLASS()
class HUNTORDIE_API AHuntOrDieGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	AHuntOrDieGameState();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server-authoritative score increment for a team. */
	void AddTeamScoreServer(EHuntOrDieTeam Team, int32 Amount);

	void SetMatchConfigServer(int32 InitialSeconds, int32 InTargetSausagesPerPlayer);
	void SetRemainingMatchSecondsServer(int32 NewSeconds);
	void TriggerOvertimeServer(int32 OvertimeSeconds, int32 NewOvertimeCount);
	void FinishMatchServer(EHuntOrDieTeam Winner);

	UFUNCTION(BlueprintPure, Category = "Score")
	int32 GetTeamScore(EHuntOrDieTeam Team) const;

	UFUNCTION(BlueprintPure, Category = "Match")
	int32 GetRemainingMatchSeconds() const { return RemainingMatchSeconds; }

	UFUNCTION(BlueprintPure, Category = "Match")
	int32 GetTargetSausagesPerPlayer() const { return TargetSausagesPerPlayer; }

	UFUNCTION(BlueprintPure, Category = "Match")
	int32 GetOvertimeCount() const { return OvertimeCount; }

	UFUNCTION(BlueprintPure, Category = "Match")
	bool IsMatchOver() const { return bIsMatchOver; }

	UFUNCTION(BlueprintPure, Category = "Match")
	EHuntOrDieTeam GetWinningTeam() const { return WinningTeam; }

	UFUNCTION(BlueprintPure, Category = "Match")
	const FString& GetMatchAnnouncement() const { return MatchAnnouncement; }

	UFUNCTION(BlueprintPure, Category = "Team")
	int32 GetTeamPlayerCount(EHuntOrDieTeam Team) const;

	UFUNCTION(BlueprintPure, Category = "Team")
	TArray<AHuntOrDiePlayerState*> GetPlayersOnTeam(EHuntOrDieTeam Team) const;

	UPROPERTY(BlueprintAssignable, Category = "Score|Events")
	FOnTeamScoreChanged OnTeamScoreChanged;

	UPROPERTY(BlueprintAssignable, Category = "Match|Events")
	FOnMatchStateChanged OnMatchStateChanged;

protected:
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_TeamAScore, Category = "Score")
	int32 TeamAScore = 0;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_TeamBScore, Category = "Score")
	int32 TeamBScore = 0;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_MatchStateChanged, Category = "Match")
	int32 RemainingMatchSeconds = 600;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_MatchStateChanged, Category = "Match")
	int32 TargetSausagesPerPlayer = 15;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_MatchStateChanged, Category = "Match")
	int32 OvertimeCount = 0;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_MatchStateChanged, Category = "Match")
	bool bIsMatchOver = false;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_MatchStateChanged, Category = "Match")
	EHuntOrDieTeam WinningTeam = EHuntOrDieTeam::None;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_MatchStateChanged, Category = "Match")
	FString MatchAnnouncement;

	UFUNCTION()
	void OnRep_TeamAScore();

	UFUNCTION()
	void OnRep_TeamBScore();

	UFUNCTION()
	void OnRep_MatchStateChanged();
};
