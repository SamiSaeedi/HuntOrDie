#pragma once

#include "CoreMinimal.h"
#include "../../PickupAble/Pickupable.h"
#include "Sausage.generated.h"

class USceneComponent;
class UStaticMesh;

/**
 * Replicated processed sausage item that can be picked up and delivered to the family basket.
 */
UCLASS()
class HUNTORDIE_API ASausage : public APickupable
{
	GENERATED_BODY()

public:
	ASausage();

	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void ApplyEquippedState() override;
	virtual void ApplyUnequippedState() override;

private:
	void EnableSausagePhysics();

	/** Attaches this item to TargetMesh at SocketName (defaults to AttachSocketName). Server-authoritative. */
	UFUNCTION(BlueprintCallable, Category = "Attachment")
	bool AttachToMesh(USceneComponent* TargetMesh, FName SocketName = NAME_None);

	UFUNCTION(BlueprintPure, Category = "Attachment")
	FName GetAttachSocketName() const { return AttachSocketName; }

	UFUNCTION(BlueprintPure, Category = "Delivery")
	int32 GetDeliveryScore() const { return DeliveryScore; }

protected:
	/** Optional default static mesh used when ItemData does not provide a WorldMesh. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Visual")
	TObjectPtr<UStaticMesh> DefaultMesh = nullptr;

	/** Socket name used when attaching this item to a character mesh. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attachment")
	FName AttachSocketName = FName(TEXT("HandGrip_R"));

	/** Score awarded when this sausage is delivered to the family basket. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Replicated, Category = "Delivery", meta = (ClampMin = "0"))
	int32 DeliveryScore = 10;
};
