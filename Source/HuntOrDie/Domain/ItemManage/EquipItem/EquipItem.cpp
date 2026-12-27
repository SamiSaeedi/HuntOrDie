#include "EquipItem.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Net/UnrealNetwork.h"

AEquipItem::AEquipItem()
{
	PrimaryActorTick.bCanEverTick = false;
}

void AEquipItem::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AEquipItem, EquippingActor);
}

bool AEquipItem::CanBePickedUpBy(const AActor* PickingUpActor) const
{
	return Super::CanBePickedUpBy(PickingUpActor);
}

bool AEquipItem::Equip(AActor* NewEquippingActor, USceneComponent* AttachTarget, FName SocketName)
{
	if (!HasAuthority() || NewEquippingActor == nullptr || AttachTarget == nullptr)
	{
		return false;
	}

	if (bIsEquipped)
	{
		return EquippingActor == NewEquippingActor;
	}

	EquippingActor = NewEquippingActor;
	SetOwner(NewEquippingActor);
	SetEquippedState(true);

	AttachToComponent(AttachTarget, FAttachmentTransformRules::SnapToTargetNotIncludingScale, SocketName);
	OnEquipped.Broadcast(EquippingActor);

	return true;
}

void AEquipItem::Unequip(bool bDetachFromParent)
{
	if (!HasAuthority() || !bIsEquipped)
	{
		return;
	}

	AActor* PreviousActor = EquippingActor;
	EquippingActor = nullptr;
	SetOwner(nullptr);

	if (bDetachFromParent)
	{
		DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	}

	SetEquippedState(false);
	OnUnequipped.Broadcast(PreviousActor);
}

void AEquipItem::OnRep_IsEquipped(bool bOldIsEquipped)
{
	Super::OnRep_IsEquipped(bOldIsEquipped);

	if (bIsEquipped)
	{
		OnEquipped.Broadcast(EquippingActor);
	}
	else if (bOldIsEquipped)
	{
		OnUnequipped.Broadcast(EquippingActor);
	}
}
