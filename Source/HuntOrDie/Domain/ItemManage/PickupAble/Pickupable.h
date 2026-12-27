#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Pickupable.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UItemDataAsset;
class URotatingMovementComponent;
class UInterpToMovementComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(
	FOnItemPickedUp,
	AActor*, PickingUpActor,
	int32, PickedUpQuantity,
	int32, RemainingQuantity
);

/**
 * Replicated world pickup actor backed by a UItemDataAsset and a stack quantity.
 */
UCLASS()
class HUNTORDIE_API APickupable : public AActor
{
	GENERATED_BODY()

public:
	APickupable();

	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/**
	 * Attempts to transfer up to Quantity of ItemData into PickingUpActor's UInventoryComponent.
	 * Only effective on the server. Destroys this actor if all items are consumed.
	 * @return The actual quantity added to the target inventory.
	 */
	UFUNCTION(BlueprintCallable, Category = "Pickup")
	virtual int32 TryPickup(AActor* PickingUpActor);

	/** Returns true if PickingUpActor is currently eligible to pick up this actor. */
	UFUNCTION(BlueprintPure, Category = "Pickup")
	virtual bool CanBePickedUpBy(const AActor* PickingUpActor) const;

	UFUNCTION(BlueprintPure, Category = "Pickup")
	UItemDataAsset* GetItemData() const { return ItemData; }

	UFUNCTION(BlueprintPure, Category = "Pickup")
	int32 GetQuantity() const { return Quantity; }

	UFUNCTION(BlueprintPure, Category = "Pickup")
	UStaticMeshComponent* GetItemMesh() const { return ItemMesh; }

	UFUNCTION(BlueprintPure, Category = "Pickup")
	USphereComponent* GetInteractionSphere() const { return InteractionSphere; }

	UFUNCTION(BlueprintPure, Category = "Pickup")
	bool IsEquipped() const { return bIsEquipped; }

	/** Server-authoritative toggle between world pickup and held equipped states. */
	UFUNCTION(BlueprintCallable, Category = "Pickup")
	void SetEquippedState(bool bNewEquipped);

	/** Broadcast on the server when any quantity of this pickup is taken. */
	UPROPERTY(BlueprintAssignable, Category = "Pickup|Events")
	FOnItemPickedUp OnPickedUp;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> ItemMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USphereComponent> InteractionSphere;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<URotatingMovementComponent> RotatingMovement;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UInterpToMovementComponent> InterpToMovement;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_ItemData, Category = "Pickup")
	TObjectPtr<UItemDataAsset> ItemData = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_Quantity, Category = "Pickup", meta = (ClampMin = "1"))
	int32 Quantity = 1;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_IsEquipped, Category = "Pickup")
	bool bIsEquipped = false;

	UFUNCTION()
	virtual void OnRep_ItemData();

	UFUNCTION()
	virtual void OnRep_Quantity(int32 OldQuantity);

	UFUNCTION()
	virtual void OnRep_IsEquipped(bool bOldIsEquipped);

	/** Applies held/equipped state (disables collision and idle motion). */
	virtual void ApplyEquippedState();

	/** Restores world pickup state (enables collision and idle motion). */
	virtual void ApplyUnequippedState();

	/** Toggles world pickup collision on the mesh and interaction sphere. */
	void SetWorldPickupCollisionEnabled(bool bEnabled);

	/** Toggles built-in idle rotation and vertical ping-pong bobbing. */
	void SetIdleMotionEnabled(bool bEnabled);

	/** Updates the static mesh from ItemData->WorldMesh when available. */
	void SyncVisualFromItemData();
};
