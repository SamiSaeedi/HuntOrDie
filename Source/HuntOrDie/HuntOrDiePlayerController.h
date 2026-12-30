// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "HuntOrDiePlayerController.generated.h"

class UAudioComponent;
class UInputMappingContext;
class UUserWidget;

/**
 *  Simple first person Player Controller
 *  Manages the input mapping context.
 *  Overrides the Player Camera Manager class.
 */
UCLASS(abstract, config="Game")
class HUNTORDIE_API AHuntOrDiePlayerController : public APlayerController
{
	GENERATED_BODY()
	
public:

	/** Constructor */
	AHuntOrDiePlayerController();

	UFUNCTION(Client, Reliable)
	void ClientOnPlayerDied(int32 InitialCountdownSeconds);

	UFUNCTION(Client, Reliable)
	void ClientUpdateDeathCountdown(int32 SecondsRemaining);

	UFUNCTION(Client, Reliable)
	void ClientOnPlayerRespawned();

	UFUNCTION(Client, Reliable)
	void ClientNotifyPlayerLeft(const FString& Message);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input|UI")
	FKey PauseMenuKey = EKeys::Escape;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input|UI")
	FKey RadialWheelKey = EKeys::Tab;

	UFUNCTION(Server, Reliable)
	void ServerSetChosenDisplayName(const FString& InDisplayName);

	/** Console test command: type `KillSelf` in the console (~) to trigger death & respawn. */
	UFUNCTION(Exec)
	void KillSelf();

	UFUNCTION(Server, Reliable)
	void ServerKillSelf();

	/** Console test command: type `SetMatchTime 3` in the console (~) to jump timer to 3s. */
	UFUNCTION(Exec)
	void SetMatchTime(int32 Seconds);

	UFUNCTION(Server, Reliable)
	void ServerSetMatchTime(int32 Seconds);

protected:

	/** Input Mapping Contexts */
	UPROPERTY(EditAnywhere, Category="Input|Input Mappings")
	TArray<UInputMappingContext*> DefaultMappingContexts;

	/** Input Mapping Contexts */
	UPROPERTY(EditAnywhere, Category="Input|Input Mappings")
	TArray<UInputMappingContext*> MobileExcludedMappingContexts;

	/** Mobile controls widget to spawn */
	UPROPERTY(EditAnywhere, Category="Input|Touch Controls")
	TSubclassOf<UUserWidget> MobileControlsWidgetClass;

	/** Pointer to the mobile controls widget */
	UPROPERTY()
	TObjectPtr<UUserWidget> MobileControlsWidget;

	/** If true, the player will use UMG touch controls even if not playing on mobile platforms */
	UPROPERTY(EditAnywhere, Config, Category = "Input|Touch Controls")
	bool bForceTouchControls = false;

	/** Gameplay initialization */
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> GameplayMusicComponent = nullptr;

	/** Input mapping context setup */
	virtual void SetupInputComponent() override;

	/** Returns true if the player should use UMG touch controls */
	bool ShouldUseTouchControls() const;

	void OnPauseKeyPressed();
	void OnRadialWheelPressed();
	void OnRadialWheelReleased();
};
