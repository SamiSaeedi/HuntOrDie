#include "Sausage.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Net/UnrealNetwork.h"

ASausage::ASausage()
{
	PrimaryActorTick.bCanEverTick = false;

	SetIdleMotionEnabled(false);
	EnableSausagePhysics();
}

void ASausage::BeginPlay()
{
	Super::BeginPlay();

	SetIdleMotionEnabled(false);
	if (!bIsEquipped)
	{
		EnableSausagePhysics();
	}
}

void ASausage::ApplyEquippedState()
{
	if (ItemMesh != nullptr)
	{
		ItemMesh->SetSimulatePhysics(false);
		ItemMesh->SetEnableGravity(false);
	}

	Super::ApplyEquippedState();
}

void ASausage::ApplyUnequippedState()
{
	Super::ApplyUnequippedState();
	SetIdleMotionEnabled(false);
	EnableSausagePhysics();
}

void ASausage::EnableSausagePhysics()
{
	if (ItemMesh == nullptr)
	{
		return;
	}

	ItemMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	ItemMesh->SetCollisionObjectType(ECC_PhysicsBody);
	ItemMesh->SetCollisionResponseToAllChannels(ECR_Block);
	ItemMesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	ItemMesh->SetEnableGravity(true);
	ItemMesh->SetSimulatePhysics(true);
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
