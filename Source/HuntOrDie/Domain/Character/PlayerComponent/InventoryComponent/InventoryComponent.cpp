#include "InventoryComponent.h"
#include "Domain/ItemManage/ItemData/Data/ItemDataAsset.h"
#include "GameFramework/Actor.h"
#include "Net/UnrealNetwork.h"

UInventoryComponent::UInventoryComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UInventoryComponent::BeginPlay()
{
	Super::BeginPlay();

	if (HasServerAuthority())
	{
		EnsureHotbarSlots();
	}
}

void UInventoryComponent::EnsureHotbarSlots()
{
	constexpr int32 NumHotbarSlots = 5;
	if (Slots.Num() < NumHotbarSlots)
	{
		Slots.SetNum(NumHotbarSlots);
	}
}

void UInventoryComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UInventoryComponent, Slots);
	DOREPLIFETIME(UInventoryComponent, MaxSlots);
}

int32 UInventoryComponent::AddItem(UItemDataAsset* ItemData, int32 Quantity)
{
	if (!HasServerAuthority() || ItemData == nullptr || Quantity <= 0)
	{
		return 0;
	}

	EnsureHotbarSlots();

	const int32 SlotStackLimit = FMath::Max(1, ItemData->MaxStackSize);
	int32 Remaining = Quantity;

	if (ItemData->PreferredSlotIndex >= 0 && ItemData->PreferredSlotIndex < 5)
	{
		FInventorySlot& PreferredSlot = Slots[ItemData->PreferredSlotIndex];
		if (PreferredSlot.IsEmpty())
		{
			const int32 AmountToAdd = FMath::Min(Remaining, SlotStackLimit);
			PreferredSlot.ItemData = ItemData;
			PreferredSlot.Quantity = AmountToAdd;
			PreferredSlot.MaxStackSize = SlotStackLimit;
			Remaining -= AmountToAdd;
		}
		else if (PreferredSlot.ItemData == ItemData && !PreferredSlot.IsFull())
		{
			const int32 AmountToAdd = FMath::Min(Remaining, PreferredSlot.GetRemainingCapacity());
			PreferredSlot.Quantity += AmountToAdd;
			Remaining -= AmountToAdd;
		}
	}
	else
	{
		Remaining -= AddToExistingStacks(ItemData, Remaining);
		if (Remaining > 0)
		{
			Remaining -= AddToNewSlots(ItemData, Remaining, SlotStackLimit);
		}
	}

	const int32 AddedQuantity = Quantity - Remaining;
	if (AddedQuantity > 0)
	{
		BroadcastInventoryUpdated();
	}

	return AddedQuantity;
}

int32 UInventoryComponent::RemoveItem(UItemDataAsset* ItemData, int32 Quantity)
{
	if (!HasServerAuthority() || ItemData == nullptr || Quantity <= 0)
	{
		return 0;
	}

	int32 Remaining = Quantity;

	for (int32 Index = Slots.Num() - 1; Index >= 0 && Remaining > 0; --Index)
	{
		FInventorySlot& Slot = Slots[Index];
		if (Slot.ItemData != ItemData)
		{
			continue;
		}

		const int32 AmountToRemove = FMath::Min(Remaining, Slot.Quantity);
		Slot.Quantity -= AmountToRemove;
		Remaining -= AmountToRemove;

		if (Slot.Quantity <= 0)
		{
			if (Index < 5)
			{
				Slot = FInventorySlot();
			}
			else
			{
				Slots.RemoveAt(Index);
			}
		}
	}

	const int32 RemovedQuantity = Quantity - Remaining;
	if (RemovedQuantity > 0)
	{
		BroadcastInventoryUpdated();
	}

	return RemovedQuantity;
}

void UInventoryComponent::ClearInventory()
{
	if (!HasServerAuthority() || Slots.IsEmpty())
	{
		return;
	}

	Slots.Empty();
	EnsureHotbarSlots();
	BroadcastInventoryUpdated();
}

bool UInventoryComponent::DeductFromSlot(int32 SlotIndex, int32 Quantity)
{
	if (!HasServerAuthority() || !Slots.IsValidIndex(SlotIndex) || Quantity <= 0)
	{
		return false;
	}

	FInventorySlot& Slot = Slots[SlotIndex];
	if (Slot.IsEmpty() || Slot.Quantity < Quantity)
	{
		return false;
	}

	Slot.Quantity -= Quantity;
	if (Slot.Quantity <= 0)
	{
		if (SlotIndex < 5)
		{
			Slot = FInventorySlot();
		}
		else
		{
			Slots.RemoveAt(SlotIndex);
		}
	}

	BroadcastInventoryUpdated();
	return true;
}

int32 UInventoryComponent::ReturnToSlot(int32 PreferredSlotIndex, UItemDataAsset* ItemData, int32 Quantity)
{
	if (!HasServerAuthority() || ItemData == nullptr || Quantity <= 0)
	{
		return 0;
	}

	EnsureHotbarSlots();

	const int32 SlotStackLimit = FMath::Max(1, ItemData->MaxStackSize);
	int32 Remaining = Quantity;
	int32 Added = 0;

	if (Slots.IsValidIndex(PreferredSlotIndex))
	{
		FInventorySlot& TargetSlot = Slots[PreferredSlotIndex];
		if (TargetSlot.IsEmpty())
		{
			const int32 AmountToAdd = FMath::Min(Remaining, SlotStackLimit);
			TargetSlot.ItemData = ItemData;
			TargetSlot.Quantity = AmountToAdd;
			TargetSlot.MaxStackSize = SlotStackLimit;
			Remaining -= AmountToAdd;
			Added += AmountToAdd;
		}
		else if (TargetSlot.ItemData == ItemData)
		{
			const int32 AmountToAdd = FMath::Min(Remaining, TargetSlot.GetRemainingCapacity());
			if (AmountToAdd > 0)
			{
				TargetSlot.Quantity += AmountToAdd;
				Remaining -= AmountToAdd;
				Added += AmountToAdd;
			}
		}
	}

	if (Added > 0)
	{
		BroadcastInventoryUpdated();
	}

	if (Remaining > 0)
	{
		Added += AddItem(ItemData, Remaining);
	}

	return Added;
}

bool UInventoryComponent::HasItem(const UItemDataAsset* ItemData, int32 MinQuantity) const
{
	if (ItemData == nullptr || MinQuantity <= 0)
	{
		return false;
	}

	return GetItemQuantity(ItemData) >= MinQuantity;
}

int32 UInventoryComponent::GetItemQuantity(const UItemDataAsset* ItemData) const
{
	if (ItemData == nullptr)
	{
		return 0;
	}

	int32 TotalQuantity = 0;
	for (const FInventorySlot& Slot : Slots)
	{
		if (Slot.ItemData == ItemData)
		{
			TotalQuantity += Slot.Quantity;
		}
	}

	return TotalQuantity;
}

int32 UInventoryComponent::GetTotalItemCount() const
{
	int32 TotalCount = 0;
	for (const FInventorySlot& Slot : Slots)
	{
		TotalCount += Slot.Quantity;
	}

	return TotalCount;
}

void UInventoryComponent::OnRep_Slots()
{
	BroadcastInventoryUpdated();
}

bool UInventoryComponent::HasServerAuthority() const
{
	const AActor* Owner = GetOwner();
	return Owner != nullptr && Owner->HasAuthority();
}

int32 UInventoryComponent::AddToExistingStacks(const UItemDataAsset* ItemData, int32 RemainingQuantity)
{
	int32 Added = 0;

	for (FInventorySlot& Slot : Slots)
	{
		if (RemainingQuantity <= 0)
		{
			break;
		}

		if (Slot.ItemData != ItemData || Slot.IsFull())
		{
			continue;
		}

		const int32 AmountToAdd = FMath::Min(RemainingQuantity, Slot.GetRemainingCapacity());
		Slot.Quantity += AmountToAdd;
		RemainingQuantity -= AmountToAdd;
		Added += AmountToAdd;
	}

	return Added;
}

int32 UInventoryComponent::AddToNewSlots(UItemDataAsset* ItemData, int32 RemainingQuantity, int32 SlotStackLimit)
{
	int32 Added = 0;

	for (int32 Index = 5; Index < Slots.Num() && RemainingQuantity > 0; ++Index)
	{
		if (Slots[Index].IsEmpty())
		{
			const int32 AmountToAdd = FMath::Min(RemainingQuantity, SlotStackLimit);
			Slots[Index].ItemData = ItemData;
			Slots[Index].Quantity = AmountToAdd;
			Slots[Index].MaxStackSize = SlotStackLimit;
			RemainingQuantity -= AmountToAdd;
			Added += AmountToAdd;
		}
	}

	while (RemainingQuantity > 0 && Slots.Num() < MaxSlots)
	{
		const int32 AmountToAdd = FMath::Min(RemainingQuantity, SlotStackLimit);

		FInventorySlot NewSlot;
		NewSlot.ItemData = ItemData;
		NewSlot.Quantity = AmountToAdd;
		NewSlot.MaxStackSize = SlotStackLimit;

		Slots.Add(NewSlot);
		RemainingQuantity -= AmountToAdd;
		Added += AmountToAdd;
	}

	return Added;
}

void UInventoryComponent::BroadcastInventoryUpdated()
{
	OnInventoryUpdated.Broadcast();
}
