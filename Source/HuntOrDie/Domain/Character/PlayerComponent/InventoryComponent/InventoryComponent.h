#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "InventoryComponent.generated.h"

class UItemDataAsset;

/**
 * Represents a single slot inside an inventory, tracking its item definition,
 * current stack quantity, and per-slot stack capacity.
 */
USTRUCT(BlueprintType)
struct HUNTORDIE_API FInventorySlot
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory")
	TObjectPtr<UItemDataAsset> ItemData = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory")
	int32 Quantity = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory")
	int32 MaxStackSize = 0;

	bool IsEmpty() const { return ItemData == nullptr || Quantity <= 0; }
	bool IsFull() const { return !IsEmpty() && Quantity >= MaxStackSize; }
	int32 GetRemainingCapacity() const { return IsEmpty() ? 0 : FMath::Max(0, MaxStackSize - Quantity); }
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnInventoryUpdated);

/**
 * Server-authoritative, replicated component that manages a player's item slots.
 */
UCLASS(ClassGroup = (Player), meta = (BlueprintSpawnableComponent))
class HUNTORDIE_API UInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UInventoryComponent();

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/**
	 * Attempts to add Quantity of ItemData to the inventory. Only effective on the server.
	 * @return The actual quantity added to the inventory.
	 */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	int32 AddItem(UItemDataAsset* ItemData, int32 Quantity = 1);

	/**
	 * Attempts to remove up to Quantity of ItemData from the inventory. Only effective on the server.
	 * @return The actual quantity removed from the inventory.
	 */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	int32 RemoveItem(UItemDataAsset* ItemData, int32 Quantity = 1);

	/** Removes all items from the inventory. Only effective on the server. */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void ClearInventory();

	/**
	 * Deducts Quantity from a specific slot index. Only effective on the server.
	 * @return True if the slot had at least Quantity items and was deducted.
	 */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	bool DeductFromSlot(int32 SlotIndex, int32 Quantity = 1);

	/**
	 * Returns Quantity of ItemData to PreferredSlotIndex (or falls back to AddItem). Only effective on the server.
	 * @return The actual quantity returned to the inventory.
	 */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	int32 ReturnToSlot(int32 PreferredSlotIndex, UItemDataAsset* ItemData, int32 Quantity = 1);

	/** Returns true if the inventory contains at least MinQuantity of ItemData. */
	UFUNCTION(BlueprintPure, Category = "Inventory")
	bool HasItem(const UItemDataAsset* ItemData, int32 MinQuantity = 1) const;

	/** Returns the total quantity of ItemData currently held across all slots. */
	UFUNCTION(BlueprintPure, Category = "Inventory")
	int32 GetItemQuantity(const UItemDataAsset* ItemData) const;

	/** Returns the combined item quantity across every slot in the inventory. */
	UFUNCTION(BlueprintPure, Category = "Inventory")
	int32 GetTotalItemCount() const;

	/** Returns the number of currently occupied inventory slots. */
	UFUNCTION(BlueprintPure, Category = "Inventory")
	int32 GetUsedSlotCount() const { return Slots.Num(); }

	/** Returns the maximum number of slots allowed in this inventory. */
	UFUNCTION(BlueprintPure, Category = "Inventory")
	int32 GetMaxSlots() const { return MaxSlots; }

	/** Returns the number of unused slots remaining in this inventory. */
	UFUNCTION(BlueprintPure, Category = "Inventory")
	int32 GetRemainingSlotCount() const { return FMath::Max(0, MaxSlots - Slots.Num()); }

	/** Returns a read-only view of the current inventory slots. */
	UFUNCTION(BlueprintPure, Category = "Inventory")
	const TArray<FInventorySlot>& GetSlots() const { return Slots; }

	/** Broadcast on both server and clients whenever the inventory contents change. */
	UPROPERTY(BlueprintAssignable, Category = "Inventory|Events")
	FOnInventoryUpdated OnInventoryUpdated;

protected:
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_Slots, Category = "Inventory")
	TArray<FInventorySlot> Slots;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category = "Inventory", meta = (ClampMin = "1"))
	int32 MaxSlots = 20;

	UFUNCTION()
	void OnRep_Slots();

private:
	bool HasServerAuthority() const;
	void EnsureHotbarSlots();
	int32 AddToExistingStacks(const UItemDataAsset* ItemData, int32 RemainingQuantity);
	int32 AddToNewSlots(UItemDataAsset* ItemData, int32 RemainingQuantity, int32 SlotStackLimit);
	void BroadcastInventoryUpdated();
};
