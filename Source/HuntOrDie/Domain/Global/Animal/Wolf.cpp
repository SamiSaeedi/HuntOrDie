#include "Wolf.h"
#include "AIController.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequenceBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Domain/Character/PlayerComponent/PlayerAttributeComponent/PlayerAttribute.h"
#include "Domain/Character/PlayerComponent/PlayerCombatComponent/PlayerCombatComponent.h"
#include "Engine/World.h"
#include "HuntOrDie.h"
#include "Kismet/GameplayStatics.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationSystem.h"
#include "Perception/AISense_Hearing.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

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
		HowlCooldownRemaining = 0.f;
		NextHowlDelayRemaining = FMath::FRandRange(HowlMinRandomDelay, FMath::Max(HowlMinRandomDelay, HowlMaxRandomDelay));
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

	// Attack & Howl cooldowns recharge continuously
	if (AttackCooldownRemaining > 0.f)
	{
		AttackCooldownRemaining = FMath::Max(0.f, AttackCooldownRemaining - DeltaSeconds);
	}
	if (HowlCooldownRemaining > 0.f)
	{
		HowlCooldownRemaining = FMath::Max(0.f, HowlCooldownRemaining - DeltaSeconds);
	}
	else if ((AnimalState == EAnimalState::Idle || AnimalState == EAnimalState::Patrol) && !bPlayingHitReactionSequence && !bIsHowling)
	{
		NextHowlDelayRemaining -= DeltaSeconds;
		if (NextHowlDelayRemaining <= 0.f)
		{
			TriggerHowlServer();
		}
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
		const UPlayerAttribute* TargetAttr = Target->FindComponentByClass<UPlayerAttribute>();
		const float HPBefore = TargetAttr ? TargetAttr->GetHealth() : -1.f;
		const bool bInvuln = TargetAttr ? TargetAttr->IsInvulnerable() : false;
		const float Dist2D = FVector::Dist2D(GetActorLocation(), Target->GetActorLocation());

		TargetCombat->ReceiveDamage(AttackDamage);

		const float HPAfter = TargetAttr ? TargetAttr->GetHealth() : -1.f;
		UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Wolf Attack: '%s' -> '%s' Dmg=%.1f Dist=%.1f HP=%.1f->%.1f Invuln=%s Cooldown=%.1fs"),
			*GetNameSafe(this), *GetNameSafe(Target), AttackDamage, Dist2D, HPBefore, HPAfter,
			bInvuln ? TEXT("true") : TEXT("false"), AttackCooldown);
	}
}

void AWolf::MulticastPlayAttack_Implementation()
{
	USkeletalMeshComponent* BodyMesh = GetMesh();
	if (AttackMontage == nullptr || BodyMesh == nullptr || BodyMesh->GetSkeletalMeshAsset() == nullptr)
	{
		return;
	}

	if (HasActiveAnimBlueprint())
	{
		if (UAnimInstance* AnimInst = BodyMesh->GetAnimInstance())
		{
			AnimInst->Montage_Play(AttackMontage, 1.0f);
		}
	}
	else if (UAnimSequenceBase* AttackSeq = ExtractSequenceFromMontage(AttackMontage))
	{
		bPlayingHitReactionSequence = true;
		BodyMesh->PlayAnimation(AttackSeq, false);

		const float RestoreDelay = FMath::Max(0.25f, AttackSeq->GetPlayLength());
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(HitReactionRestoreTimerHandle);
			World->GetTimerManager().SetTimer(
				HitReactionRestoreTimerHandle,
				this,
				&AWolf::RestoreLocomotionAfterHitReaction,
				RestoreDelay,
				false
			);
		}
	}
}

void AWolf::TriggerHowlServer()
{
	if (!HasAuthority() || AnimalState == EAnimalState::Dead || bPlayingHitReactionSequence || bIsHowling)
	{
		return;
	}

	HowlCooldownRemaining = HowlCooldownSeconds;
	NextHowlDelayRemaining = FMath::FRandRange(HowlMinRandomDelay, FMath::Max(HowlMinRandomDelay, HowlMaxRandomDelay));

	UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Wolf Howl: '%s' triggered (Cooldown=%.1fs, NextDelay=%.1fs)"),
		*GetNameSafe(this), HowlCooldownSeconds, NextHowlDelayRemaining);

	UAISense_Hearing::ReportNoiseEvent(GetWorld(), GetActorLocation(), 1.0f, this, 0.f, FName(TEXT("WolfHowl")));
	MulticastPlayHowl();
}

void AWolf::MulticastPlayHowl_Implementation()
{
	if (AnimalState == EAnimalState::Dead)
	{
		return;
	}

	if (HowlSound != nullptr)
	{
		UGameplayStatics::PlaySoundAtLocation(this, HowlSound, GetActorLocation(), 1.0f, 1.0f, 0.0f, HowlSoundAttenuation);
	}

	USkeletalMeshComponent* BodyMesh = GetMesh();
	if (BodyMesh == nullptr || BodyMesh->GetSkeletalMeshAsset() == nullptr || HowlMontage == nullptr)
	{
		UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Wolf Howl: '%s' completed (audio-only / no montage)"),
			*GetNameSafe(this));
		return;
	}

	float RestoreDelay = FMath::Max(0.25f, HowlMontage->GetPlayLength());
	if (HasActiveAnimBlueprint())
	{
		if (UAnimInstance* AnimInst = BodyMesh->GetAnimInstance())
		{
			const float PlayedLen = AnimInst->Montage_Play(HowlMontage, 1.0f);
			if (PlayedLen > 0.f)
			{
				RestoreDelay = PlayedLen;
			}
			bIsHowling = true;
		}
	}
	else if (UAnimSequenceBase* HowlSeq = ExtractSequenceFromMontage(HowlMontage))
	{
		bIsHowling = true;
		bPlayingHitReactionSequence = true;
		BodyMesh->PlayAnimation(HowlSeq, false);
		RestoreDelay = FMath::Max(0.25f, HowlSeq->GetPlayLength());
	}

	if (bIsHowling)
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(HowlFinishTimerHandle);
			World->GetTimerManager().SetTimer(
				HowlFinishTimerHandle,
				this,
				&AWolf::FinishHowl,
				RestoreDelay,
				false
			);
		}
	}
}

void AWolf::FinishHowl()
{
	bIsHowling = false;
	bPlayingHitReactionSequence = false;

	if (AnimalState != EAnimalState::Dead)
	{
		UpdateSingleSequenceAnimation(true);
	}

	UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Wolf Howl: '%s' completed"), *GetNameSafe(this));
}
