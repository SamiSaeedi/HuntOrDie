#include "Spear.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Domain/Character/PlayerComponent/PlayerCombatComponent/PlayerCombatComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "HuntOrDieCharacter.h"
#include "Net/UnrealNetwork.h"

ASpear::ASpear()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	bIdleMotionEnabled = false;

	ProjectileMovement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("ProjectileMovement"));
	ProjectileMovement->SetUpdatedComponent(ItemMesh);
	ProjectileMovement->bAutoActivate = false;
	ProjectileMovement->InitialSpeed = 2400.f;
	ProjectileMovement->MaxSpeed = 4000.f;
	ProjectileMovement->bRotationFollowsVelocity = false;
	ProjectileMovement->bShouldBounce = false;
	ProjectileMovement->ProjectileGravityScale = 0.45f;
}

void ASpear::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority() && ProjectileMovement != nullptr)
	{
		ProjectileMovement->OnProjectileStop.AddDynamic(this, &ASpear::HandleProjectileStop);
	}

	if (bIsThrownProjectile)
	{
		ApplyThrownProjectileState();
	}
	else if (bIsStuckInWorld)
	{
		ApplyStuckWorldState();
	}
}

void ASpear::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (HasAuthority() && bIsThrownProjectile && ProjectileMovement != nullptr && !ProjectileMovement->Velocity.IsNearlyZero())
	{
		const FQuat TargetQuat = ProjectileMovement->Velocity.GetSafeNormal().ToOrientationQuat() * ThrowRotationOffset.Quaternion();
		SetActorRotation(TargetQuat);
	}
}

void ASpear::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ASpear, bIsThrownProjectile);
	DOREPLIFETIME(ASpear, bIsStuckInWorld);
}

bool ASpear::CanBePickedUpBy(const AActor* PickingUpActor) const
{
	return !bIsThrownProjectile && Super::CanBePickedUpBy(PickingUpActor);
}

void ASpear::LaunchAsProjectile(const FVector& LaunchDirection, AActor* ThrowerActor)
{
	if (!HasAuthority())
	{
		return;
	}

	const FVector SafeDir = LaunchDirection.GetSafeNormal();
	const FVector LaunchVelocity = SafeDir * ThrowSpeed;

	bIsEquipped = false;
	bIsDropped = false;
	bIdleMotionEnabled = false;
	bIsThrownProjectile = true;
	bIsStuckInWorld = false;

	SetOwner(ThrowerActor);
	SetInstigator(Cast<APawn>(ThrowerActor));
	SetReplicateMovement(true);

	if (ThrownLifetime > 0.f)
	{
		SetLifeSpan(ThrownLifetime);
	}

	if (ItemMesh != nullptr && ThrowerActor != nullptr)
	{
		ItemMesh->IgnoreActorWhenMoving(ThrowerActor, true);
	}

	ApplyThrownProjectileState();

	if (!SafeDir.IsNearlyZero())
	{
		const FQuat InitialQuat = SafeDir.ToOrientationQuat() * ThrowRotationOffset.Quaternion();
		SetActorRotation(InitialQuat, ETeleportType::TeleportPhysics);
	}
	SetActorTickEnabled(true);

	if (ProjectileMovement != nullptr)
	{
		ProjectileMovement->SetUpdatedComponent(ItemMesh);
		ProjectileMovement->InitialSpeed = ThrowSpeed;
		ProjectileMovement->MaxSpeed = FMath::Max(ProjectileMovement->MaxSpeed, ThrowSpeed);
		ProjectileMovement->Velocity = LaunchVelocity;
		ProjectileMovement->Activate(true);
	}
}

void ASpear::OnRep_SpearProjectileState()
{
	if (bIsThrownProjectile)
	{
		ApplyThrownProjectileState();
	}
	else if (bIsStuckInWorld)
	{
		ApplyStuckWorldState();
	}
}

void ASpear::HandleProjectileStop(const FHitResult& ImpactResult)
{
	if (!HasAuthority())
	{
		return;
	}

	if (AActor* HitActor = ImpactResult.GetActor())
	{
		if (HitActor != GetInstigator())
		{
			if (AHuntOrDieCharacter* HitCharacter = Cast<AHuntOrDieCharacter>(HitActor))
			{
				if (UPlayerCombatComponent* CombatComp = HitCharacter->FindComponentByClass<UPlayerCombatComponent>())
				{
					CombatComp->ReceiveDamage(SpearDamage);
				}
			}
		}
	}

	bIsThrownProjectile = false;
	bIsStuckInWorld = true;
	SetOwner(nullptr);
	SetInstigator(nullptr);

	ApplyStuckWorldState();
}

void ASpear::ApplyThrownProjectileState()
{
	SetIdleMotionEnabled(false);
	SetWorldPickupCollisionEnabled(false);

	if (ItemMesh != nullptr)
	{
		ItemMesh->SetSimulatePhysics(false);
		ItemMesh->SetEnableGravity(false);
		ItemMesh->SetCollisionObjectType(ECC_WorldDynamic);
		ItemMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		ItemMesh->SetCollisionResponseToAllChannels(ECR_Block);
		ItemMesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	}

	if (ProjectileMovement != nullptr && !ProjectileMovement->IsActive() && !HasAuthority())
	{
		// Clients rely on replicated movement from server while projectile is in flight
		ProjectileMovement->Deactivate();
	}
}

void ASpear::ApplyStuckWorldState()
{
	SetActorTickEnabled(false);
	SetIdleMotionEnabled(false);

	if (ProjectileMovement != nullptr)
	{
		ProjectileMovement->StopMovementImmediately();
		ProjectileMovement->Deactivate();
	}

	if (ItemMesh != nullptr)
	{
		ItemMesh->SetSimulatePhysics(false);
		ItemMesh->SetEnableGravity(false);
		ItemMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		ItemMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
		ItemMesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	}

	if (InteractionSphere != nullptr)
	{
		InteractionSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		InteractionSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
		InteractionSphere->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		InteractionSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	}
}
