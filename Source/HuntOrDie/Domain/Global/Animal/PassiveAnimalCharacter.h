#pragma once

#include "CoreMinimal.h"
#include "Domain/Global/Animal/AnimalCharacterBase.h"
#include "PassiveAnimalCharacter.generated.h"

/**
 * Passive wildlife base class (Idle 15s, Patrol 1000u, Flee at 650 speed with 3s away-direction refresh).
 */
UCLASS(Abstract, Blueprintable)
class HUNTORDIE_API APassiveAnimalCharacter : public AAnimalCharacterBase
{
	GENERATED_BODY()

public:
	APassiveAnimalCharacter();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void OnPlayerSightedServer(AActor* PlayerActor) override;
	virtual void OnDamagedByAttackerServer(AActor* AttackerActor) override;

protected:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animal|Passive", meta = (ClampMin = "1.0"))
	float IdleDuration = 15.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animal|Passive", meta = (ClampMin = "0.5"))
	float FleeDirectionInterval = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animal|Passive", meta = (ClampMin = "500.0"))
	float SafeFleeDistance = 2200.f;

	TWeakObjectPtr<AActor> ThreatActor;
	float StateElapsed = 0.f;
	float FleeRefreshElapsed = 0.f;

	void EnterIdleState();
	void EnterPatrolState();
	void StartFleeingFrom(AActor* InThreat);
	void MoveToRandomPatrolPoint();
	void MoveAwayFromThreat();
};
