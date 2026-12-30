#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "PlayerAttribute.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnHealthChanged, float, CurrentHealth, float, MaxHealth);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnStaminaChanged, float, CurrentStamina, float, MaxStamina);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnDamageTaken, float, DamageAmount);

/**
 * Server-authoritative component that manages the player's health and stamina attributes.
 */
UCLASS(ClassGroup = (Player), meta = (BlueprintSpawnableComponent))
class HUNTORDIE_API UPlayerAttribute : public UActorComponent
{
	GENERATED_BODY()

public:
	UPlayerAttribute();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Applies damage to the player. Only effective on the server. */
	UFUNCTION(BlueprintCallable, Category = "Attributes|Health")
	void TakeDamage(float Amount);

	/** Restores health to the player. Only effective on the server. */
	UFUNCTION(BlueprintCallable, Category = "Attributes|Health")
	void Heal(float Amount);

	/** Updates stamina based on the current sprint state and DeltaTime. Only effective on the server. */
	UFUNCTION(BlueprintCallable, Category = "Attributes|Stamina")
	void UpdateStamina(float DeltaTime);

	/** Sets the internal sprinting state used by UpdateStamina. Only effective on the server. */
	UFUNCTION(BlueprintCallable, Category = "Attributes|Stamina")
	void SetSprinting(bool bNewSprinting);

	/** Restores stamina to the player. Only effective on the server. */
	UFUNCTION(BlueprintCallable, Category = "Attributes|Stamina")
	void RestoreStamina(float Amount);

	/** Grants temporary invulnerability (zero incoming damage) for DurationSeconds. Server-authoritative. */
	UFUNCTION(BlueprintCallable, Category = "Attributes|Health")
	void GrantInvulnerability(float DurationSeconds = 10.0f);

	UFUNCTION(BlueprintPure, Category = "Attributes|Health")
	bool IsInvulnerable() const { return bIsInvulnerable; }

	UFUNCTION(BlueprintPure, Category = "Attributes|Health")
	float GetHealth() const { return Health; }

	UFUNCTION(BlueprintPure, Category = "Attributes|Health")
	float GetMaxHealth() const { return MaxHealth; }

	UFUNCTION(BlueprintPure, Category = "Attributes|Stamina")
	float GetStamina() const { return Stamina; }

	UFUNCTION(BlueprintPure, Category = "Attributes|Stamina")
	float GetMaxStamina() const { return MaxStamina; }

	UFUNCTION(BlueprintPure, Category = "Attributes|Stamina")
	bool IsSprinting() const { return bIsSprinting; }

	/** Broadcast on server and clients whenever Health changes. */
	UPROPERTY(BlueprintAssignable, Category = "Attributes|Events")
	FOnHealthChanged OnHealthChanged;

	/** Broadcast on server and clients whenever Stamina changes. */
	UPROPERTY(BlueprintAssignable, Category = "Attributes|Events")
	FOnStaminaChanged OnStaminaChanged;

	/** Broadcast on server and owning/replicated clients when Health decreases from damage. */
	UPROPERTY(BlueprintAssignable, Category = "Attributes|Events")
	FOnDamageTaken OnDamageTaken;

protected:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_Health, Category = "Attributes|Health")
	float Health;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category = "Attributes|Health")
	float MaxHealth;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_Stamina, Category = "Attributes|Stamina")
	float Stamina;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category = "Attributes|Stamina")
	float MaxStamina;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category = "Attributes|Stamina")
	float StaminaDrainRate;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category = "Attributes|Stamina")
	float StaminaRegenRate;

	/** Internal sprint state; will be driven by the PlayerCharacter in a later phase. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Attributes|Stamina")
	bool bIsSprinting;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_IsInvulnerable, Category = "Attributes|Health")
	bool bIsInvulnerable = false;

	FTimerHandle InvulnerabilityTimerHandle;

	UFUNCTION()
	void OnRep_Health(float OldHealth);

	UFUNCTION()
	void OnRep_Stamina(float OldStamina);

	UFUNCTION()
	void OnRep_IsInvulnerable();

private:
	bool HasServerAuthority() const;
	void ConsumeStamina(float DeltaTime);
	void RegenerateStamina(float DeltaTime);
	void ClearInvulnerabilityServer();
};
