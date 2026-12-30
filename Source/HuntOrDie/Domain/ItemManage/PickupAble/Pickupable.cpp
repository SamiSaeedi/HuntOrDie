#include "Pickupable.h"
#include "Components/InterpToMovementComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Domain/Character/PlayerComponent/InventoryComponent/InventoryComponent.h"
#include "Domain/ItemManage/ItemData/Data/ItemDataAsset.h"
#include "Engine/World.h"
#include "GameFramework/RotatingMovementComponent.h"
#include "HuntOrDieCharacter.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "PhysicsEngine/BodySetup.h"

APickupable::APickupable()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicateMovement(true);
	SetNetUpdateFrequency(60.f);

	PickupRoot = CreateDefaultSubobject<USceneComponent>(TEXT("PickupRoot"));
	SetRootComponent(PickupRoot);

	ItemMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ItemMesh"));
	ItemMesh->SetupAttachment(PickupRoot);
	ItemMesh->SetIsReplicated(true);
	ItemMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	ItemSkeletalMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("ItemSkeletalMesh"));
	ItemSkeletalMesh->SetupAttachment(PickupRoot);
	ItemSkeletalMesh->SetIsReplicated(true);
	ItemSkeletalMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ItemSkeletalMesh->SetVisibility(false, true);

	InteractionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionSphere"));
	InteractionSphere->SetupAttachment(PickupRoot);
	InteractionSphere->SetSphereRadius(130.f);
	SetWorldPickupCollisionEnabled(true);

	RotatingMovement = CreateDefaultSubobject<URotatingMovementComponent>(TEXT("RotatingMovement"));
	RotatingMovement->RotationRate = FRotator(0.f, 45.f, 0.f);
	RotatingMovement->bRotationInLocalSpace = true;

	InterpToMovement = CreateDefaultSubobject<UInterpToMovementComponent>(TEXT("InterpToMovement"));
	InterpToMovement->BehaviourType = EInterpToBehaviourType::PingPong;
	InterpToMovement->Duration = 2.f;
	InterpToMovement->ControlPoints.Add(FInterpControlPoint(FVector::ZeroVector, true));
	InterpToMovement->ControlPoints.Add(FInterpControlPoint(FVector(0.f, 0.f, 100.f), true));
	InterpToMovement->bAutoActivate = false;

	PickupVFXComponent = CreateDefaultSubobject<UNiagaraComponent>(TEXT("PickupVFXComponent"));
	PickupVFXComponent->SetupAttachment(PickupRoot);
	PickupVFXComponent->bAutoActivate = false;
}

void APickupable::BeginPlay()
{
	Super::BeginPlay();

	BobBaseLocation = GetActorLocation();
	bBobBaseInitialized = true;
	if (ItemMesh != nullptr)
	{
		DefaultMeshRelativeLocation = ItemMesh->GetRelativeLocation();
		DefaultMeshRelativeRotation = ItemMesh->GetRelativeRotation();
	}

	if (PickupVFXComponent != nullptr && PickupVFXAsset != nullptr)
	{
		PickupVFXComponent->SetAsset(PickupVFXAsset);
	}

	if (bIsEquipped || bIsDropped)
	{
		ApplyItemPhysicsState();
	}
	else
	{
		if (WorldPickupScaleMultiplier != 1.0f)
		{
			SetActorScale3D(FVector(WorldPickupScaleMultiplier));
		}
		SetIdleMotionEnabled(bIdleMotionEnabled);
	}
}

void APickupable::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bIdleMotionEnabled && !bIdleRotateOnly && !bIsEquipped && !bIsDropped && bBobBaseInitialized)
	{
		BobElapsedTime += DeltaSeconds;
		const float ZOffset = (FMath::Sin(BobElapsedTime * 2.5f) * 0.5f + 0.5f) * 20.f;
		FVector NewLoc = BobBaseLocation;
		NewLoc.Z += ZOffset;
		SetActorLocation(NewLoc, false);
	}
}

void APickupable::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (PickupVFXComponent != nullptr && PickupVFXAsset != nullptr)
	{
		PickupVFXComponent->SetAsset(PickupVFXAsset);
	}
	SyncVisualFromItemData();
}

void APickupable::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(APickupable, ItemData);
	DOREPLIFETIME(APickupable, Quantity);
	DOREPLIFETIME(APickupable, bIsEquipped);
	DOREPLIFETIME(APickupable, bIsDropped);
	DOREPLIFETIME(APickupable, bIdleMotionEnabled);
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
		if (PickupVFXComponent != nullptr)
		{
			PickupVFXComponent->DeactivateImmediate();
			PickupVFXComponent->DestroyComponent();
		}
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
		bIsDropped = false;
	}

	ApplyItemPhysicsState();
	ForceNetUpdate();
}

void APickupable::SetDroppedState(bool bNewDropped)
{
	if (!HasAuthority())
	{
		return;
	}

	bIsDropped = bNewDropped;
	if (bIsDropped)
	{
		bIsEquipped = false;
		bIdleMotionEnabled = false;
	}

	ApplyItemPhysicsState();
	ForceNetUpdate();
}

void APickupable::OnRep_IsEquipped(bool bOldIsEquipped)
{
	ApplyItemPhysicsState();
}

void APickupable::OnRep_ItemState()
{
	ApplyItemPhysicsState();
}

void APickupable::OnRep_IdleMotionEnabled()
{
	SetIdleMotionEnabled(bIdleMotionEnabled && !bIsEquipped && !bIsDropped);
}

void APickupable::ApplyItemPhysicsState()
{
	if (bIsEquipped || bIsDropped)
	{
		SetIdleMotionEnabled(false);
	}

	if (bIsEquipped)
	{
		ApplyEquippedState();
		return;
	}

	if (bIsDropped)
	{
		DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
		SetReplicateMovement(true);
		SetActorEnableCollision(true);
		SetWorldPickupCollisionEnabled(true);
		SetIdleMotionEnabled(false);
		if (WorldPickupScaleMultiplier != 1.0f)
		{
			SetActorScale3D(FVector(WorldPickupScaleMultiplier));
		}

		if (ItemMesh != nullptr)
		{
			const UBodySetup* BodySetup = ItemMesh->GetBodySetup();
			const bool bHasSimpleCollision = (BodySetup != nullptr && BodySetup->AggGeom.GetElementCount() > 0);
			if (HasAuthority() && bHasSimpleCollision)
			{
				ItemMesh->SetUseCCD(true);
				ItemMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
				ItemMesh->SetCollisionObjectType(ECC_PhysicsBody);
				ItemMesh->SetCollisionResponseToAllChannels(ECR_Block);
				ItemMesh->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
				ItemMesh->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
				ItemMesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
				ItemMesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
				ItemMesh->SetGenerateOverlapEvents(true);
				ItemMesh->SetEnableGravity(true);
				ItemMesh->SetSimulatePhysics(true);
			}
			else
			{
				ItemMesh->SetSimulatePhysics(false);
				ItemMesh->SetEnableGravity(false);
				ItemMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
				ItemMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
				ItemMesh->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
				ItemMesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
				ItemMesh->SetGenerateOverlapEvents(false);

				if (HasAuthority() && !bHasSimpleCollision)
				{
					if (const UWorld* World = GetWorld())
					{
						FHitResult GroundHit;
						FCollisionQueryParams Params(SCENE_QUERY_STAT(DroppedPickupGround), false, this);
						const FVector CurLoc = GetActorLocation();
						if (World->LineTraceSingleByChannel(GroundHit, CurLoc + FVector(0.f, 0.f, 100.f), CurLoc - FVector(0.f, 0.f, 500.f), ECC_WorldStatic, Params))
						{
							SetActorLocation(GroundHit.Location + FVector(0.f, 0.f, 18.f), false);
						}
					}
				}
			}
		}
		return;
	}

	ApplyUnequippedState();
}

void APickupable::ApplyEquippedState()
{
	SetActorEnableCollision(false);
	SetWorldPickupCollisionEnabled(false);
	SetIdleMotionEnabled(false);
	if (WorldPickupScaleMultiplier != 1.0f)
	{
		SetActorScale3D(FVector::OneVector);
	}

	if (ItemMesh != nullptr)
	{
		ItemMesh->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
		ItemMesh->SetSimulatePhysics(false);
		ItemMesh->SetEnableGravity(false);
		ItemMesh->SetVisibility(true, true);
	}

	if (ItemSkeletalMesh != nullptr && ItemSkeletalMesh->GetSkeletalMeshAsset() != nullptr)
	{
		ItemSkeletalMesh->SetSimulatePhysics(false);
		ItemSkeletalMesh->SetEnableGravity(false);
		ItemSkeletalMesh->SetVisibility(true, true);
	}
}

void APickupable::ApplyUnequippedState()
{
	SetActorEnableCollision(true);
	SetWorldPickupCollisionEnabled(true);
	if (ItemMesh != nullptr)
	{
		ItemMesh->SetRelativeLocationAndRotation(DefaultMeshRelativeLocation, DefaultMeshRelativeRotation);
	}
	if (WorldPickupScaleMultiplier != 1.0f)
	{
		SetActorScale3D(FVector(WorldPickupScaleMultiplier));
	}
	SetIdleMotionEnabled(bIdleMotionEnabled);
}

void APickupable::OnRep_ItemData()
{
	if (PickupVFXComponent != nullptr && PickupVFXAsset != nullptr)
	{
		PickupVFXComponent->SetAsset(PickupVFXAsset);
	}
	SyncVisualFromItemData();
}

void APickupable::InitializeDroppedPickup(UItemDataAsset* InItemData, int32 InQuantity)
{
	if (!HasAuthority())
	{
		return;
	}

	ItemData = InItemData;
	Quantity = FMath::Max(1, InQuantity);
	SyncVisualFromItemData();
	SetDroppedState(true);
	ForceNetUpdate();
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
	if (HasAuthority())
	{
		bIdleMotionEnabled = bEnabled;
	}

	if (RotatingMovement != nullptr)
	{
		if (bEnabled && bIdleRotateOnly && !bIsEquipped && !bIsDropped)
		{
			RotatingMovement->RotationRate = FRotator(0.f, 45.f, 0.f);
			RotatingMovement->Activate(true);
			RotatingMovement->SetComponentTickEnabled(true);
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
		InterpToMovement->StopMovementImmediately();
		InterpToMovement->Deactivate();
		InterpToMovement->SetComponentTickEnabled(false);
	}

	SetActorTickEnabled(bEnabled && !bIdleRotateOnly && !bIsEquipped && !bIsDropped);

	if (PickupVFXComponent != nullptr)
	{
		if (bEnabled && !bIsEquipped && PickupVFXAsset != nullptr)
		{
			PickupVFXComponent->SetAsset(PickupVFXAsset);
			PickupVFXComponent->Activate(true);
		}
		else
		{
			PickupVFXComponent->Deactivate();
		}
	}
}

void APickupable::SyncVisualFromItemData()
{
	if (ItemData == nullptr)
	{
		return;
	}

	if (ItemData->WorldSkeletalMesh != nullptr && ItemSkeletalMesh != nullptr)
	{
		ItemSkeletalMesh->SetSkeletalMeshAsset(ItemData->WorldSkeletalMesh);
		ItemSkeletalMesh->SetVisibility(true, true);

		if (ItemMesh != nullptr)
		{
			ItemMesh->SetStaticMesh(nullptr);
		}
	}
	else if (ItemData->WorldMesh != nullptr && ItemMesh != nullptr)
	{
		ItemMesh->SetStaticMesh(ItemData->WorldMesh);

		if (ItemSkeletalMesh != nullptr)
		{
			ItemSkeletalMesh->SetSkeletalMeshAsset(nullptr);
			ItemSkeletalMesh->SetVisibility(false, true);
		}
	}
}
