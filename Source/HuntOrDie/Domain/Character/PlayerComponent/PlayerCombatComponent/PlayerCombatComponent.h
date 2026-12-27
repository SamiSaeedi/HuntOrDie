#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "PlayerCombatComponent.generated.h"

class UPlayerAttribute;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnPlayerDeath);

UENUM(BlueprintType)
enum class EPlayerCombatState : uint8
{
	Idle,
	Attacking
};

/**
 * Server-authoritative component that manages player combat state and death.
 * Health ownership remains with UPlayerAttribute.
 */
UCLASS(ClassGroup = (Player), meta = (BlueprintSpawnableComponent))
class HUNTORDIE_API UPlayerCombatComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UPlayerCombatComponent();

	virtual void BeginPlay() override;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Entry point for player attack requests. Only effective on the server. */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void Attack();

	/** Returns whether the player is currently allowed to attack. */
	UFUNCTION(BlueprintPure, Category = "Combat")
	bool CanAttack() const;

	/** Applies incoming damage through PlayerAttribute. Only effective on the server. */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void ReceiveDamage(float Damage);

	/** Returns whether the player is alive based on health and death state. */
	UFUNCTION(BlueprintPure, Category = "Combat")
	bool IsAlive() const;

	/** Marks the player as dead. Only effective on the server and only once. */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void Die();

	/** Broadcast on the server and on clients when the player dies. */
	UPROPERTY(BlueprintAssignable, Category = "Combat")
	FOnPlayerDeath OnPlayerDeath;

protected:
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_IsDead, Category = "Combat")
	bool bIsDead;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Combat")
	EPlayerCombatState CombatState;

	/** Cached reference to the owner's attribute component. */
	UPROPERTY(Transient)
	TObjectPtr<UPlayerAttribute> PlayerAttribute;

	UFUNCTION()
	void OnRep_IsDead();

	UFUNCTION(BlueprintImplementableEvent, Category = "Combat")
	void OnAttackExecuted();

private:
	bool HasServerAuthority() const;
	UPlayerAttribute* GetPlayerAttribute() const;
};
