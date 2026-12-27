#pragma once

#include "CoreMinimal.h"
#include "../PickupAble/Pickupable.h"
#include "EquipItem.generated.h"

class USceneComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnEquipStateChanged, AActor*, EquippingActor);

/**
 * Replicated equippable item actor that transitions between world pickup and attached equipped states.
 */
UCLASS()
class HUNTORDIE_API AEquipItem : public APickupable
{
	GENERATED_BODY()

public:
	AEquipItem();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual bool CanBePickedUpBy(const AActor* PickingUpActor) const override;

	/**
	 * Equips this item to NewEquippingActor and attaches it to AttachTarget at SocketName.
	 * Only effective on the server.
	 */
	UFUNCTION(BlueprintCallable, Category = "Equip")
	virtual bool Equip(AActor* NewEquippingActor, USceneComponent* AttachTarget, FName SocketName = NAME_None);

	/**
	 * Unequips this item from its current equipping actor and restores world pickup state.
	 * Only effective on the server.
	 */
	UFUNCTION(BlueprintCallable, Category = "Equip")
	virtual void Unequip(bool bDetachFromParent = true);

	UFUNCTION(BlueprintPure, Category = "Equip")
	AActor* GetEquippingActor() const { return EquippingActor; }

	/** Broadcast on both server and clients when the item enters the equipped state. */
	UPROPERTY(BlueprintAssignable, Category = "Equip|Events")
	FOnEquipStateChanged OnEquipped;

	/** Broadcast on both server and clients when the item leaves the equipped state. */
	UPROPERTY(BlueprintAssignable, Category = "Equip|Events")
	FOnEquipStateChanged OnUnequipped;

protected:
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Replicated, Category = "Equip")
	TObjectPtr<AActor> EquippingActor = nullptr;

	virtual void OnRep_IsEquipped(bool bOldIsEquipped) override;
};
