#pragma once

#include "CoreMinimal.h"
#include "../../PickupAble/Pickupable.h"
#include "RawMeat.generated.h"

class USceneComponent;
class UStaticMesh;

/**
 * Replicated harvested raw meat resource that can be picked up and processed at a meat station.
 */
UCLASS()
class HUNTORDIE_API ARawMeat : public APickupable
{
	GENERATED_BODY()

public:
	ARawMeat();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Attaches this item to TargetMesh at SocketName (defaults to AttachSocketName). Server-authoritative. */
	UFUNCTION(BlueprintCallable, Category = "Attachment")
	bool AttachToMesh(USceneComponent* TargetMesh, FName SocketName = NAME_None);

	UFUNCTION(BlueprintPure, Category = "Attachment")
	FName GetAttachSocketName() const { return AttachSocketName; }

	UFUNCTION(BlueprintPure, Category = "Resource|Processing")
	FName GetProcessingID() const { return ProcessingID; }

	UFUNCTION(BlueprintPure, Category = "Resource|Processing")
	float GetProcessingDuration() const { return ProcessingDuration; }

	UFUNCTION(BlueprintPure, Category = "Resource|Processing")
	int32 GetProcessedYieldCount() const { return ProcessedYieldCount; }

protected:
	/** Optional default static mesh used when ItemData does not provide a WorldMesh. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Visual")
	TObjectPtr<UStaticMesh> DefaultMesh = nullptr;

	/** Socket name used when attaching this item to a character mesh. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attachment")
	FName AttachSocketName = FName(TEXT("HandGrip_R"));

	/** Identifier used by meat processing stations to recognize this raw resource. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Replicated, Category = "Resource|Processing")
	FName ProcessingID = FName(TEXT("RawMeat"));

	/** Time in seconds required to process one unit of raw meat. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Replicated, Category = "Resource|Processing", meta = (ClampMin = "0.1"))
	float ProcessingDuration = 3.f;

	/** Number of processed items produced per unit of raw meat. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Replicated, Category = "Resource|Processing", meta = (ClampMin = "1"))
	int32 ProcessedYieldCount = 1;
};
