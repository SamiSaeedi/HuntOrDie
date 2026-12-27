#include "PlayerAttribute.h"
#include "GameFramework/Actor.h"
#include "Net/UnrealNetwork.h"

UPlayerAttribute::UPlayerAttribute()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);

	Health = 100.f;
	MaxHealth = 100.f;
	Stamina = 100.f;
	MaxStamina = 100.f;
	StaminaDrainRate = 10.f;
	StaminaRegenRate = 15.f;
	bIsSprinting = false;
}

void UPlayerAttribute::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UPlayerAttribute, Health);
	DOREPLIFETIME(UPlayerAttribute, MaxHealth);
	DOREPLIFETIME(UPlayerAttribute, Stamina);
	DOREPLIFETIME(UPlayerAttribute, MaxStamina);
	DOREPLIFETIME(UPlayerAttribute, StaminaDrainRate);
	DOREPLIFETIME(UPlayerAttribute, StaminaRegenRate);
}

void UPlayerAttribute::TakeDamage(float Amount)
{
	if (!HasServerAuthority() || Amount <= 0.f)
	{
		return;
	}

	Health = FMath::Clamp(Health - Amount, 0.f, MaxHealth);
}

void UPlayerAttribute::Heal(float Amount)
{
	if (!HasServerAuthority() || Amount <= 0.f)
	{
		return;
	}

	Health = FMath::Clamp(Health + Amount, 0.f, MaxHealth);
}

void UPlayerAttribute::UpdateStamina(float DeltaTime)
{
	if (!HasServerAuthority() || DeltaTime <= 0.f)
	{
		return;
	}

	if (bIsSprinting)
	{
		ConsumeStamina(DeltaTime);
	}
	else
	{
		RegenerateStamina(DeltaTime);
	}
}

void UPlayerAttribute::SetSprinting(bool bNewSprinting)
{
	if (!HasServerAuthority())
	{
		return;
	}

	bIsSprinting = bNewSprinting;
}

void UPlayerAttribute::RestoreStamina(float Amount)
{
	if (!HasServerAuthority() || Amount <= 0.f)
	{
		return;
	}

	Stamina = FMath::Clamp(Stamina + Amount, 0.f, MaxStamina);
}

void UPlayerAttribute::OnRep_Health(float OldHealth)
{
	UE_LOG(LogTemp, Verbose, TEXT("PlayerAttribute health replicated: %f -> %f"), OldHealth, Health);
}

void UPlayerAttribute::OnRep_Stamina(float OldStamina)
{
	UE_LOG(LogTemp, Verbose, TEXT("PlayerAttribute stamina replicated: %f -> %f"), OldStamina, Stamina);
}

bool UPlayerAttribute::HasServerAuthority() const
{
	const AActor* Owner = GetOwner();
	return Owner != nullptr && Owner->HasAuthority();
}

void UPlayerAttribute::ConsumeStamina(float DeltaTime)
{
	Stamina = FMath::Max(0.f, Stamina - StaminaDrainRate * DeltaTime);
}

void UPlayerAttribute::RegenerateStamina(float DeltaTime)
{
	Stamina = FMath::Min(MaxStamina, Stamina + StaminaRegenRate * DeltaTime);
}
