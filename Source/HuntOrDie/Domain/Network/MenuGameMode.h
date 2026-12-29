#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "MenuGameMode.generated.h"

class UUserWidget;

UCLASS()
class HUNTORDIE_API AMenuPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	UFUNCTION(Server, Reliable)
	void ServerSetMenuTeamName(const FString& InTeamName);

	UFUNCTION(Server, Reliable)
	void ServerSetMenuReady(bool bReady);

	UFUNCTION(Server, Reliable)
	void ServerCancelMenuLobby();

	UFUNCTION(Client, Reliable)
	void ClientOnLobbyCanceled();

	UUserWidget* GetMenuWidgetInstance() const { return MenuWidgetInstance; }

protected:
	virtual void BeginPlay() override;

	UPROPERTY(EditDefaultsOnly, Category = "Menu")
	TSubclassOf<UUserWidget> MenuWidgetClass;

	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> MenuWidgetInstance;
};

UCLASS()
class HUNTORDIE_API AMenuGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AMenuGameMode();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;

	void SetPlayerTeamName(APlayerController* PC, const FString& InTeamName);
	void SetPlayerReady(APlayerController* PC, bool bReady);
	void CancelLobby(APlayerController* RequestingPC);

protected:
	FTimerHandle LobbyCountdownTimerHandle;
	FTimerHandle LaunchTravelTimerHandle;
	bool bTravelingToMatch = false;
	bool bLobbyExplicitlyActivated = false;

	void UpdateLobbyAndMaybeStartCountdown();
	void HandleCountdownTick();
	void ExecuteServerTravelToMatch();
};
