#pragma once

#include "CoreMinimal.h"
#include "../../PickupAble/Pickupable.h"
#include "Sword.generated.h"

class UNiagaraComponent;

/**
 * Replicated melee sword pickup/equippable actor.
 */
UCLASS()
class HUNTORDIE_API ASword : public APickupable
{
	GENERATED_BODY()

public:
	ASword();

	UFUNCTION(BlueprintPure, Category = "Sword|Combat")
	float GetCombo1Damage() const { return Combo1Damage; }

	UFUNCTION(BlueprintPure, Category = "Sword|Combat")
	float GetCombo2Damage() const { return Combo2Damage; }

	UFUNCTION(BlueprintPure, Category = "Sword|Combat")
	float GetAttackRange() const { return AttackRange; }

	UFUNCTION(BlueprintPure, Category = "Sword|Combat")
	float GetAttackRadius() const { return AttackRadius; }

	UFUNCTION(BlueprintPure, Category = "Sword|Combat")
	float GetBlockAngle() const { return BlockAngle; }

	UFUNCTION(BlueprintPure, Category = "Sword|Combat")
	float GetMaxStunDuration() const { return MaxStunDuration; }

	UFUNCTION(BlueprintPure, Category = "Sword|Combat")
	float GetComboWindowTime() const { return ComboWindowTime; }

	UFUNCTION(BlueprintPure, Category = "Sword|Combat")
	float GetAttackCooldown() const { return AttackCooldown; }

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastSetSlashTrailActive(bool bActive);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastPlayBlockImpactVFX();

protected:
	/** Optional Niagara slash trail VFX attached to the sword mesh. */
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Sword|VFX")
	TObjectPtr<UNiagaraComponent> SlashTrailVFX;

	/** Optional Niagara spark/impact VFX burst when a strike is blocked. */
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Sword|VFX")
	TObjectPtr<UNiagaraComponent> BlockImpactVFX;

	/** Damage dealt by Sword Combo Attack 1. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sword|Combat", meta = (ClampMin = "0.0"))
	float Combo1Damage = 35.f;

	/** Damage dealt by Sword Combo Attack 2. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sword|Combat", meta = (ClampMin = "0.0"))
	float Combo2Damage = 45.f;

	/** Forward reach (cm) of the sword hit sweep. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sword|Combat", meta = (ClampMin = "50.0"))
	float AttackRange = 220.f;

	/** Sphere radius (cm) of the sword hit sweep. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sword|Combat", meta = (ClampMin = "10.0"))
	float AttackRadius = 45.f;

	/** Frontal cone angle (degrees) within which blocking negates incoming sword strikes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sword|Combat", meta = (ClampMin = "10.0", ClampMax = "360.0"))
	float BlockAngle = 120.0f;

	/** Maximum duration (seconds) the attacker is staggered when blocked (clamped against stun montage length). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sword|Combat", meta = (ClampMin = "0.1"))
	float MaxStunDuration = 1.0f;

	/** Time window (seconds) after Attack 1 to chain into Combo Attack 2. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sword|Combat", meta = (ClampMin = "0.1"))
	float ComboWindowTime = 0.65f;

	/** Swing duration / cooldown (seconds) before Attack 1 finishes or chains into Attack 2. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sword|Combat", meta = (ClampMin = "0.1"))
	float AttackCooldown = 0.85f;
};
