#include "MenuGameState.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"

AMenuGameState::AMenuGameState()
{
	bReplicates = true;
}

void AMenuGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AMenuGameState, bIsLobbyActive);
	DOREPLIFETIME(AMenuGameState, LobbyRoomName);
	DOREPLIFETIME(AMenuGameState, HostLocalIP);
	DOREPLIFETIME(AMenuGameState, TargetPlayerCount);
	DOREPLIFETIME(AMenuGameState, ConnectedPlayerNames);
	DOREPLIFETIME(AMenuGameState, ConnectedPlayerReadyStates);
	DOREPLIFETIME(AMenuGameState, LastJoinedAnnouncement);
	DOREPLIFETIME(AMenuGameState, bMatchLaunching);
	DOREPLIFETIME(AMenuGameState, CountdownSeconds);
}

void AMenuGameState::SetPlayerTeamNameServer(APlayerState* PS, const FString& SanitizedTeamName)
{
	if (!HasAuthority() || PS == nullptr)
	{
		return;
	}

	const FString CleanName = SanitizedTeamName.IsEmpty() ? TEXT("Player") : SanitizedTeamName;
	ServerPlayerTeamNames.Add(PS, CleanName);
	if (!ServerPlayerReadyMap.Contains(PS))
	{
		ServerPlayerReadyMap.Add(PS, false);
	}

	if (PlayerArray.Num() > 1 && PlayerArray[0] != PS)
	{
		LastJoinedAnnouncement = FString::Printf(TEXT("%s joined!"), *CleanName);
	}

	RefreshConnectedPlayersServer();
}

void AMenuGameState::SetPlayerReadyServer(APlayerState* PS, bool bReady)
{
	if (!HasAuthority() || PS == nullptr)
	{
		return;
	}

	ServerPlayerReadyMap.Add(PS, bReady);
	RefreshConnectedPlayersServer();
}

void AMenuGameState::ResetAllReadyStatesServer()
{
	if (!HasAuthority())
	{
		return;
	}

	for (auto& Pair : ServerPlayerReadyMap)
	{
		Pair.Value = false;
	}
	bMatchLaunching = false;
	CountdownSeconds = -1;
	RefreshConnectedPlayersServer();
}

bool AMenuGameState::AreAllPlayersReady() const
{
	if (ConnectedPlayerReadyStates.Num() < TargetPlayerCount)
	{
		return false;
	}

	for (bool bReady : ConnectedPlayerReadyStates)
	{
		if (!bReady)
		{
			return false;
		}
	}
	return true;
}

void AMenuGameState::RefreshConnectedPlayersServer()
{
	if (!HasAuthority())
	{
		return;
	}

	ConnectedPlayerNames.Reset();
	ConnectedPlayerReadyStates.Reset();

	for (int32 i = 0; i < PlayerArray.Num(); ++i)
	{
		if (APlayerState* PS = PlayerArray[i])
		{
			FString Name = ServerPlayerTeamNames.FindRef(PS);
			if (Name.IsEmpty())
			{
				Name = PS->GetPlayerName().IsEmpty()
					? FString::Printf(TEXT("Team%d"), i + 1)
					: PS->GetPlayerName();
			}
			const bool bReady = ServerPlayerReadyMap.FindRef(PS);
			ConnectedPlayerNames.Add(Name);
			ConnectedPlayerReadyStates.Add(bReady);
		}
	}

	BroadcastLobbyUpdated();
	ForceNetUpdate();
}

void AMenuGameState::OnRep_LobbyState()
{
	BroadcastLobbyUpdated();
}

void AMenuGameState::BroadcastLobbyUpdated()
{
	OnLobbyStateUpdated.Broadcast();
}
