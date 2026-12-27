#include "Sausage.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Net/UnrealNetwork.h"

ASausage::ASausage()
{
	PrimaryActorTick.bCanEverTick = false;
}

void ASausage::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	if (ItemMesh != nullptr && ItemMesh->GetStaticMesh() == nullptr && DefaultMesh != nullptr)
	{
		ItemMesh->SetStaticMesh(DefaultMesh);
	}
}

void ASausage::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ASausage, DeliveryScore);
}

bool ASausage::AttachToMesh(USceneComponent* TargetMesh, FName SocketName)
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
