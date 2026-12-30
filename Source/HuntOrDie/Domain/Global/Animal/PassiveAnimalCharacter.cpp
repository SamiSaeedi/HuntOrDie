#include "PassiveAnimalCharacter.h"
#include "AIController.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationSystem.h"

APassiveAnimalCharacter::APassiveAnimalCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	PatrolRadius = 1000.f;
	WalkSpeed = 220.f;
	RunSpeed = 650.f;
}

void APassiveAnimalCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority())
	{
		EnterPatrolState();
	}
}

void APassiveAnimalCharacter::OnPlayerSightedServer(AActor* PlayerActor)
{
	if (PlayerActor != nullptr && AnimalState != EAnimalState::Dead)
	{
		StartFleeingFrom(PlayerActor);
	}
}

void APassiveAnimalCharacter::OnDamagedByAttackerServer(AActor* AttackerActor)
{
	if (AttackerActor != nullptr && AnimalState != EAnimalState::Dead)
	{
		StartFleeingFrom(AttackerActor);
	}
}

void APassiveAnimalCharacter::EnterIdleState()
{
	StateElapsed = 0.f;
	if (AAIController* AIC = Cast<AAIController>(GetController()))
	{
		AIC->StopMovement();
	}
	SetAnimalStateServer(EAnimalState::Idle);
}

void APassiveAnimalCharacter::EnterPatrolState()
{
	StateElapsed = 0.f;
	SetAnimalStateServer(EAnimalState::Patrol);
	MoveToRandomPatrolPoint();
}

void APassiveAnimalCharacter::StartFleeingFrom(AActor* InThreat)
{
	ThreatActor = InThreat;
	if (AnimalState != EAnimalState::Flee)
	{
		StateElapsed = 0.f;
		FleeRefreshElapsed = 0.f;
		SetAnimalStateServer(EAnimalState::Flee);
		MoveAwayFromThreat();
	}
}

void APassiveAnimalCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!HasAuthority() || AnimalState == EAnimalState::Dead)
	{
		return;
	}

	StateElapsed += DeltaSeconds;

	if (AnimalState == EAnimalState::Idle)
	{
		if (StateElapsed >= IdleDuration)
		{
			EnterPatrolState();
		}
		return;
	}

	if (AnimalState == EAnimalState::Patrol)
	{
		if (AAIController* AIC = Cast<AAIController>(GetController()))
		{
			if (AIC->GetMoveStatus() == EPathFollowingStatus::Idle || StateElapsed >= 10.0f)
			{
				EnterIdleState();
			}
		}
		return;
	}

	if (AnimalState == EAnimalState::Flee)
	{
		FleeRefreshElapsed += DeltaSeconds;
		if (FleeRefreshElapsed >= FleeDirectionInterval)
		{
			FleeRefreshElapsed = 0.f;

			if (!ThreatActor.IsValid() || FVector::Dist2D(GetActorLocation(), ThreatActor->GetActorLocation()) >= SafeFleeDistance)
			{
				ThreatActor.Reset();
				EnterPatrolState();
				return;
			}

			MoveAwayFromThreat();
		}
	}
}

void APassiveAnimalCharacter::MoveToRandomPatrolPoint()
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

void APassiveAnimalCharacter::MoveAwayFromThreat()
{
	AAIController* AIC = Cast<AAIController>(GetController());
	UNavigationSystemV1* NavSys = UNavigationSystemV1::GetCurrent(GetWorld());
	if (AIC == nullptr || NavSys == nullptr)
	{
		return;
	}

	FVector AwayDir = FVector::ForwardVector;
	if (ThreatActor.IsValid())
	{
		AwayDir = (GetActorLocation() - ThreatActor->GetActorLocation()).GetSafeNormal2D();
		if (AwayDir.IsNearlyZero())
		{
			AwayDir = GetActorForwardVector().GetSafeNormal2D();
		}
	}

	// Pick a random escape angle in [-45, +45] degrees strictly away from the threat
	const float RandomYaw = FMath::FRandRange(-45.f, 45.f);
	const FVector EscapeDir = AwayDir.RotateAngleAxis(RandomYaw, FVector::UpVector);
	const FVector DesiredTarget = GetActorLocation() + EscapeDir * FMath::FRandRange(700.f, 1100.f);

	FNavLocation NavTarget;
	if (NavSys->ProjectPointToNavigation(DesiredTarget, NavTarget, FVector(300.f, 300.f, 500.f)))
	{
		AIC->MoveToLocation(NavTarget.Location, 35.f);
	}
	else if (NavSys->GetRandomReachablePointInRadius(GetActorLocation() + EscapeDir * 500.f, 400.f, NavTarget))
	{
		AIC->MoveToLocation(NavTarget.Location, 35.f);
	}
}
