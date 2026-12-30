#pragma once

#include "CoreMinimal.h"
#include "../../EquipItem/EquipItem.h"
#include "EnergyDrink.generated.h"

class UAnimMontage;
class UStaticMesh;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnEnergyDrinkConsumed, AActor*, Consumer);

/**
 * Replicated consumable item that restores stamina and health when consumed on the server.
 */
UCLASS()
class HUNTORDIE_API AEnergyDrink : public AEquipItem
{
	GENERATED_BODY()

public:
	AEnergyDrink();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual bool Equip(AActor* NewEquippingActor, USceneComponent* AttachTarget, FName SocketName = NAME_None) override;

	/**
	 * Consumes this energy drink on behalf of Consumer (or the current equipping actor if null),
	 * restoring stamina/health on their UPlayerAttribute component and removing the item.
	 * Only effective on the server.
	 */
	UFUNCTION(BlueprintCallable, Category = "Consumable")
	virtual bool Consume(AActor* Consumer = nullptr);

	UFUNCTION(BlueprintPure, Category = "Consumable")
	float GetStaminaRestoreAmount() const { return StaminaRestoreAmount; }

	UFUNCTION(BlueprintPure, Category = "Consumable")
	float GetHealthRestoreAmount() const { return HealthRestoreAmount; }

	UFUNCTION(BlueprintPure, Category = "Consumable")
	UAnimMontage* GetUseMontage() const { return UseMontage; }

	UFUNCTION(BlueprintPure, Category = "Attachment")
	FName GetAttachSocketName() const { return AttachSocketName; }

	/** Broadcast on the server when the energy drink is consumed. */
	UPROPERTY(BlueprintAssignable, Category = "Consumable|Events")
	FOnEnergyDrinkConsumed OnConsumed;

protected:
	/** Optional default static mesh used when ItemData does not provide a WorldMesh. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Visual")
	TObjectPtr<UStaticMesh> DefaultMesh = nullptr;

	/** Socket name used when attaching this item to a character mesh. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attachment")
	FName AttachSocketName = FName(TEXT("HandGrip_R"));

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Replicated, Category = "Consumable", meta = (ClampMin = "0.0"))
	float StaminaRestoreAmount = 35.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Replicated, Category = "Consumable", meta = (ClampMin = "0.0"))
	float HealthRestoreAmount = 10.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Consumable")
	bool bRestoreFullHealth = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Consumable")
	bool bRestoreFullStamina = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Consumable", meta = (ClampMin = "0.0"))
	float InvulnerabilityDuration = 0.0f;

	/** Optional upper-body montage played when consuming this drink. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Consumable|Animation")
	TObjectPtr<UAnimMontage> UseMontage = nullptr;

private:
	void RemoveFromConsumerInventory(AActor* Consumer) const;
};
