#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TutorialWidget.generated.h"

class UHuntOrDieMenuButton;
class UScrollBox;
class USoundBase;
class UTextBlock;

USTRUCT(BlueprintType)
struct HUNTORDIE_API FTutorialControlEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tutorial|Controls")
	FText KeyBadge;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tutorial|Controls")
	FText Description;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnTutorialBackRequested);

/**
 * Reusable frosted-glass Tutorial overlay matching ULanMenuWidget's matte purple/yellow theme.
 * Displays Game Rules and Controls inside a scrollable container with a Back button.
 */
UCLASS()
class HUNTORDIE_API UTutorialWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UTutorialWidget(const FObjectInitializer& ObjectInitializer);

	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;

	UPROPERTY(BlueprintAssignable, Category = "Tutorial|Events")
	FOnTutorialBackRequested OnBackRequested;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tutorial|Style")
	TObjectPtr<USoundBase> HoverSound = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tutorial|Style")
	FLinearColor FrostedSurfaceColor = FLinearColor(0.05f, 0.05f, 0.08f, 0.84f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tutorial|Style")
	FLinearColor PrimaryPurpleAccent = FLinearColor(0.36f, 0.20f, 0.58f, 0.92f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tutorial|Style")
	FLinearColor WarningYellowAccent = FLinearColor(0.76f, 0.62f, 0.18f, 0.95f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tutorial|Style")
	FLinearColor DangerRedAccent = FLinearColor(0.65f, 0.17f, 0.20f, 0.95f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tutorial|Content")
	FText RulesHeading;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tutorial|Content")
	TArray<FText> RuleParagraphs;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tutorial|Content")
	FText ControlsHeading;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tutorial|Content")
	TArray<FTutorialControlEntry> ControlEntries;

protected:
	UPROPERTY(Transient)
	TObjectPtr<UScrollBox> ContentScrollBox;

	UPROPERTY(Transient)
	TObjectPtr<UHuntOrDieMenuButton> BackButton;

	void EnsureDefaultContent();
	UTextBlock* CreateTutorialText(const FText& Text, int32 FontSize, const FLinearColor& Color, ETextJustify::Type Justify = ETextJustify::Left);

	UFUNCTION()
	void OnBackClicked();
};
