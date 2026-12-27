#include "Weapon.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "HuntOrDie.h"
#include "Net/UnrealNetwork.h"

AWeapon::AWeapon()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
}

void AWeapon::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(AutoFireTimerHandle);
		World->GetTimerManager().ClearTimer(ReloadTimerHandle);
	}

	Super::EndPlay(EndPlayReason);
}

void AWeapon::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AWeapon, CurrentMagAmmo);
	DOREPLIFETIME(AWeapon, CurrentReserveAmmo);
	DOREPLIFETIME(AWeapon, CurrentFireMode);
	DOREPLIFETIME(AWeapon, bIsReloading);
}

void AWeapon::Unequip(bool bDetachFromParent)
{
	if (HasAuthority() && GetWorld() != nullptr)
	{
		GetWorld()->GetTimerManager().ClearTimer(AutoFireTimerHandle);
		GetWorld()->GetTimerManager().ClearTimer(ReloadTimerHandle);
		bIsReloading = false;
	}

	Super::Unequip(bDetachFromParent);
}

void AWeapon::InitializeFromOwnerState(int32 InMagAmmo, int32 InReserveAmmo, EFireMode InFireMode)
{
	if (!HasAuthority())
	{
		return;
	}

	CurrentMagAmmo = FMath::Clamp(InMagAmmo, 0, MaxMagAmmo);
	CurrentReserveAmmo = FMath::Clamp(InReserveAmmo, 0, MaxReserveAmmo);
	CurrentFireMode = InFireMode;
	bIsReloading = false;

	BroadcastAmmoChanged();
	OnFireModeChanged.Broadcast(CurrentFireMode);
	OnReloadStateChanged.Broadcast(bIsReloading);
}

void AWeapon::StartFire()
{
	if (!HasAuthority() || bIsReloading || CurrentMagAmmo <= 0)
	{
		return;
	}

	Fire();

	if (CurrentFireMode == EFireMode::FullAuto && CurrentMagAmmo > 0 && GetWorld() != nullptr)
	{
		GetWorld()->GetTimerManager().SetTimer(
			AutoFireTimerHandle,
			this,
			&AWeapon::Fire,
			FireInterval,
			true
		);
	}
}

void AWeapon::StopFire()
{
	if (!HasAuthority() || GetWorld() == nullptr)
	{
		return;
	}

	GetWorld()->GetTimerManager().ClearTimer(AutoFireTimerHandle);
}

void AWeapon::ToggleFireMode()
{
	if (!HasAuthority())
	{
		return;
	}

	CurrentFireMode = (CurrentFireMode == EFireMode::FullAuto) ? EFireMode::Single : EFireMode::FullAuto;
	if (CurrentFireMode == EFireMode::Single && GetWorld() != nullptr)
	{
		GetWorld()->GetTimerManager().ClearTimer(AutoFireTimerHandle);
	}

	OnFireModeChanged.Broadcast(CurrentFireMode);
}

void AWeapon::StartReload()
{
	if (!HasAuthority() || bIsReloading || CurrentMagAmmo >= MaxMagAmmo || CurrentReserveAmmo <= 0 || GetWorld() == nullptr)
	{
		return;
	}

	StopFire();
	bIsReloading = true;
	OnReloadStateChanged.Broadcast(bIsReloading);

	GetWorld()->GetTimerManager().SetTimer(
		ReloadTimerHandle,
		this,
		&AWeapon::CompleteReload,
		ReloadDuration,
		false
	);
}

void AWeapon::CompleteReload()
{
	if (!HasAuthority() || !bIsReloading)
	{
		return;
	}

	const int32 Needed = FMath::Max(0, MaxMagAmmo - CurrentMagAmmo);
	const int32 ToLoad = FMath::Min(Needed, CurrentReserveAmmo);

	CurrentMagAmmo += ToLoad;
	CurrentReserveAmmo -= ToLoad;
	bIsReloading = false;

	BroadcastAmmoChanged();
	OnReloadStateChanged.Broadcast(bIsReloading);
}

int32 AWeapon::AddReserveAmmo(int32 Amount)
{
	if (!HasAuthority() || Amount <= 0)
	{
		return 0;
	}

	const int32 Previous = CurrentReserveAmmo;
	CurrentReserveAmmo = FMath::Clamp(CurrentReserveAmmo + Amount, 0, MaxReserveAmmo);
	const int32 Added = CurrentReserveAmmo - Previous;

	if (Added > 0)
	{
		BroadcastAmmoChanged();
	}

	return Added;
}

void AWeapon::ResetWeaponOnDeath()
{
	if (!HasAuthority())
	{
		return;
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(AutoFireTimerHandle);
		World->GetTimerManager().ClearTimer(ReloadTimerHandle);
	}

	CurrentMagAmmo = 0;
	CurrentReserveAmmo = 0;
	bIsReloading = false;

	BroadcastAmmoChanged();
	OnReloadStateChanged.Broadcast(bIsReloading);
}

void AWeapon::Fire()
{
	if (!HasAuthority() || GetWorld() == nullptr)
	{
		return;
	}

	if (bIsReloading || CurrentMagAmmo <= 0)
	{
		StopFire();
		return;
	}

	const double CurrentTime = GetWorld()->GetTimeSeconds();
	if (CurrentTime - LastFireTime < (FireInterval * 0.9))
	{
		return;
	}

	LastFireTime = CurrentTime;
	--CurrentMagAmmo;
	BroadcastAmmoChanged();

	// Basic center-screen line trace from owning pawn viewpoint (damage/impact hook)
	if (APawn* OwnerPawn = Cast<APawn>(GetOwner()))
	{
		FVector ViewLocation;
		FRotator ViewRotation;
		OwnerPawn->GetActorEyesViewPoint(ViewLocation, ViewRotation);

		const FVector TraceEnd = ViewLocation + (ViewRotation.Vector() * FireTraceDistance);
		FHitResult HitResult;
		FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(WeaponFireTrace), false, this);
		QueryParams.AddIgnoredActor(OwnerPawn);

		if (GetWorld()->LineTraceSingleByChannel(HitResult, ViewLocation, TraceEnd, ECC_Visibility, QueryParams))
		{
			UE_LOG(LogHuntOrDie, Verbose, TEXT("Weapon '%s' hit '%s'"), *GetName(), *GetNameSafe(HitResult.GetActor()));
		}
	}

	ApplyRecoil();
	OnWeaponFired.Broadcast();

	if (CurrentMagAmmo <= 0)
	{
		StopFire();
	}
}

void AWeapon::ApplyRecoil()
{
	// Placeholder hook for future recoil implementation.
}

void AWeapon::OnRep_AmmoState()
{
	BroadcastAmmoChanged();
}

void AWeapon::OnRep_FireMode()
{
	OnFireModeChanged.Broadcast(CurrentFireMode);
}

void AWeapon::OnRep_IsReloading()
{
	OnReloadStateChanged.Broadcast(bIsReloading);
}

void AWeapon::BroadcastAmmoChanged()
{
	OnAmmoChanged.Broadcast(CurrentMagAmmo, MaxMagAmmo, CurrentReserveAmmo, MaxReserveAmmo);
}
