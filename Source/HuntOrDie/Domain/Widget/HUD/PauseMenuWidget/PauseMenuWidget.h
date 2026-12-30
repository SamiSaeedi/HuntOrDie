#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PauseMenuWidget.generated.h"

class UHuntOrDieMenuButton;
class UOverlay;
class USlider;
class USoundBase;
class UTextBlock;
class UTutorialWidget;
class UVerticalBox;
class UWidget;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnPauseMenuResumeRequested);

/**
 * In-game frosted-glass Pause Menu (Resume, Settings [non-resolution], Exit to Menu).
 */
UCLASS()
class HUNTORDIE_API UPauseMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;

	UFUNCTION(BlueprintCallable, Category = "PauseMenu")
	void ResetToMainView();

	UPROPERTY(BlueprintAssignable, Category = "PauseMenu|Events")
	FOnPauseMenuResumeRequested OnResumeRequested;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PauseMenu|Style")
	TObjectPtr<USoundBase> HoverSound = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PauseMenu|Style")
	FLinearColor FrostedSurfaceColor = FLinearColor(0.05f, 0.05f, 0.08f, 0.82f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PauseMenu|Style")
	FLinearColor PrimaryPurpleAccent = FLinearColor(0.36f, 0.20f, 0.58f, 0.92f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PauseMenu|Style")
	FLinearColor WarningYellowAccent = FLinearColor(0.76f, 0.62f, 0.18f, 0.95f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PauseMenu|Style")
	FLinearColor DangerRedAccent = FLinearColor(0.65f, 0.17f, 0.20f, 0.95f);

protected:
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> MainButtonsBox;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> SettingsBox;
	UPROPERTY(Transient) TObjectPtr<UOverlay> ConfirmOverlay;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ConfirmPromptText;

	UPROPERTY(Transient) TObjectPtr<UHuntOrDieMenuButton> ResumeButton;
	UPROPERTY(Transient) TObjectPtr<UHuntOrDieMenuButton> SettingsButton;
	UPROPERTY(Transient) TObjectPtr<UHuntOrDieMenuButton> TutorialButton;
	UPROPERTY(Transient) TObjectPtr<UHuntOrDieMenuButton> ExitToMenuButton;
	UPROPERTY(Transient) TObjectPtr<UTutorialWidget> TutorialOverlay;

	UPROPERTY(Transient) TObjectPtr<USlider> VolumeSlider;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> VolumeValueText;
	UPROPERTY(Transient) TObjectPtr<UHuntOrDieMenuButton> QualityLowButton;
	UPROPERTY(Transient) TObjectPtr<UHuntOrDieMenuButton> QualityMedButton;
	UPROPERTY(Transient) TObjectPtr<UHuntOrDieMenuButton> QualityEpicButton;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SettingsStatusText;

	UPROPERTY(Transient) TObjectPtr<UHuntOrDieMenuButton> ConfirmYesButton;
	UPROPERTY(Transient) TObjectPtr<UHuntOrDieMenuButton> ConfirmNoButton;

	bool bConfirmingExit = false;
	int32 PendingQualityLevel = 2;

	UTextBlock* CreateText(const FString& Text, int32 FontSize, const FLinearColor& Color = FLinearColor::White, ETextJustify::Type Justify = ETextJustify::Left);
	UHuntOrDieMenuButton* CreateButton(const FString& Label, const FLinearColor& Accent, int32 FontSize = 13, FVector2D MinSize = FVector2D(260.f, 42.f));

	UFUNCTION() void OnResumeClicked();
	UFUNCTION() void OnSettingsClicked();
	UFUNCTION() void OnTutorialClicked();
	UFUNCTION() void OnTutorialBackClicked();
	UFUNCTION() void OnExitToMenuClicked();
	UFUNCTION() void OnSettingsBackClicked();

	UFUNCTION() void OnVolumeChanged(float NewValue);
	UFUNCTION() void OnQualityLowClicked();
	UFUNCTION() void OnQualityMedClicked();
	UFUNCTION() void OnQualityEpicClicked();

	UFUNCTION() void OnConfirmYesClicked();
	UFUNCTION() void OnConfirmNoClicked();

	void OpenConfirmation(bool bIsExitConfirm, int32 QualityLevel, const FString& Prompt);
};
