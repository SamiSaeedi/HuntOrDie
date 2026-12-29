#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "PlayerHUD.generated.h"

class UDeathRespawnWidget;
class UPauseMenuWidget;
class URadialWheelWidget;
class UUserWidget;

UCLASS()
class HUNTORDIE_API APlayerHUD : public AHUD
{
	GENERATED_BODY()

public:
	APlayerHUD();

	UFUNCTION(BlueprintCallable, Category = "UI|Death")
	void ShowDeathCountdown(int32 SecondsRemaining);

	UFUNCTION(BlueprintCallable, Category = "UI|Death")
	void ShowRespawnedAndRestoreHUD(float BannerDuration = 2.0f);

	UFUNCTION(BlueprintCallable, Category = "UI|Pause")
	void TogglePauseMenu();

	UFUNCTION(BlueprintPure, Category = "UI|Pause")
	bool IsPauseMenuOpen() const;

	UFUNCTION(BlueprintCallable, Category = "UI|RadialWheel")
	void OpenRadialWheel();

	UFUNCTION(BlueprintCallable, Category = "UI|RadialWheel")
	void CloseRadialWheel(bool bConfirmHovered);

	UFUNCTION(BlueprintPure, Category = "UI|RadialWheel")
	bool IsRadialWheelOpen() const;

	UFUNCTION(BlueprintCallable, Category = "UI|Network")
	void ShowPlayerLeftNotice(const FString& Message);

protected:
	virtual void BeginPlay() override;

	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UUserWidget> InGameWidgetClass;

	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UUserWidget> SausageDeliveryHUDWidgetClass;

	UPROPERTY(EditDefaultsOnly, Category = "UI|Death")
	TSubclassOf<UDeathRespawnWidget> DeathRespawnWidgetClass;

	UPROPERTY(EditDefaultsOnly, Category = "UI|Pause")
	TSubclassOf<UPauseMenuWidget> PauseMenuWidgetClass;

	UPROPERTY(EditDefaultsOnly, Category = "UI|RadialWheel")
	TSubclassOf<URadialWheelWidget> RadialWheelWidgetClass;

	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> InGameWidget;

	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> SausageDeliveryHUDWidget;

	UPROPERTY(Transient)
	TObjectPtr<UDeathRespawnWidget> DeathRespawnWidget;

	UPROPERTY(Transient)
	TObjectPtr<UPauseMenuWidget> PauseMenuWidget;

	UPROPERTY(Transient)
	TObjectPtr<URadialWheelWidget> RadialWheelWidget;

	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> PlayerLeftToastWidget;

	FTimerHandle RespawnBannerTimerHandle;
	FTimerHandle PlayerLeftToastTimerHandle;
	int32 PlayerLeftCountdownSeconds = 3;
	FString PlayerLeftMessageCached;

	void SetGameplayHUDVisible(bool bVisible);
	void FinishRespawnBanner();
	void HandlePlayerLeftCountdownTick();
	void RebuildGameplayHUDWidgets(bool bStartVisible);
	void HideLegacyLinearHotbar(UUserWidget* TargetInGameWidget);

	UFUNCTION()
	void HandlePauseResumeRequested();

	UFUNCTION()
	void HandlePossessedPawnChanged(APawn* OldPawn, APawn* NewPawn);
};
