#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Domain/Team/TeamTypes.h"
#include "SausageDeliveryHUDWidget.generated.h"

class AHuntOrDieGameState;
class AHuntOrDiePlayerState;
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

protected:
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ScoreSummaryText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MatchAnnouncementText;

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

	void TryBindStateSources();
	void RefreshScoreDisplay();
	void EnsureAnnouncementWidget();
	void HideOvertimeAnnouncement();
};
