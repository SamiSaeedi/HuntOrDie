#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Pickupable.generated.h"

class USceneComponent;
class USphereComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;
class UItemDataAsset;
class URotatingMovementComponent;
class UInterpToMovementComponent;
class UNiagaraComponent;
class UNiagaraSystem;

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
	virtual void Tick(float DeltaSeconds) override;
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
	USkeletalMeshComponent* GetItemSkeletalMesh() const { return ItemSkeletalMesh; }

	UFUNCTION(BlueprintPure, Category = "Pickup")
	USphereComponent* GetInteractionSphere() const { return InteractionSphere; }

	UFUNCTION(BlueprintPure, Category = "Pickup")
	bool IsEquipped() const { return bIsEquipped; }

	UFUNCTION(BlueprintPure, Category = "Pickup")
	bool IsDropped() const { return bIsDropped; }

	/** Server-authoritative toggle between world pickup and held equipped states. */
	UFUNCTION(BlueprintCallable, Category = "Pickup")
	void SetEquippedState(bool bNewEquipped);

	/** Server-authoritative toggle for physics-dropped world state. */
	UFUNCTION(BlueprintCallable, Category = "Pickup")
	void SetDroppedState(bool bNewDropped);

	/** Initializes a freshly spawned dropped pickup on the server. */
	UFUNCTION(BlueprintCallable, Category = "Pickup")
	void InitializeDroppedPickup(UItemDataAsset* InItemData, int32 InQuantity);

	/** Applies physics, collision, attachment, and idle-motion state for both server and clients. */
	UFUNCTION(BlueprintCallable, Category = "Pickup")
	void ApplyItemPhysicsState();

	/** Toggles built-in idle rotation and vertical ping-pong bobbing (replicated when called on server). */
	UFUNCTION(BlueprintCallable, Category = "Pickup")
	void SetIdleMotionEnabled(bool bEnabled);

	/** Broadcast on the server when any quantity of this pickup is taken. */
	UPROPERTY(BlueprintAssignable, Category = "Pickup|Events")
	FOnItemPickedUp OnPickedUp;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> PickupRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> ItemMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USkeletalMeshComponent> ItemSkeletalMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USphereComponent> InteractionSphere;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<URotatingMovementComponent> RotatingMovement;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UInterpToMovementComponent> InterpToMovement;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UNiagaraComponent> PickupVFXComponent;

	/** Optional Niagara VFX asset played while this item is waiting to be picked up. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pickup|VFX")
	TObjectPtr<UNiagaraSystem> PickupVFXAsset = nullptr;

	FVector BobBaseLocation = FVector::ZeroVector;
	FVector DefaultMeshRelativeLocation = FVector::ZeroVector;
	FRotator DefaultMeshRelativeRotation = FRotator::ZeroRotator;
	float BobElapsedTime = 0.f;
	bool bBobBaseInitialized = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_ItemData, Category = "Pickup")
	TObjectPtr<UItemDataAsset> ItemData = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_Quantity, Category = "Pickup", meta = (ClampMin = "1"))
	int32 Quantity = 1;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_IsEquipped, Category = "Pickup")
	bool bIsEquipped = false;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_ItemState, Category = "Pickup")
	bool bIsDropped = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_IdleMotionEnabled, Category = "Pickup")
	bool bIdleMotionEnabled = true;

	/** When true, idle motion only spins around Yaw without vertical Z bobbing. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pickup")
	bool bIdleRotateOnly = false;

	/** Scale multiplier applied only while sitting in the world as an uncollected/dropped pickup (reset to 1.0 when equipped). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pickup", meta = (ClampMin = "0.1"))
	float WorldPickupScaleMultiplier = 1.0f;

	UFUNCTION()
	virtual void OnRep_ItemData();

	UFUNCTION()
	virtual void OnRep_Quantity(int32 OldQuantity);

	UFUNCTION()
	virtual void OnRep_IsEquipped(bool bOldIsEquipped);

	UFUNCTION()
	virtual void OnRep_ItemState();

	UFUNCTION()
	virtual void OnRep_IdleMotionEnabled();

	/** Applies held/equipped state (disables collision and idle motion). */
	virtual void ApplyEquippedState();

	/** Restores world pickup state (enables collision and idle motion). */
	virtual void ApplyUnequippedState();

	/** Toggles world pickup collision on the mesh and interaction sphere. */
	void SetWorldPickupCollisionEnabled(bool bEnabled);

	/** Updates the static mesh from ItemData->WorldMesh when available. */
	void SyncVisualFromItemData();
};
