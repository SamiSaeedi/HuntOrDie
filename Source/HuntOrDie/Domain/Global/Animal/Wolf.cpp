#include "Wolf.h"
#include "AIController.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Domain/Character/PlayerComponent/PlayerCombatComponent/PlayerCombatComponent.h"
#include "HuntOrDie.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationSystem.h"

AWolf::AWolf()
{
	PrimaryActorTick.bCanEverTick = true;
	MaxHealth = 45.f;
	Health = 45.f;
	MeatDropCount = 2;
	PatrolRadius = 1500.f;
	WalkSpeed = 240.f;
	RunSpeed = 600.f;
}

void AWolf::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority())
	{
		SetAnimalStateServer(EAnimalState::Patrol);
		MoveToRandomPatrolPoint();
	}
}

void AWolf::OnPlayerSightedServer(AActor* PlayerActor)
{
	if (PlayerActor != nullptr && AnimalState != EAnimalState::Dead)
	{
		StartChasingTarget(PlayerActor);
	}
}

void AWolf::OnDamagedByAttackerServer(AActor* AttackerActor)
{
	if (AttackerActor != nullptr && AnimalState != EAnimalState::Dead)
	{
		StartChasingTarget(AttackerActor);
	}
}

void AWolf::StartChasingTarget(AActor* Target)
{
	if (Target == nullptr)
	{
		return;
	}

	LockedTarget = Target;
	if (AnimalState != EAnimalState::Chase && AnimalState != EAnimalState::Attack)
	{
		SetAnimalStateServer(EAnimalState::Chase);
	}
}

void AWolf::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!HasAuthority() || AnimalState == EAnimalState::Dead)
	{
		return;
	}

	// Attack cooldown recharges continuously whether chasing or standing next to the player
	if (AttackCooldownRemaining > 0.f)
	{
		AttackCooldownRemaining = FMath::Max(0.f, AttackCooldownRemaining - DeltaSeconds);
	}

	if (AnimalState == EAnimalState::Patrol)
	{
		PatrolTimer += DeltaSeconds;
		if (PatrolTimer >= PatrolBeforeIdleDuration)
		{
			PatrolTimer = 0.f;
			IdleTimer = 0.f;
			if (AAIController* AIC = Cast<AAIController>(GetController()))
			{
				AIC->StopMovement();
			}
			SetAnimalStateServer(EAnimalState::Idle);
			return;
		}

		if (AAIController* AIC = Cast<AAIController>(GetController()))
		{
			if (AIC->GetMoveStatus() == EPathFollowingStatus::Idle)
			{
				MoveToRandomPatrolPoint();
			}
		}
		return;
	}

	if (AnimalState == EAnimalState::Idle)
	{
		IdleTimer += DeltaSeconds;
		if (IdleTimer >= IdlePauseDuration)
		{
			IdleTimer = 0.f;
			PatrolTimer = 0.f;
			SetAnimalStateServer(EAnimalState::Patrol);
			MoveToRandomPatrolPoint();
		}
		return;
	}

	if (AnimalState == EAnimalState::Chase || AnimalState == EAnimalState::Attack)
	{
		AActor* Target = LockedTarget.Get();
		if (Target == nullptr)
		{
			SetAnimalStateServer(EAnimalState::Patrol);
			MoveToRandomPatrolPoint();
			return;
		}

		const UPlayerCombatComponent* TargetCombat = Target->FindComponentByClass<UPlayerCombatComponent>();
		if (TargetCombat != nullptr && !TargetCombat->IsAlive())
		{
			LockedTarget.Reset();
			SetAnimalStateServer(EAnimalState::Patrol);
			MoveToRandomPatrolPoint();
			return;
		}

		const float Dist2D = FVector::Dist2D(GetActorLocation(), Target->GetActorLocation());
		if (Dist2D <= AttackRange)
		{
			if (AnimalState != EAnimalState::Attack)
			{
				SetAnimalStateServer(EAnimalState::Attack);
			}
			if (AttackCooldownRemaining <= 0.f)
			{
				ExecuteAttackOnTarget();
			}
		}
		else
		{
			if (AnimalState != EAnimalState::Chase)
			{
				SetAnimalStateServer(EAnimalState::Chase);
			}
			if (AAIController* AIC = Cast<AAIController>(GetController()))
			{
				AIC->MoveToActor(Target, 25.f);
			}
		}
	}
}

void AWolf::MoveToRandomPatrolPoint()
{
	AAIController* AIC = Cast<AAIController>(GetController());
	UNavigationSystemV1* NavSys = UNavigationSystemV1::GetCurrent(GetWorld());
	if (AIC == nullptr || NavSys == nullptr)
	{
		return;
	}

	FNavLocation ResultLoc;
	if (NavSys->GetRandomReachablePointInRadius(SpawnLocation, PatrolRadius, ResultLoc))
	{
		AIC->MoveToLocation(ResultLoc.Location, 40.f);
	}
}

void AWolf::ExecuteAttackOnTarget()
{
	AActor* Target = LockedTarget.Get();
	if (Target == nullptr)
	{
		return;
	}

	AttackCooldownRemaining = AttackCooldown;
	MulticastPlayAttack();

	if (UPlayerCombatComponent* TargetCombat = Target->FindComponentByClass<UPlayerCombatComponent>())
	{
		UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Wolf Attack: '%s' deals %.1f dmg to '%s'"),
			*GetNameSafe(this), AttackDamage, *GetNameSafe(Target));
		TargetCombat->ReceiveDamage(AttackDamage);
	}
}

void AWolf::MulticastPlayAttack_Implementation()
{
	if (AttackMontage != nullptr && GetMesh() != nullptr)
	{
		if (UAnimInstance* AnimInst = GetMesh()->GetAnimInstance())
		{
			AnimInst->Montage_Play(AttackMontage, 1.0f);
		}
	}
}
