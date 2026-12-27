#pragma once

#include "CoreMinimal.h"
#include "../EquipItem/EquipItem.h"
#include "TimerManager.h"
#include "Weapon.generated.h"

UENUM(BlueprintType)
enum class EFireMode : uint8
{
	Single   UMETA(DisplayName = "Single"),
	FullAuto UMETA(DisplayName = "FullAuto")
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FOnWeaponAmmoChanged, int32, MagAmmo, int32, MaxMag, int32, ReserveAmmo, int32, MaxReserve);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnWeaponFireModeChanged, EFireMode, NewFireMode);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnWeaponReloadStateChanged, bool, bReloading);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnWeaponFired);

/**
 * Server-authoritative, replicated weapon actor with magazine/reserve ammo,
 * Single/FullAuto fire modes (600 RPM), timed reload, and non-droppable behavior.
 */
UCLASS()
class HUNTORDIE_API AWeapon : public AEquipItem
{
	GENERATED_BODY()

public:
	AWeapon();

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Unequip(bool bDetachFromParent = true) override;

	/** Initializes weapon state from the owning character's persisted ammo/fire mode. Server only. */
	UFUNCTION(BlueprintCallable, Category = "Weapon")
	void InitializeFromOwnerState(int32 InMagAmmo, int32 InReserveAmmo, EFireMode InFireMode);

	/** Starts firing (single shot or continuous 600 RPM auto). Server only. */
	UFUNCTION(BlueprintCallable, Category = "Weapon|Combat")
	void StartFire();

	/** Stops automatic firing. Server only. */
	UFUNCTION(BlueprintCallable, Category = "Weapon|Combat")
	void StopFire();

	/** Toggles between Single and FullAuto fire modes. Server only. */
	UFUNCTION(BlueprintCallable, Category = "Weapon|Combat")
	void ToggleFireMode();

	/** Starts a timed reload if Mag < MaxMag and Reserve > 0. Server only. */
	UFUNCTION(BlueprintCallable, Category = "Weapon|Combat")
	void StartReload();

	/** Adds ammo to reserve, clamped to MaxReserveAmmo. Returns actual rounds added. Server only. */
	UFUNCTION(BlueprintCallable, Category = "Weapon|Ammo")
	int32 AddReserveAmmo(int32 Amount);

	/** Resets all weapon ammo and cancels active timers on player death. Server only. */
	UFUNCTION(BlueprintCallable, Category = "Weapon")
	void ResetWeaponOnDeath();

	UFUNCTION(BlueprintPure, Category = "Weapon|Ammo")
	int32 GetCurrentMagAmmo() const { return CurrentMagAmmo; }

	UFUNCTION(BlueprintPure, Category = "Weapon|Ammo")
	int32 GetMaxMagAmmo() const { return MaxMagAmmo; }

	UFUNCTION(BlueprintPure, Category = "Weapon|Ammo")
	int32 GetCurrentReserveAmmo() const { return CurrentReserveAmmo; }

	UFUNCTION(BlueprintPure, Category = "Weapon|Ammo")
	int32 GetMaxReserveAmmo() const { return MaxReserveAmmo; }

	UFUNCTION(BlueprintPure, Category = "Weapon|Combat")
	EFireMode GetCurrentFireMode() const { return CurrentFireMode; }

	UFUNCTION(BlueprintPure, Category = "Weapon|Combat")
	bool IsReloading() const { return bIsReloading; }

	UPROPERTY(BlueprintAssignable, Category = "Weapon|Events")
	FOnWeaponAmmoChanged OnAmmoChanged;

	UPROPERTY(BlueprintAssignable, Category = "Weapon|Events")
	FOnWeaponFireModeChanged OnFireModeChanged;

	UPROPERTY(BlueprintAssignable, Category = "Weapon|Events")
	FOnWeaponReloadStateChanged OnReloadStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "Weapon|Events")
	FOnWeaponFired OnWeaponFired;

protected:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|Ammo", meta = (ClampMin = "1"))
	int32 MaxMagAmmo = 30;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_AmmoState, Category = "Weapon|Ammo")
	int32 CurrentMagAmmo = 30;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|Ammo", meta = (ClampMin = "0"))
	int32 MaxReserveAmmo = 60;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_AmmoState, Category = "Weapon|Ammo")
	int32 CurrentReserveAmmo = 60;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_FireMode, Category = "Weapon|Combat")
	EFireMode CurrentFireMode = EFireMode::FullAuto;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_IsReloading, Category = "Weapon|Combat")
	bool bIsReloading = false;

	/** 600 RPM = 0.1s between shots. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|Combat", meta = (ClampMin = "0.02"))
	float FireInterval = 0.1f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|Combat", meta = (ClampMin = "0.1"))
	float ReloadDuration = 1.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|Combat", meta = (ClampMin = "100.0"))
	float FireTraceDistance = 10000.f;

	/** Server-authoritative single shot execution. */
	virtual void Fire();

	/** Placeholder hook for weapon recoil implementation. */
	virtual void ApplyRecoil();

	UFUNCTION()
	void OnRep_AmmoState();

	UFUNCTION()
	void OnRep_FireMode();

	UFUNCTION()
	void OnRep_IsReloading();

private:
	void CompleteReload();
	void BroadcastAmmoChanged();

	FTimerHandle AutoFireTimerHandle;
	FTimerHandle ReloadTimerHandle;
	double LastFireTime = -10.0;
};
