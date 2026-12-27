#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "../Enum/ItemType.h"
#include "ItemDataAsset.generated.h"

class USkeletalMesh;
class UStaticMesh;
class UTexture2D;

UCLASS(BlueprintType)
class HUNTORDIE_API UItemDataAsset : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	FName ItemID;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	EItemType ItemType = EItemType::Weapon;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual")
	TObjectPtr<UTexture2D> Icon = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual")
	TObjectPtr<UStaticMesh> WorldMesh = nullptr;

	/** Optional skeletal mesh used for weapons/items instead of WorldMesh. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual")
	TObjectPtr<USkeletalMesh> WorldSkeletalMesh = nullptr;

	/** Ammo rounds granted when this item is an ammo pickup. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ammo", meta = (ClampMin = "0"))
	int32 AmmoAmount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stacking", meta = (ClampMin = "1"))
	int32 MaxStackSize = 1;

	/** Fixed hotbar slot index (0-1: Weapons, 2: Delester, 3: Meat, 4: Sausage). -1 means any available slot. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory", meta = (ClampMin = "-1", ClampMax = "4"))
	int32 PreferredSlotIndex = -1;

	/** If true, 1 unit is temporarily deducted from the inventory slot when equipped and returned on unequip if unused. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Equip")
	bool bDeductQuantityOnEquip = false;

	/** Optional actor class spawned and attached to the character when this item is equipped. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Equip")
	TSubclassOf<AActor> HeldActorClass = nullptr;
};
