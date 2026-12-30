#include "AnimalCharacterBase.h"
#include "AIController.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/AnimSingleNodeInstance.h"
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
	}

	ApplyStateVisualsAndSpeed(AnimalState);
	UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Animal BeginPlay [%s]: '%s' State=%s"),
		HasAuthority() ? TEXT("Server") : TEXT("Client"),
		*GetNameSafe(this),
		*AnimalStateToString(AnimalState));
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
	UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Animal OnRep_AnimalState [Client]: '%s' State=%s"),
		*GetNameSafe(this), *AnimalStateToString(AnimalState));
	ApplyStateVisualsAndSpeed(AnimalState);
}

bool AAnimalCharacterBase::HasActiveAnimBlueprint() const
{
	const USkeletalMeshComponent* BodyMesh = GetMesh();
	return BodyMesh != nullptr
		&& BodyMesh->GetAnimationMode() == EAnimationMode::AnimationBlueprint
		&& BodyMesh->AnimClass != nullptr
		&& BodyMesh->GetAnimInstance() != nullptr
		&& !BodyMesh->GetAnimInstance()->IsA<UAnimSingleNodeInstance>();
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

	// If no AnimBlueprint is active, play the extracted sequence from the montage
	if (!HasActiveAnimBlueprint())
	{
		UpdateSingleSequenceAnimation(false);
	}
	else if (UAnimInstance* AnimInst = BodyMesh->GetAnimInstance())
	{
		UAnimMontage* TargetMontage = nullptr;
		if (State == EAnimalState::Idle)
		{
			TargetMontage = IdleMontage;
		}
		else if (State == EAnimalState::Patrol)
		{
			TargetMontage = WalkMontage;
		}
		else if (State == EAnimalState::Flee || State == EAnimalState::Chase)
		{
			TargetMontage = RunMontage;
		}

		if (TargetMontage != nullptr && !AnimInst->Montage_IsPlaying(TargetMontage))
		{
			AnimInst->Montage_Play(TargetMontage, 1.0f);
		}
	}
}

UAnimSequenceBase* AAnimalCharacterBase::ExtractSequenceFromMontage(const UAnimMontage* Montage)
{
	if (Montage != nullptr && Montage->SlotAnimTracks.Num() > 0)
	{
		const TArray<FAnimSegment>& Segments = Montage->SlotAnimTracks[0].AnimTrack.AnimSegments;
		if (Segments.Num() > 0)
		{
			return Segments[0].GetAnimReference();
		}
	}
	return nullptr;
}

void AAnimalCharacterBase::UpdateSingleSequenceAnimation(bool bForceReplay)
{
	if (bPlayingHitReactionSequence || AnimalState == EAnimalState::Dead)
	{
		return;
	}

	USkeletalMeshComponent* BodyMesh = GetMesh();
	if (BodyMesh == nullptr || BodyMesh->GetSkeletalMeshAsset() == nullptr)
	{
		return;
	}

	if (HasActiveAnimBlueprint())
	{
		return;
	}

	UAnimMontage* TargetMontage = nullptr;
	if (AnimalState == EAnimalState::Idle)
	{
		TargetMontage = IdleMontage;
	}
	else if (AnimalState == EAnimalState::Patrol)
	{
		TargetMontage = WalkMontage;
	}
	else if (AnimalState == EAnimalState::Flee || AnimalState == EAnimalState::Chase)
	{
		TargetMontage = RunMontage;
	}

	UAnimSequenceBase* TargetAnim = ExtractSequenceFromMontage(TargetMontage);
	if (TargetAnim != nullptr && (bForceReplay || TargetAnim != LastPlayedSequenceAnim))
	{
		LastPlayedSequenceAnim = TargetAnim;
		BodyMesh->PlayAnimation(TargetAnim, true);
		UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Animal Anim [%s]: '%s' State=%s -> Playing '%s' (from '%s')"),
			HasAuthority() ? TEXT("Server") : TEXT("Client"),
			*GetNameSafe(this), *AnimalStateToString(AnimalState), *GetNameSafe(TargetAnim), *GetNameSafe(TargetMontage));
	}
}

void AAnimalCharacterBase::RestoreLocomotionAfterHitReaction()
{
	bPlayingHitReactionSequence = false;
	UpdateSingleSequenceAnimation(true);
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

	USkeletalMeshComponent* BodyMesh = GetMesh();
	if (BodyMesh == nullptr || BodyMesh->GetSkeletalMeshAsset() == nullptr)
	{
		return;
	}

	if (HasActiveAnimBlueprint())
	{
		if (UAnimInstance* AnimInst = BodyMesh->GetAnimInstance())
		{
			if (HitReactionMontage != nullptr)
			{
				AnimInst->Montage_Play(HitReactionMontage, 1.0f);
			}
		}
	}
	else
	{
		if (UAnimSequenceBase* HitSeq = ExtractSequenceFromMontage(HitReactionMontage))
		{
			bPlayingHitReactionSequence = true;
			BodyMesh->PlayAnimation(HitSeq, false);

			const float RestoreDelay = FMath::Max(0.15f, HitSeq->GetPlayLength());
			if (UWorld* World = GetWorld())
			{
				World->GetTimerManager().ClearTimer(HitReactionRestoreTimerHandle);
				World->GetTimerManager().SetTimer(
					HitReactionRestoreTimerHandle,
					this,
					&AAnimalCharacterBase::RestoreLocomotionAfterHitReaction,
					RestoreDelay,
					false
				);
			}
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

	MulticastPlayDeath();

	float DestroyDelay = 0.25f;
	if (DeathMontage != nullptr)
	{
		DestroyDelay = FMath::Max(0.25f, DeathMontage->GetPlayLength());
	}

	UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Animal Death Start: '%s' at %s (Delay=%.2fs, MeatDrops=%d)"),
		*GetNameSafe(this), *GetActorLocation().ToString(), DestroyDelay, MeatDropCount);

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			DeathDestroyTimerHandle,
			this,
			&AAnimalCharacterBase::OnDeathAnimationFinished,
			DestroyDelay,
			false
		);
	}
}

void AAnimalCharacterBase::MulticastPlayDeath_Implementation()
{
	bPlayingHitReactionSequence = false;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(HitReactionRestoreTimerHandle);
	}

	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	USkeletalMeshComponent* BodyMesh = GetMesh();
	if (BodyMesh == nullptr || BodyMesh->GetSkeletalMeshAsset() == nullptr)
	{
		return;
	}

	if (HasActiveAnimBlueprint())
	{
		if (UAnimInstance* AnimInst = BodyMesh->GetAnimInstance())
		{
			if (DeathMontage != nullptr)
			{
				AnimInst->Montage_Play(DeathMontage, 1.0f);
			}
		}
	}
	else
	{
		if (UAnimSequenceBase* DeathSeq = ExtractSequenceFromMontage(DeathMontage))
		{
			BodyMesh->PlayAnimation(DeathSeq, false);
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
		const float OffsetDist = bPopUpLaunch ? 40.f : 0.f;
		FVector SpawnLoc = BaseLoc + FVector(FMath::Cos(AngleRad) * OffsetDist, FMath::Sin(AngleRad) * OffsetDist, 0.f);
		FHitResult GroundHit;
		FCollisionQueryParams GroundParams(SCENE_QUERY_STAT(MeatGroundTrace), false, this);
		if (World->LineTraceSingleByChannel(GroundHit, SpawnLoc + FVector(0.f, 0.f, 120.f), SpawnLoc - FVector(0.f, 0.f, 300.f), ECC_WorldStatic, GroundParams))
		{
			SpawnLoc.Z = GroundHit.Location.Z + 100.f;
		}
		else
		{
			SpawnLoc.Z += 100.f;
		}
		const FRotator SpawnRot(0.f, FMath::FRandRange(0.f, 360.f), 0.f);

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

		if (APickupable* SpawnedMeat = World->SpawnActor<APickupable>(MeatPickupClass, SpawnLoc, SpawnRot, Params))
		{
			SpawnedMeat->SetIdleMotionEnabled(true);

			UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Animal Meat Spawned: '%s'[%d/%d] Floating+100Z at %s"),
				*GetNameSafe(SpawnedMeat), i + 1, MeatDropCount, *SpawnLoc.ToString());
		}
	}
}

void AAnimalCharacterBase::OnDeathAnimationFinished()
{
	if (!HasAuthority())
	{
		return;
	}

	UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Animal Death Finished: '%s' -> Spawning Meat (%d) & Destroying"),
		*GetNameSafe(this), MeatDropCount);

	SpawnMeatDropsServer();
	Destroy();
}
