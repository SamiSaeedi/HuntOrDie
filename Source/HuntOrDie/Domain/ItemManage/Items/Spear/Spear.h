#pragma once

#include "CoreMinimal.h"
#include "../../PickupAble/Pickupable.h"
#include "Spear.generated.h"

class UNiagaraComponent;
class UProjectileMovementComponent;

/**
 * Replicated throwable spear pickup/equipped/projectile actor.
 */
UCLASS()
class HUNTORDIE_API ASpear : public APickupable
{
	GENERATED_BODY()

public:
	ASpear();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual bool CanBePickedUpBy(const AActor* PickingUpActor) const override;

	/** Launches this spear as a server-authoritative projectile along LaunchDirection using ThrowSpeed and ThrownLifetime. */
	UFUNCTION(BlueprintCallable, Category = "Spear|Combat")
	void LaunchAsProjectile(const FVector& LaunchDirection, AActor* ThrowerActor);

	UFUNCTION(BlueprintPure, Category = "Spear|Combat")
	float GetThrowSpeed() const { return ThrowSpeed; }

	UFUNCTION(BlueprintPure, Category = "Spear|Combat")
	float GetThrownLifetime() const { return ThrownLifetime; }

	UFUNCTION(BlueprintPure, Category = "Spear|State")
	bool IsThrownProjectile() const { return bIsThrownProjectile; }

	UFUNCTION(BlueprintPure, Category = "Spear|State")
	bool IsStuckInWorld() const { return bIsStuckInWorld; }

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UProjectileMovementComponent> ProjectileMovement;

	/** Optional Niagara trail VFX attached to the spear mesh (activates while flying). */
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Spear|VFX")
	TObjectPtr<UNiagaraComponent> ThrowTrailVFX;

	/** Damage dealt when a thrown spear hits another character. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spear|Combat", meta = (ClampMin = "0.0"))
	float SpearDamage = 50.f;

	/** Speed (cm/s) used when this spear is thrown as a projectile. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spear|Combat", meta = (ClampMin = "100.0"))
	float ThrowSpeed = 2400.f;

	/** Seconds after being thrown before the spear is automatically destroyed on the server. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spear|Combat", meta = (ClampMin = "0.1"))
	float ThrownLifetime = 5.0f;

	/** Seconds the spear remains stuck in a hit character before detaching and dropping with physics. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spear|Combat", meta = (ClampMin = "0.0"))
	float StickBeforeDropDelay = 1.0f;

	/** Local rotation offset applied during projectile flight so the +Z spear tip points along +X velocity. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Spear|Visual")
	FRotator ThrowRotationOffset = FRotator(-90.f, 0.f, 0.f);

	/** True while the spear is actively flying as a thrown projectile. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_SpearProjectileState, Category = "Spear|State")
	bool bIsThrownProjectile = false;

	/** True after a thrown spear impacts a surface/actor and sticks in the world. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_SpearProjectileState, Category = "Spear|State")
	bool bIsStuckInWorld = false;

	/** True after a character-stuck spear detaches and drops with physics. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_SpearProjectileState, Category = "Spear|State")
	bool bIsPhysicsDroppedAfterHit = false;

	FTimerHandle StickDropTimerHandle;

	UFUNCTION()
	void OnRep_SpearProjectileState();

	UFUNCTION()
	void HandleProjectileStop(const FHitResult& ImpactResult);

	void DropSpearWithPhysicsServer();
	void ApplyThrownProjectileState();
	void ApplyStuckWorldState();
	void ApplyDroppedPhysicsState();
};
