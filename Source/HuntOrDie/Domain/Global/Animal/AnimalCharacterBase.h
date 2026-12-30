#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AnimalCharacterBase.generated.h"

class AActor;
class APickupable;
class UAnimMontage;
class UAnimSequenceBase;
class USoundBase;

UENUM(BlueprintType)
enum class EAnimalState : uint8
{
	Idle,
	Patrol,
	Flee,
	Chase,
	Attack,
	Dead
};

/**
 * Shared replicated base character for all HuntOrDie wildlife (Fox, Boar, Wolf).
 * All asset pointers (Mesh, AnimSequences, Montages, HurtSound, MeatPickupClass) are safely nullable.
 */
UCLASS(Abstract, Blueprintable)
class HUNTORDIE_API AAnimalCharacterBase : public ACharacter
{
	GENERATED_BODY()

public:
	AAnimalCharacterBase();

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, class AController* EventInstigator, AActor* DamageCauser) override;

	UFUNCTION(BlueprintPure, Category = "Animal|State")
	EAnimalState GetAnimalState() const { return AnimalState; }

	UFUNCTION(BlueprintPure, Category = "Animal|Health")
	float GetHealth() const { return Health; }

	UFUNCTION(BlueprintPure, Category = "Animal|Health")
	float GetMaxHealth() const { return MaxHealth; }

	UFUNCTION(BlueprintPure, Category = "Animal|AI")
	FVector GetSpawnLocation() const { return SpawnLocation; }

	UFUNCTION(BlueprintPure, Category = "Animal|AI")
	float GetPatrolRadius() const { return PatrolRadius; }

	/** Called on server by AAnimalAIController when Sight perception spots a player. */
	virtual void OnPlayerSightedServer(AActor* PlayerActor) {}

	/** Called on server when this animal takes damage from an attacker. */
	virtual void OnDamagedByAttackerServer(AActor* AttackerActor) {}

	/** Server-authoritative state transition + movement speed + animation sync. */
	UFUNCTION(BlueprintCallable, Category = "Animal|State")
	void SetAnimalStateServer(EAnimalState NewState);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animal|Health", meta = (ClampMin = "1.0"))
	float MaxHealth = 30.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_Health, Category = "Animal|Health")
	float Health = 30.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animal|Movement", meta = (ClampMin = "100.0"))
	float PatrolRadius = 1000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animal|Movement", meta = (ClampMin = "10.0"))
	float WalkSpeed = 220.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animal|Movement", meta = (ClampMin = "10.0"))
	float RunSpeed = 600.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animal|Audio")
	TObjectPtr<USoundBase> HurtSound = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animal|Animation")
	TObjectPtr<UAnimMontage> IdleMontage = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animal|Animation")
	TObjectPtr<UAnimMontage> WalkMontage = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animal|Animation")
	TObjectPtr<UAnimMontage> RunMontage = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animal|Animation")
	TObjectPtr<UAnimMontage> HitReactionMontage = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animal|Animation")
	TObjectPtr<UAnimMontage> DeathMontage = nullptr;

	/** Meat pickup class spawned on death (should inherit from APickupable). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animal|Loot")
	TSubclassOf<APickupable> MeatPickupClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animal|Loot", meta = (ClampMin = "1", ClampMax = "5"))
	int32 MeatDropCount = 1;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Animal|AI")
	FVector SpawnLocation = FVector::ZeroVector;

protected:
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_AnimalState, Category = "Animal|State")
	EAnimalState AnimalState = EAnimalState::Idle;

	FTimerHandle DeathDestroyTimerHandle;
	FTimerHandle HitReactionRestoreTimerHandle;
	bool bPlayingHitReactionSequence = false;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequenceBase> LastPlayedSequenceAnim = nullptr;

	void UpdateSingleSequenceAnimation(bool bForceReplay = false);
	void RestoreLocomotionAfterHitReaction();
	bool HasActiveAnimBlueprint() const;
	static UAnimSequenceBase* ExtractSequenceFromMontage(const UAnimMontage* Montage);
	void OnDeathAnimationFinished();

	UFUNCTION()
	void OnRep_Health();

	UFUNCTION()
	void OnRep_AnimalState();

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastPlayHitReaction();

	UFUNCTION(NetMulticast, Reliable)
	void MulticastPlayDeath();

	virtual void ApplyStateVisualsAndSpeed(EAnimalState State);
	virtual void HandleDeathServer();
	void SpawnMeatDropsServer();

	static FString AnimalStateToString(EAnimalState State);
};
