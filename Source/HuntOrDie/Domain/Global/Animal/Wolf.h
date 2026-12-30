#pragma once

#include "CoreMinimal.h"
#include "Domain/Global/Animal/AnimalCharacterBase.h"
#include "Wolf.generated.h"

class UAnimMontage;
class USoundAttenuation;
class USoundBase;

/**
 * Hostile wild animal (Wolf):
 * MaxHealth = 45, MeatDropCount = 2 (pop-up), PatrolRadius = 1500,
 * pauses every 10s for IdleAnim, chases at 600 speed, attacks every 3.0s within 70 units.
 */
UCLASS(Blueprintable)
class HUNTORDIE_API AWolf : public AAnimalCharacterBase
{
	GENERATED_BODY()

public:
	AWolf();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void OnPlayerSightedServer(AActor* PlayerActor) override;
	virtual void OnDamagedByAttackerServer(AActor* AttackerActor) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animal|Combat")
	TObjectPtr<UAnimMontage> AttackMontage = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animal|Combat", meta = (ClampMin = "1.0"))
	float AttackDamage = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animal|Combat", meta = (ClampMin = "0.5"))
	float AttackCooldown = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animal|Combat", meta = (ClampMin = "30.0"))
	float AttackRange = 160.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animal|Patrol", meta = (ClampMin = "1.0"))
	float PatrolBeforeIdleDuration = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animal|Patrol", meta = (ClampMin = "0.5"))
	float IdlePauseDuration = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wolf|Howl")
	TObjectPtr<UAnimMontage> HowlMontage = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wolf|Howl")
	TObjectPtr<USoundBase> HowlSound = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wolf|Howl")
	TObjectPtr<USoundAttenuation> HowlSoundAttenuation = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wolf|Howl", meta = (ClampMin = "1.0"))
	float HowlCooldownSeconds = 20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wolf|Howl", meta = (ClampMin = "0.0"))
	float HowlMinRandomDelay = 5.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wolf|Howl", meta = (ClampMin = "0.0"))
	float HowlMaxRandomDelay = 15.0f;

protected:
	TWeakObjectPtr<AActor> LockedTarget;
	float PatrolTimer = 0.f;
	float IdleTimer = 0.f;
	float AttackCooldownRemaining = 0.f;
	float HowlCooldownRemaining = 0.f;
	float NextHowlDelayRemaining = 0.f;
	bool bIsHowling = false;
	FTimerHandle HowlFinishTimerHandle;

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastPlayAttack();

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastPlayHowl();

	void StartChasingTarget(AActor* Target);
	void MoveToRandomPatrolPoint();
	void ExecuteAttackOnTarget();
	void TriggerHowlServer();
	void FinishHowl();
};
