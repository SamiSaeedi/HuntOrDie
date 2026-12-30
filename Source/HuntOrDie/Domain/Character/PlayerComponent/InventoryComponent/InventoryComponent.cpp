#include "InventoryComponent.h"
#include "Domain/ItemManage/ItemData/Data/ItemDataAsset.h"
#include "GameFramework/Actor.h"
#include "HuntOrDie.h"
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
	constexpr int32 NumWheelSlots = 7;
	if (Slots.Num() < NumWheelSlots)
	{
		Slots.SetNum(NumWheelSlots);
	}
	else if (Slots.Num() > NumWheelSlots)
	{
		Slots.SetNum(NumWheelSlots);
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

	const int32 DefaultCap = (ItemData->ItemID == FName(TEXT("Sword"))) ? 1 : 3;
	const int32 SlotStackLimit = FMath::Clamp(ItemData->MaxStackSize, 1, DefaultCap == 1 ? 1 : 3);
	int32 Remaining = Quantity;

	// Resolve dedicated slot 0..6 (0: Axe, 1: Spear, 2: Meat, 3: Sausage, 4: Bluecow, 5: Wodja, 6: Slime)
	int32 TargetSlot = ItemData->PreferredSlotIndex;
	if (TargetSlot < 0 || TargetSlot >= 7)
	{
		const FString IdStr = ItemData->ItemID.ToString().ToLower();
		const FString AssetStr = ItemData->GetName().ToLower();
		if (IdStr.Contains(TEXT("sword")) || AssetStr.Contains(TEXT("sword"))) TargetSlot = 0;
		else if (IdStr.Contains(TEXT("spear")) || AssetStr.Contains(TEXT("spear"))) TargetSlot = 1;
		else if (IdStr.Contains(TEXT("meat")) || AssetStr.Contains(TEXT("meat")) || ItemData->ItemType == EItemType::Resource) TargetSlot = 2;
		else if (IdStr.Contains(TEXT("sausage")) || AssetStr.Contains(TEXT("sausage")) || ItemData->ItemType == EItemType::Processed) TargetSlot = 3;
		else if (IdStr.Contains(TEXT("wodja")) || AssetStr.Contains(TEXT("wodja")) || IdStr.Contains(TEXT("vodja")) || AssetStr.Contains(TEXT("vodja"))) TargetSlot = 5;
		else if (IdStr.Contains(TEXT("slime")) || AssetStr.Contains(TEXT("slime")) || IdStr.Contains(TEXT("health")) || AssetStr.Contains(TEXT("health"))) TargetSlot = 6;
		else if (ItemData->ItemType == EItemType::Consumable || IdStr.Contains(TEXT("bluecow")) || AssetStr.Contains(TEXT("bluecow")) || IdStr.Contains(TEXT("dilistir")) || IdStr.Contains(TEXT("delestir")) || IdStr.Contains(TEXT("stamina"))) TargetSlot = 4;
	}

	if (TargetSlot >= 0 && TargetSlot < 7 && Slots.IsValidIndex(TargetSlot))
	{
		FInventorySlot& DedicatedSlot = Slots[TargetSlot];
		if (DedicatedSlot.IsEmpty())
		{
			const int32 AmountToAdd = FMath::Min(Remaining, SlotStackLimit);
			DedicatedSlot.ItemData = ItemData;
			DedicatedSlot.Quantity = AmountToAdd;
			DedicatedSlot.MaxStackSize = SlotStackLimit;
			Remaining -= AmountToAdd;
		}
		else if (DedicatedSlot.ItemData == ItemData && !DedicatedSlot.IsFull())
		{
			const int32 AmountToAdd = FMath::Min(Remaining, DedicatedSlot.GetRemainingCapacity());
			DedicatedSlot.Quantity += AmountToAdd;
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
		UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Inventory AddItem: Owner='%s', Item='%s', Slot=%d, Added=%d"),
			*GetNameSafe(GetOwner()), *ItemData->GetName(), TargetSlot, AddedQuantity);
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
			if (Index < 7)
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
		if (SlotIndex < 7)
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

	for (int32 Index = 0; Index < Slots.Num() && RemainingQuantity > 0; ++Index)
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
