#include "AnimalCharacterBase.h"
#include "AIController.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequenceBase.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Domain/Global/Animal/AnimalAIController.h"
#include "Domain/ItemManage/PickupAble/Pickupable.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HuntOrDie.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

AAnimalCharacterBase::AAnimalCharacterBase()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicateMovement(true);

	AIControllerClass = AAnimalAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.f, 540.f, 0.f);
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
	bUseControllerRotationYaw = false;
}

void AAnimalCharacterBase::BeginPlay()
{
	Super::BeginPlay();

	SpawnLocation = GetActorLocation();

	if (HasAuthority())
	{
		Health = MaxHealth;
		ApplyStateVisualsAndSpeed(AnimalState);
	}
}

void AAnimalCharacterBase::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AAnimalCharacterBase, Health);
	DOREPLIFETIME(AAnimalCharacterBase, AnimalState);
}

FString AAnimalCharacterBase::AnimalStateToString(EAnimalState State)
{
	switch (State)
	{
	case EAnimalState::Idle:   return TEXT("Idle");
	case EAnimalState::Patrol: return TEXT("Patrol");
	case EAnimalState::Flee:   return TEXT("Flee");
	case EAnimalState::Chase:  return TEXT("Chase");
	case EAnimalState::Attack: return TEXT("Attack");
	case EAnimalState::Dead:   return TEXT("Dead");
	default:                   return TEXT("Unknown");
	}
}

void AAnimalCharacterBase::SetAnimalStateServer(EAnimalState NewState)
{
	if (!HasAuthority() || AnimalState == NewState)
	{
		return;
	}

	const EAnimalState OldState = AnimalState;
	AnimalState = NewState;
	ApplyStateVisualsAndSpeed(AnimalState);
	ForceNetUpdate();

	UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Animal StateChange: '%s' (%s -> %s)"),
		*GetNameSafe(this), *AnimalStateToString(OldState), *AnimalStateToString(NewState));
}

void AAnimalCharacterBase::OnRep_Health()
{
}

void AAnimalCharacterBase::OnRep_AnimalState()
{
	ApplyStateVisualsAndSpeed(AnimalState);
}

void AAnimalCharacterBase::ApplyStateVisualsAndSpeed(EAnimalState State)
{
	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		if (State == EAnimalState::Flee || State == EAnimalState::Chase)
		{
			MoveComp->MaxWalkSpeed = RunSpeed;
		}
		else if (State == EAnimalState::Patrol)
		{
			MoveComp->MaxWalkSpeed = WalkSpeed;
		}
		else if (State == EAnimalState::Dead)
		{
			MoveComp->StopMovementImmediately();
			MoveComp->DisableMovement();
		}
	}

	USkeletalMeshComponent* BodyMesh = GetMesh();
	if (BodyMesh == nullptr || BodyMesh->GetSkeletalMeshAsset() == nullptr)
	{
		return;
	}

	// If no AnimBlueprint is assigned, fall back to playing the assigned single animation sequence cleanly
	if (BodyMesh->GetAnimInstance() == nullptr && BodyMesh->GetAnimationMode() == EAnimationMode::AnimationBlueprint)
	{
		return;
	}

	if (BodyMesh->GetAnimInstance() == nullptr)
	{
		if (State == EAnimalState::Idle && IdleAnim != nullptr)
		{
			BodyMesh->PlayAnimation(IdleAnim, true);
		}
		else if (State == EAnimalState::Patrol && WalkAnim != nullptr)
		{
			BodyMesh->PlayAnimation(WalkAnim, true);
		}
		else if ((State == EAnimalState::Flee || State == EAnimalState::Chase) && RunAnim != nullptr)
		{
			BodyMesh->PlayAnimation(RunAnim, true);
		}
	}
	else if ((State == EAnimalState::Flee || State == EAnimalState::Chase) && RunMontage != nullptr)
	{
		if (UAnimInstance* AnimInst = BodyMesh->GetAnimInstance())
		{
			if (!AnimInst->Montage_IsPlaying(RunMontage))
			{
				AnimInst->Montage_Play(RunMontage, 1.0f);
			}
		}
	}
}

float AAnimalCharacterBase::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	const float ActualDamage = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	if (!HasAuthority() || AnimalState == EAnimalState::Dead || DamageAmount <= 0.f)
	{
		return 0.f;
	}

	Health = FMath::Max(0.f, Health - DamageAmount);
	AActor* Attacker = (EventInstigator && EventInstigator->GetPawn()) ? Cast<AActor>(EventInstigator->GetPawn()) : DamageCauser;

	UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Animal Hit: '%s' took %.1f dmg from '%s' (HP: %.1f/%.1f)"),
		*GetNameSafe(this), DamageAmount, *GetNameSafe(Attacker), Health, MaxHealth);

	MulticastPlayHitReaction();

	if (Health <= 0.f)
	{
		HandleDeathServer();
	}
	else if (Attacker != nullptr)
	{
		OnDamagedByAttackerServer(Attacker);
	}

	return DamageAmount;
}

void AAnimalCharacterBase::MulticastPlayHitReaction_Implementation()
{
	if (HurtSound != nullptr)
	{
		UGameplayStatics::PlaySoundAtLocation(this, HurtSound, GetActorLocation());
	}

	if (HitReactionMontage != nullptr && GetMesh() != nullptr)
	{
		if (UAnimInstance* AnimInst = GetMesh()->GetAnimInstance())
		{
			AnimInst->Montage_Play(HitReactionMontage, 1.0f);
		}
	}
}

void AAnimalCharacterBase::HandleDeathServer()
{
	if (!HasAuthority() || AnimalState == EAnimalState::Dead)
	{
		return;
	}

	SetAnimalStateServer(EAnimalState::Dead);

	if (AAIController* AIC = Cast<AAIController>(GetController()))
	{
		AIC->StopMovement();
		AIC->UnPossess();
	}

	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Animal Died: '%s' at %s (MeatDrops=%d)"),
		*GetNameSafe(this), *GetActorLocation().ToString(), MeatDropCount);

	MulticastPlayDeath();
	SpawnMeatDropsServer();

	float DestroyDelay = 0.6f;
	if (DeathMontage != nullptr)
	{
		DestroyDelay = FMath::Max(0.4f, DeathMontage->GetPlayLength());
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			DeathDestroyTimerHandle,
			this,
			&AAnimalCharacterBase::DestroyAnimalAfterDeath,
			DestroyDelay,
			false
		);
	}
}

void AAnimalCharacterBase::MulticastPlayDeath_Implementation()
{
	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	if (DeathMontage != nullptr && GetMesh() != nullptr)
	{
		if (UAnimInstance* AnimInst = GetMesh()->GetAnimInstance())
		{
			AnimInst->Montage_Play(DeathMontage, 1.0f);
		}
	}
}

void AAnimalCharacterBase::SpawnMeatDropsServer()
{
	UWorld* World = GetWorld();
	if (!HasAuthority() || World == nullptr || MeatPickupClass == nullptr || MeatDropCount <= 0)
	{
		return;
	}

	const FVector BaseLoc = GetActorLocation() + FVector(0.f, 0.f, 35.f);
	const bool bPopUpLaunch = (MeatDropCount >= 2);

	for (int32 i = 0; i < MeatDropCount; ++i)
	{
		const float AngleRad = FMath::FRandRange(0.f, 2.f * PI);
		const float OffsetDist = bPopUpLaunch ? 25.f : 0.f;
		const FVector SpawnLoc = BaseLoc + FVector(FMath::Cos(AngleRad) * OffsetDist, FMath::Sin(AngleRad) * OffsetDist, 0.f);
		const FRotator SpawnRot(0.f, FMath::FRandRange(0.f, 360.f), 0.f);

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

		if (APickupable* SpawnedMeat = World->SpawnActor<APickupable>(MeatPickupClass, SpawnLoc, SpawnRot, Params))
		{
			if (bPopUpLaunch)
			{
				SpawnedMeat->SetDroppedState(true);
				if (UStaticMeshComponent* MeshComp = SpawnedMeat->GetItemMesh())
				{
					const FVector PopImpulse(FMath::Cos(AngleRad) * 140.f, FMath::Sin(AngleRad) * 140.f, 320.f);
					MeshComp->AddImpulse(PopImpulse, NAME_None, true);
				}
			}

			UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Animal Meat Spawned: '%s'[%d/%d] PopUp=%s at %s"),
				*GetNameSafe(SpawnedMeat), i + 1, MeatDropCount, bPopUpLaunch ? TEXT("true") : TEXT("false"), *SpawnLoc.ToString());
		}
	}
}

void AAnimalCharacterBase::DestroyAnimalAfterDeath()
{
	Destroy();
}
