#pragma once

#include "CoreMinimal.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "OnlineSessionSettings.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "HuntOrDieSessionSubsystem.generated.h"

USTRUCT(BlueprintType)
struct FHuntOrDieLanSessionInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "LAN")
	int32 SessionIndex = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "LAN")
	FString RoomName;

	UPROPERTY(BlueprintReadOnly, Category = "LAN")
	FString HostIP;

	UPROPERTY(BlueprintReadOnly, Category = "LAN")
	int32 CurrentPlayers = 0;

	UPROPERTY(BlueprintReadOnly, Category = "LAN")
	int32 MaxPlayers = 2;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnLanSessionsFound, const TArray<FHuntOrDieLanSessionInfo>&, Sessions);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnLanStatusChanged, const FString&, StatusMessage);

/**
 * Lightweight GameInstanceSubsystem managing OnlineSubsystemNull LAN sessions,
 * Local IP lookup, ServerTravel, and direct IP fallback.
 */
UCLASS()
class HUNTORDIE_API UHuntOrDieSessionSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	UFUNCTION(BlueprintCallable, Category = "LAN")
	void HostLanSession(const FString& RoomName, int32 MaxPlayers = 2);

	UFUNCTION(BlueprintCallable, Category = "LAN")
	void FindLanSessions();

	UFUNCTION(BlueprintCallable, Category = "LAN")
	void JoinLanSession(int32 SessionIndex);

	UFUNCTION(BlueprintCallable, Category = "LAN")
	void JoinByDirectIP(const FString& IPAddress);

	UFUNCTION(BlueprintPure, Category = "LAN")
	FString GetLocalIPAddress() const;

	UFUNCTION(BlueprintPure, Category = "LAN")
	int32 GetConfiguredMaxPlayers() const { return ConfiguredMaxPlayers; }

	UFUNCTION(BlueprintPure, Category = "LAN")
	const FString& GetPendingRoomName() const { return PendingRoomName; }

	UFUNCTION(BlueprintPure, Category = "LAN")
	bool HasHostActivatedLobby() const { return bHasHostActivatedLobby; }

	UFUNCTION(BlueprintPure, Category = "LAN")
	bool IsHostingLobby() const { return bIsLocalHost || bHasHostActivatedLobby; }

	UFUNCTION(BlueprintCallable, Category = "LAN")
	void SetLocalPlayerTeamName(const FString& InTeamName);

	UFUNCTION(BlueprintPure, Category = "LAN")
	const FString& GetLocalPlayerTeamName() const { return LocalPlayerTeamName; }

	UFUNCTION(BlueprintCallable, Category = "LAN")
	void CancelAndLeaveLobby();

	static FString SanitizeAlphanumericTeamName(const FString& RawInput);

	UPROPERTY(BlueprintAssignable, Category = "LAN|Events")
	FOnLanSessionsFound OnLanSessionsFound;

	UPROPERTY(BlueprintAssignable, Category = "LAN|Events")
	FOnLanStatusChanged OnLanStatusChanged;

protected:
	int32 ConfiguredMaxPlayers = 2;
	FString PendingRoomName = TEXT("HuntOrDie Room");
	int32 PendingMaxPlayers = 2;
	FString LocalPlayerTeamName = TEXT("Team1");
	bool bPendingCreateAfterDestroy = false;
	bool bHasHostActivatedLobby = false;
	bool bIsLocalHost = false;
	bool bAwaitingCreateSessionComplete = false;
	bool bAwaitingFindSessionsComplete = false;
	bool bAwaitingJoinSessionComplete = false;

	FString GetWorldTraceTag() const;

	TSharedPtr<FOnlineSessionSearch> SessionSearch;
	TArray<FHuntOrDieLanSessionInfo> LastFoundSessions;

	FDelegateHandle CreateSessionCompleteHandle;
	FDelegateHandle DestroySessionCompleteHandle;
	FDelegateHandle FindSessionsCompleteHandle;
	FDelegateHandle JoinSessionCompleteHandle;
	FDelegateHandle NetworkFailureHandle;
	FTimerHandle DirectConnectTimeoutHandle;
	FString PendingDirectIP;

	void OnCreateSessionComplete(FName SessionName, bool bWasSuccessful);
	void OnDestroySessionComplete(FName SessionName, bool bWasSuccessful);
	void OnFindSessionsComplete(bool bWasSuccessful);
	void OnJoinSessionComplete(FName SessionName, EOnJoinSessionCompleteResult::Type Result);
	void HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString);
	void HandleDirectConnectTimeout();

	static bool IsValidIPv4WithOptionalPort(const FString& InAddress, FString& OutNormalizedAddress);

	IOnlineSessionPtr GetSessionInterface() const;
	void InternalCreateSession();
};
