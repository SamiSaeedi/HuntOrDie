#include "EnergyDrink.h"
#include "Components/StaticMeshComponent.h"
#include "Domain/Character/PlayerComponent/InventoryComponent/InventoryComponent.h"
#include "Domain/Character/PlayerComponent/PlayerAttributeComponent/PlayerAttribute.h"
#include "Domain/ItemManage/ItemData/Data/ItemDataAsset.h"
#include "Engine/StaticMesh.h"
#include "Net/UnrealNetwork.h"

AEnergyDrink::AEnergyDrink()
{
	PrimaryActorTick.bCanEverTick = false;
	bIdleRotateOnly = true;
	WorldPickupScaleMultiplier = 3.0f;
}

void AEnergyDrink::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	if (ItemMesh != nullptr && ItemMesh->GetStaticMesh() == nullptr && DefaultMesh != nullptr)
	{
		ItemMesh->SetStaticMesh(DefaultMesh);
	}
}

void AEnergyDrink::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AEnergyDrink, StaminaRestoreAmount);
	DOREPLIFETIME(AEnergyDrink, HealthRestoreAmount);
}

bool AEnergyDrink::Equip(AActor* NewEquippingActor, USceneComponent* AttachTarget, FName SocketName)
{
	const FName TargetSocket = SocketName.IsNone() ? AttachSocketName : SocketName;
	return Super::Equip(NewEquippingActor, AttachTarget, TargetSocket);
}

bool AEnergyDrink::Consume(AActor* Consumer)
{
	if (!HasAuthority())
	{
		return false;
	}

	AActor* TargetConsumer = Consumer != nullptr ? Consumer : GetEquippingActor();
	if (TargetConsumer == nullptr)
	{
		return false;
	}

	if (UPlayerAttribute* Attributes = TargetConsumer->FindComponentByClass<UPlayerAttribute>())
	{
		if (bRestoreFullStamina)
		{
			Attributes->RestoreStamina(Attributes->GetMaxStamina());
		}
		else if (StaminaRestoreAmount > 0.f)
		{
			Attributes->RestoreStamina(StaminaRestoreAmount);
		}

		if (bRestoreFullHealth)
		{
			Attributes->Heal(Attributes->GetMaxHealth());
		}
		else if (HealthRestoreAmount > 0.f)
		{
			Attributes->Heal(HealthRestoreAmount);
		}

		if (InvulnerabilityDuration > 0.f)
		{
			Attributes->GrantInvulnerability(InvulnerabilityDuration);
		}
	}

	OnConsumed.Broadcast(TargetConsumer);
	if (ItemData == nullptr || !ItemData->bDeductQuantityOnEquip)
	{
		RemoveFromConsumerInventory(TargetConsumer);
	}

	if (IsEquipped())
	{
		Unequip();
	}

	Destroy();
	return true;
}

void AEnergyDrink::RemoveFromConsumerInventory(AActor* Consumer) const
{
	if (Consumer == nullptr || ItemData == nullptr)
	{
		return;
	}

	if (UInventoryComponent* Inventory = Consumer->FindComponentByClass<UInventoryComponent>())
	{
		Inventory->RemoveItem(ItemData, 1);
	}
}
