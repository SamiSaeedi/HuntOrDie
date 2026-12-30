#include "HuntOrDieGameState.h"
#include "Engine/World.h"
#include "HuntOrDie.h"
#include "HuntOrDieGameMode.h"
#include "HuntOrDiePlayerState.h"
#include "Net/UnrealNetwork.h"

AHuntOrDieGameState::AHuntOrDieGameState()
{
	bReplicates = true;
}

void AHuntOrDieGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AHuntOrDieGameState, TeamAScore);
	DOREPLIFETIME(AHuntOrDieGameState, TeamBScore);
	DOREPLIFETIME(AHuntOrDieGameState, RemainingMatchSeconds);
	DOREPLIFETIME(AHuntOrDieGameState, TargetSausagesPerPlayer);
	DOREPLIFETIME(AHuntOrDieGameState, OvertimeCount);
	DOREPLIFETIME(AHuntOrDieGameState, bIsMatchOver);
	DOREPLIFETIME(AHuntOrDieGameState, WinningTeam);
	DOREPLIFETIME(AHuntOrDieGameState, MatchAnnouncement);
}

void AHuntOrDieGameState::AddTeamScoreServer(EHuntOrDieTeam Team, int32 Amount)
{
	if (!HasAuthority() || Amount <= 0 || bIsMatchOver)
	{
		return;
	}

	if (Team == EHuntOrDieTeam::TeamA)
	{
		TeamAScore += Amount;
		OnRep_TeamAScore();
		ForceNetUpdate();
	}
	else if (Team == EHuntOrDieTeam::TeamB)
	{
		TeamBScore += Amount;
		OnRep_TeamBScore();
		ForceNetUpdate();
	}

	if (Team != EHuntOrDieTeam::None && GetTeamScore(Team) >= TargetSausagesPerPlayer)
	{
		if (UWorld* World = GetWorld())
		{
			if (AHuntOrDieGameMode* HDGM = World->GetAuthGameMode<AHuntOrDieGameMode>())
			{
				UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Target %d Sausages Reached by %s -> Ending Match!"),
					TargetSausagesPerPlayer, Team == EHuntOrDieTeam::TeamA ? TEXT("TeamA") : TEXT("TeamB"));
				HDGM->EndMatchWithWinner(Team);
			}
		}
	}
}

int32 AHuntOrDieGameState::GetTeamScore(EHuntOrDieTeam Team) const
{
	if (Team == EHuntOrDieTeam::TeamA)
	{
		return TeamAScore;
	}
	if (Team == EHuntOrDieTeam::TeamB)
	{
		return TeamBScore;
	}
	return 0;
}

int32 AHuntOrDieGameState::GetTeamPlayerCount(EHuntOrDieTeam Team) const
{
	int32 Count = 0;
	for (APlayerState* PS : PlayerArray)
	{
		if (const AHuntOrDiePlayerState* HDPS = Cast<AHuntOrDiePlayerState>(PS))
		{
			if (HDPS->GetTeam() == Team)
			{
				++Count;
			}
		}
	}
	return Count;
}

TArray<AHuntOrDiePlayerState*> AHuntOrDieGameState::GetPlayersOnTeam(EHuntOrDieTeam Team) const
{
	TArray<AHuntOrDiePlayerState*> Result;
	for (APlayerState* PS : PlayerArray)
	{
		if (AHuntOrDiePlayerState* HDPS = Cast<AHuntOrDiePlayerState>(PS))
		{
			if (HDPS->GetTeam() == Team)
			{
				Result.Add(HDPS);
			}
		}
	}
	return Result;
}

void AHuntOrDieGameState::OnRep_TeamAScore()
{
	OnTeamScoreChanged.Broadcast(EHuntOrDieTeam::TeamA, TeamAScore);
}

void AHuntOrDieGameState::OnRep_TeamBScore()
{
	OnTeamScoreChanged.Broadcast(EHuntOrDieTeam::TeamB, TeamBScore);
}

void AHuntOrDieGameState::OnRep_MatchStateChanged()
{
	OnMatchStateChanged.Broadcast();
}

void AHuntOrDieGameState::SetMatchConfigServer(int32 InitialSeconds, int32 InTargetSausagesPerPlayer)
{
	if (!HasAuthority())
	{
		return;
	}

	RemainingMatchSeconds = FMath::Max(0, InitialSeconds);
	TargetSausagesPerPlayer = FMath::Max(1, InTargetSausagesPerPlayer);
	OvertimeCount = 0;
	bIsMatchOver = false;
	WinningTeam = EHuntOrDieTeam::None;
	MatchAnnouncement.Reset();
	OnRep_MatchStateChanged();
	ForceNetUpdate();
}

void AHuntOrDieGameState::SetRemainingMatchSecondsServer(int32 NewSeconds)
{
	if (!HasAuthority())
	{
		return;
	}

	RemainingMatchSeconds = FMath::Max(0, NewSeconds);
	OnRep_MatchStateChanged();
}

void AHuntOrDieGameState::TriggerOvertimeServer(int32 OvertimeSeconds, int32 NewOvertimeCount)
{
	if (!HasAuthority())
	{
		return;
	}

	RemainingMatchSeconds = FMath::Max(1, OvertimeSeconds);
	OvertimeCount = NewOvertimeCount;
	MatchAnnouncement = FString::Printf(TEXT("Match Tied! +1 Minute Overtime Added (OT #%d)"), OvertimeCount);
	OnRep_MatchStateChanged();
	ForceNetUpdate();
}

void AHuntOrDieGameState::FinishMatchServer(EHuntOrDieTeam Winner)
{
	if (!HasAuthority())
	{
		return;
	}

	bIsMatchOver = true;
	RemainingMatchSeconds = 0;
	WinningTeam = Winner;
	if (Winner == EHuntOrDieTeam::TeamA)
	{
		MatchAnnouncement = TEXT("Team A Wins!");
	}
	else if (Winner == EHuntOrDieTeam::TeamB)
	{
		MatchAnnouncement = TEXT("Team B Wins!");
	}
	else
	{
		MatchAnnouncement = TEXT("Match Over!");
	}
	OnRep_MatchStateChanged();
	ForceNetUpdate();
}
