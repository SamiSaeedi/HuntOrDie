#include "PlayerCombatComponent.h"
#include "GameFramework/Actor.h"
#include "Net/UnrealNetwork.h"
#include "../PlayerAttributeComponent/PlayerAttribute.h"

UPlayerCombatComponent::UPlayerCombatComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);

	bIsDead = false;
	CombatState = EPlayerCombatState::Idle;
}

void UPlayerCombatComponent::BeginPlay()
{
	Super::BeginPlay();

	PlayerAttribute = GetPlayerAttribute();
}

void UPlayerCombatComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UPlayerCombatComponent, bIsDead);
}

void UPlayerCombatComponent::Attack()
{
	if (!HasServerAuthority() || !CanAttack())
	{
		return;
	}

	CombatState = EPlayerCombatState::Attacking;
	OnAttackExecuted();
	CombatState = EPlayerCombatState::Idle;
}

bool UPlayerCombatComponent::CanAttack() const
{
	return IsAlive() && CombatState == EPlayerCombatState::Idle;
}

void UPlayerCombatComponent::ReceiveDamage(float Damage)
{
	if (!HasServerAuthority() || Damage <= 0.f || !IsAlive())
	{
		return;
	}

	UPlayerAttribute* Attribute = GetPlayerAttribute();
	if (!Attribute)
	{
		UE_LOG(LogTemp, Warning, TEXT("PlayerCombatComponent: PlayerAttribute component not found on %s"), *GetNameSafe(GetOwner()));
		return;
	}

	if (Attribute->IsInvulnerable())
	{
		return;
	}

	Attribute->TakeDamage(Damage);

	if (Attribute->GetHealth() <= 0.f)
	{
		Die();
	}
}

bool UPlayerCombatComponent::IsAlive() const
{
	if (bIsDead)
	{
		return false;
	}

	const UPlayerAttribute* Attribute = GetPlayerAttribute();
	return Attribute != nullptr && Attribute->GetHealth() > 0.f;
}

void UPlayerCombatComponent::Die()
{
	if (!HasServerAuthority() || bIsDead)
	{
		return;
	}

	bIsDead = true;
	OnPlayerDeath.Broadcast();
}

void UPlayerCombatComponent::OnRep_IsDead()
{
	if (bIsDead)
	{
		OnPlayerDeath.Broadcast();
	}
}

bool UPlayerCombatComponent::HasServerAuthority() const
{
	const AActor* Owner = GetOwner();
	return Owner != nullptr && Owner->HasAuthority();
}

UPlayerAttribute* UPlayerCombatComponent::GetPlayerAttribute() const
{
	if (PlayerAttribute)
	{
		return PlayerAttribute;
	}

	if (AActor* Owner = GetOwner())
	{
		return Owner->FindComponentByClass<UPlayerAttribute>();
	}

	return nullptr;
}
