#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Domain/Team/TeamTypes.h"
#include "HuntOrDieCharacter.h"
#include "SausageDeliveryHUDWidget.generated.h"

class AHuntOrDieGameState;
class AHuntOrDiePlayerState;
class UBorder;
class UPlayerAttribute;
class UTextBlock;

/**
 * C++ base class for WBP_SausageDeliveryHUD.
 * Binds directly to AHuntOrDiePlayerState (individual count + team)
 * and AHuntOrDieGameState (TeamA & TeamB scores) for full multiplayer replication.
 */
UCLASS()
class HUNTORDIE_API USausageDeliveryHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual void NativeDestruct() override;

	UFUNCTION(BlueprintPure, Category = "Score")
	EHuntOrDieTeam GetMyTeam() const;

	UFUNCTION(BlueprintPure, Category = "Score")
	int32 GetMyDeliveredSausages() const;

	UFUNCTION(BlueprintPure, Category = "Score")
	int32 GetTeamAScore() const;

	UFUNCTION(BlueprintPure, Category = "Score")
	int32 GetTeamBScore() const;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DamageFlash", meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float MaxDamageFlashOpacity = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DamageFlash", meta = (ClampMin = "0.05"))
	float DamageFlashFadeDuration = 0.75f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DrinkFeedback", meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float MaxHealFlashOpacity = 0.32f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DrinkFeedback", meta = (ClampMin = "0.05"))
	float HealFlashFadeDuration = 0.75f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DrinkFeedback", meta = (ClampMin = "0.2"))
	float DrinkToastDuration = 1.75f;

protected:
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ScoreSummaryText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MatchTimerText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> OwnTeamNameText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> OwnTeamScoreText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> EnemyTeamNameText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> EnemyTeamScoreText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MatchAnnouncementText;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> DamageFlashBorder;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> HealFlashBorder;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DrinkToastText;

	float DamageFlashAlpha = 0.f;
	float HealFlashAlpha = 0.f;
	float DrinkToastElapsed = -1.f;
	TWeakObjectPtr<UPlayerAttribute> BoundAttribute;
	TWeakObjectPtr<AHuntOrDieCharacter> BoundCharacter;
	TWeakObjectPtr<APawn> BoundPawn;

	FTimerHandle AnnouncementHideTimerHandle;
	FString LastAnnouncementDisplayed;

	TWeakObjectPtr<AHuntOrDiePlayerState> BoundPlayerState;
	TWeakObjectPtr<AHuntOrDieGameState> BoundGameState;

	UFUNCTION()
	void HandleTeamChanged(EHuntOrDieTeam NewTeam);

	UFUNCTION()
	void HandlePlayerScoreChanged(int32 NewDeliveredCount);

	UFUNCTION()
	void HandleTeamScoreChanged(EHuntOrDieTeam Team, int32 NewScore);

	UFUNCTION()
	void HandleMatchStateChanged();

	UFUNCTION()
	void HandleLocalDamageTaken(float DamageAmount);

	UFUNCTION()
	void HandleLocalDrinkFeedback(EDrinkFeedbackType DrinkType, float Amount);

	void TryBindStateSources();
	void TryBindLocalAttribute();
	void RefreshScoreDisplay();
	void EnsureFrostedMatchHUD();
	void EnsureAnnouncementWidget();
	void HideOvertimeAnnouncement();
};
