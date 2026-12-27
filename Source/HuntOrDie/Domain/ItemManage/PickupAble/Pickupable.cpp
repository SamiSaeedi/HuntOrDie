#include "Pickupable.h"
#include "Components/InterpToMovementComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Domain/Character/PlayerComponent/InventoryComponent/InventoryComponent.h"
#include "Domain/ItemManage/ItemData/Data/ItemDataAsset.h"
#include "GameFramework/RotatingMovementComponent.h"
#include "Net/UnrealNetwork.h"

APickupable::APickupable()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicateMovement(true);

	ItemMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ItemMesh"));
	SetRootComponent(ItemMesh);
	ItemMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	InteractionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionSphere"));
	InteractionSphere->SetupAttachment(ItemMesh);
	InteractionSphere->SetSphereRadius(60.f);
	SetWorldPickupCollisionEnabled(true);

	RotatingMovement = CreateDefaultSubobject<URotatingMovementComponent>(TEXT("RotatingMovement"));
	RotatingMovement->RotationRate = FRotator(0.f, 45.f, 0.f);
	RotatingMovement->bRotationInLocalSpace = true;

	InterpToMovement = CreateDefaultSubobject<UInterpToMovementComponent>(TEXT("InterpToMovement"));
	InterpToMovement->BehaviourType = EInterpToBehaviourType::PingPong;
	InterpToMovement->Duration = 2.f;
	InterpToMovement->ControlPoints.Add(FInterpControlPoint(FVector::ZeroVector, true));
	InterpToMovement->ControlPoints.Add(FInterpControlPoint(FVector(0.f, 0.f, 100.f), true));
}

void APickupable::BeginPlay()
{
	Super::BeginPlay();

	if (bIsEquipped)
	{
		ApplyEquippedState();
	}
}

void APickupable::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	SyncVisualFromItemData();
}

void APickupable::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(APickupable, ItemData);
	DOREPLIFETIME(APickupable, Quantity);
	DOREPLIFETIME(APickupable, bIsEquipped);
}

int32 APickupable::TryPickup(AActor* PickingUpActor)
{
	if (bIsEquipped || !HasAuthority() || !CanBePickedUpBy(PickingUpActor))
	{
		return 0;
	}

	UInventoryComponent* Inventory = PickingUpActor->FindComponentByClass<UInventoryComponent>();
	if (Inventory == nullptr)
	{
		return 0;
	}

	const int32 AddedQuantity = Inventory->AddItem(ItemData, Quantity);
	if (AddedQuantity <= 0)
	{
		return 0;
	}

	Quantity = FMath::Max(0, Quantity - AddedQuantity);
	OnPickedUp.Broadcast(PickingUpActor, AddedQuantity, Quantity);

	if (Quantity <= 0)
	{
		Destroy();
	}

	return AddedQuantity;
}

bool APickupable::CanBePickedUpBy(const AActor* PickingUpActor) const
{
	return !bIsEquipped && PickingUpActor != nullptr && ItemData != nullptr && Quantity > 0;
}

void APickupable::SetEquippedState(bool bNewEquipped)
{
	if (!HasAuthority() || bIsEquipped == bNewEquipped)
	{
		return;
	}

	bIsEquipped = bNewEquipped;
	if (bIsEquipped)
	{
		ApplyEquippedState();
	}
	else
	{
		ApplyUnequippedState();
	}
}

void APickupable::OnRep_IsEquipped(bool bOldIsEquipped)
{
	if (bIsEquipped)
	{
		ApplyEquippedState();
	}
	else if (bOldIsEquipped)
	{
		ApplyUnequippedState();
	}
}

void APickupable::ApplyEquippedState()
{
	SetActorEnableCollision(false);
	SetWorldPickupCollisionEnabled(false);
	SetIdleMotionEnabled(false);

	if (ItemMesh != nullptr)
	{
		ItemMesh->SetVisibility(true, true);
	}
}

void APickupable::ApplyUnequippedState()
{
	SetActorEnableCollision(true);
	SetWorldPickupCollisionEnabled(true);
	SetIdleMotionEnabled(true);
}

void APickupable::OnRep_ItemData()
{
	SyncVisualFromItemData();
}

void APickupable::OnRep_Quantity(int32 OldQuantity)
{
	UE_LOG(LogTemp, Verbose, TEXT("%s quantity replicated: %d -> %d"), *GetName(), OldQuantity, Quantity);
}

void APickupable::SetWorldPickupCollisionEnabled(bool bEnabled)
{
	if (InteractionSphere != nullptr)
	{
		InteractionSphere->SetCollisionEnabled(bEnabled ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
		InteractionSphere->SetCollisionResponseToAllChannels(ECR_Ignore);

		if (bEnabled)
		{
			InteractionSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
			InteractionSphere->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		}
	}

	if (ItemMesh != nullptr)
	{
		ItemMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
}

void APickupable::SetIdleMotionEnabled(bool bEnabled)
{
	if (RotatingMovement != nullptr)
	{
		if (bEnabled)
		{
			RotatingMovement->RotationRate = FRotator(0.f, 45.f, 0.f);
			RotatingMovement->SetComponentTickEnabled(true);
			RotatingMovement->Activate(true);
		}
		else
		{
			RotatingMovement->RotationRate = FRotator::ZeroRotator;
			RotatingMovement->Deactivate();
			RotatingMovement->SetComponentTickEnabled(false);
		}
	}

	if (InterpToMovement != nullptr)
	{
		if (bEnabled)
		{
			InterpToMovement->SetComponentTickEnabled(true);
			InterpToMovement->Activate(true);
			InterpToMovement->RestartMovement();
		}
		else
		{
			InterpToMovement->StopMovementImmediately();
			InterpToMovement->Deactivate();
			InterpToMovement->SetComponentTickEnabled(false);
		}
	}
}

void APickupable::SyncVisualFromItemData()
{
	if (ItemMesh != nullptr && ItemData != nullptr && ItemData->WorldMesh != nullptr)
	{
		ItemMesh->SetStaticMesh(ItemData->WorldMesh);
	}
}
