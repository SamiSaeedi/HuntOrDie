#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "RadialWheelWidget.generated.h"

class UBorder;
class UImage;
class UInventoryComponent;
class USoundBase;
class UTextBlock;
class UTexture2D;

USTRUCT(BlueprintType)
struct HUNTORDIE_API FRadialWheelSlotConfig
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RadialWheel")
	FText DefaultLabel;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RadialWheel")
	TObjectPtr<UTexture2D> DefaultIcon = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RadialWheel", meta = (ClampMin = "1"))
	int32 MaxCapacity = 3;
};

/**
 * RDR2-style 7-slot dedicated frosted-glass Radial Item & Weapon Wheel.
 * Slots 0..6 arranged clockwise starting at 12 o'clock:
 * 0: Axe (Max 1) | 1: Spear (Max 3) | 2: Meat (Max 3)
 * 3: Sausage (Max 3) | 4: Bluecow (Max 3) | 5: Wodja (Max 3) | 6: Slime (Max 3)
 */
UCLASS()
class HUNTORDIE_API URadialWheelWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static constexpr int32 NumWheelSlots = 7;

	URadialWheelWidget(const FObjectInitializer& ObjectInitializer);

	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual void NativeDestruct() override;

	UFUNCTION(BlueprintCallable, Category = "RadialWheel")
	void BindToPawn(APawn* NewPawn);

	UFUNCTION(BlueprintCallable, Category = "RadialWheel")
	void OpenWheel();

	UFUNCTION(BlueprintCallable, Category = "RadialWheel")
	void CloseWheel(bool bActivateHovered);

	UFUNCTION(BlueprintCallable, Category = "RadialWheel")
	void ConfirmHoveredSlot();

	UFUNCTION(BlueprintCallable, Category = "RadialWheel")
	void RefreshWheelSlots();

	UFUNCTION(BlueprintPure, Category = "RadialWheel")
	int32 GetHoveredSlotIndex() const { return HoveredSlotIndex; }

	/** Dedicated 6-slot configuration (DefaultLabel, DefaultIcon, MaxCapacity). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RadialWheel|Slots")
	TArray<FRadialWheelSlotConfig> SlotConfigs;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RadialWheel|Style")
	TObjectPtr<USoundBase> HoverSound = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RadialWheel|Style")
	TObjectPtr<USoundBase> WheelOpenSound = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RadialWheel|Style")
	TObjectPtr<USoundBase> WheelSelectSound = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RadialWheel|Style")
	FLinearColor FrostedRingColor = FLinearColor(0.05f, 0.05f, 0.08f, 0.80f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RadialWheel|Style")
	FLinearColor HighlightPurpleAccent = FLinearColor(0.45f, 0.25f, 0.72f, 0.96f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RadialWheel|Style")
	FLinearColor HighlightYellowAccent = FLinearColor(0.84f, 0.68f, 0.20f, 0.96f);

protected:
	UPROPERTY(Transient) TArray<TObjectPtr<UBorder>> WedgeBorders;
	UPROPERTY(Transient) TArray<TObjectPtr<UImage>> WedgeIcons;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> WedgeCounts;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> CenterItemNameText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> CenterCountText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> CenterHintText;

	TWeakObjectPtr<UInventoryComponent> BoundInventory;
	int32 HoveredSlotIndex = INDEX_NONE;

	void EnsureDefaultSlotConfigs();

	UFUNCTION()
	void HandleInventoryUpdated();

	void UpdateWedgeHighlights();
};
