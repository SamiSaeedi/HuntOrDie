#include "RawMeat.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Net/UnrealNetwork.h"

ARawMeat::ARawMeat()
{
	PrimaryActorTick.bCanEverTick = true;
	bIdleMotionEnabled = true;
	bIdleRotateOnly = false;
}

void ARawMeat::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	if (ItemMesh != nullptr && ItemMesh->GetStaticMesh() == nullptr && DefaultMesh != nullptr)
	{
		ItemMesh->SetStaticMesh(DefaultMesh);
	}
}

void ARawMeat::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ARawMeat, ProcessingID);
	DOREPLIFETIME(ARawMeat, ProcessingDuration);
	DOREPLIFETIME(ARawMeat, ProcessedYieldCount);
}

bool ARawMeat::AttachToMesh(USceneComponent* TargetMesh, FName SocketName)
{
	if (!HasAuthority() || TargetMesh == nullptr)
	{
		return false;
	}

	const FName TargetSocket = SocketName.IsNone() ? AttachSocketName : SocketName;
	SetWorldPickupCollisionEnabled(false);
	AttachToComponent(TargetMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TargetSocket);
	return true;
}
