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

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stacking", meta = (ClampMin = "1"))
	int32 MaxStackSize = 1;

	/** Fixed radial wheel slot index (0: Sword, 1: Spear, 2: Meat, 3: Sausage, 4: Stamina Drink, 5: Health Drink). -1 auto-maps. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory", meta = (ClampMin = "-1", ClampMax = "5"))
	int32 PreferredSlotIndex = -1;

	/** If true, 1 unit is temporarily deducted from the inventory slot when equipped and returned on unequip if unused. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Equip")
	bool bDeductQuantityOnEquip = false;

	/** Optional actor class spawned and attached to the character when this item is equipped. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Equip")
	TSubclassOf<AActor> HeldActorClass = nullptr;

	/** Socket name on the character mesh used to attach this item when equipped/held. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Equipment|Attachment")
	FName AttachSocketName = FName(TEXT("WeaponSocket"));

	/** Relative location offset applied after snapping to AttachSocketName. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Equipment|Attachment")
	FVector AttachLocationOffset = FVector::ZeroVector;

	/** Relative rotation offset applied after snapping to AttachSocketName. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Equipment|Attachment")
	FRotator AttachRotationOffset = FRotator::ZeroRotator;

	/** Relative scale applied after snapping to AttachSocketName. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Equipment|Attachment")
	FVector AttachScale = FVector::OneVector;
};
