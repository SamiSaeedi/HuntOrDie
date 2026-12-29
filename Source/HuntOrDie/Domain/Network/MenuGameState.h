#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "MenuGameState.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnLobbyStateUpdated);

/**
 * Replicated lobby state on the Menu level (tracks room info, connected players, and 3->0 countdown).
 */
UCLASS()
class HUNTORDIE_API AMenuGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	AMenuGameState();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_LobbyState, Category = "Lobby")
	bool bIsLobbyActive = false;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_LobbyState, Category = "Lobby")
	FString LobbyRoomName = TEXT("HuntOrDie Room");

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_LobbyState, Category = "Lobby")
	FString HostLocalIP;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_LobbyState, Category = "Lobby")
	int32 TargetPlayerCount = 2;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_LobbyState, Category = "Lobby")
	TArray<FString> ConnectedPlayerNames;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_LobbyState, Category = "Lobby")
	TArray<bool> ConnectedPlayerReadyStates;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_LobbyState, Category = "Lobby")
	FString LastJoinedAnnouncement;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_LobbyState, Category = "Lobby")
	bool bMatchLaunching = false;

	/** -1 while waiting for players/ready; 5..0 during countdown. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_LobbyState, Category = "Lobby")
	int32 CountdownSeconds = -1;

	UPROPERTY(BlueprintAssignable, Category = "Lobby|Events")
	FOnLobbyStateUpdated OnLobbyStateUpdated;

	void SetPlayerTeamNameServer(APlayerState* PS, const FString& SanitizedTeamName);
	void SetPlayerReadyServer(APlayerState* PS, bool bReady);
	void ResetAllReadyStatesServer();
	bool AreAllPlayersReady() const;
	void RefreshConnectedPlayersServer();
	void BroadcastLobbyUpdated();

protected:
	TMap<TWeakObjectPtr<APlayerState>, FString> ServerPlayerTeamNames;
	TMap<TWeakObjectPtr<APlayerState>, bool> ServerPlayerReadyMap;

	UFUNCTION()
	void OnRep_LobbyState();
};
