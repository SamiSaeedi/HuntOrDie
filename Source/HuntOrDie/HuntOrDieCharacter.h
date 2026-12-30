// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraShakeBase.h"
#include "Domain/Team/TeamTypes.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"
#include "HuntOrDieCharacter.generated.h"

class UInputComponent;
class USkeletalMeshComponent;
class UCameraComponent;
class UInputAction;
class UInventoryComponent;
class UPlayerAttribute;
class UPlayerCombatComponent;
class UItemDataAsset;
class APickupable;
class ASausageDeliveryBasket;
class ASpear;
class ASword;
class UAnimMontage;
struct FInputActionValue;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnHotbarSlotSelected, int32, SlotIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnUseItemTriggered, int32, ActiveSlotIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnDeliveryBasketOverlapChanged, ASausageDeliveryBasket*, Basket);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnWrongTeamBasketFeedback, const FText&, FeedbackMessage);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnSpearAimStateChanged, bool, bIsAiming);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnSpearThrowTriggered);

/**
 *  A basic first person character
 */
UENUM(BlueprintType)
enum class EDrinkFeedbackType : uint8
{
	None,
	Bluecow,
	Slime,
	Wodja
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnLocalDrinkFeedback, EDrinkFeedbackType, DrinkType, float, Amount);

UCLASS()
class HUNTORDIE_API UBluecowCameraShakePattern : public UCameraShakePattern
{
	GENERATED_BODY()

protected:
	float Elapsed = 0.f;
	static constexpr float ShakeDuration = 0.25f;

	virtual void GetShakePatternInfoImpl(FCameraShakeInfo& OutInfo) const override { OutInfo.Duration = ShakeDuration; }
	virtual void StartShakePatternImpl(const FCameraShakePatternStartParams& Params) override { Elapsed = 0.f; }
	virtual void UpdateShakePatternImpl(const FCameraShakePatternUpdateParams& Params, FCameraShakePatternUpdateResult& OutResult) override;
	virtual bool IsFinishedImpl() const override { return Elapsed >= ShakeDuration; }
};

UCLASS()
class HUNTORDIE_API UBluecowDrinkCameraShake : public UCameraShakeBase
{
	GENERATED_BODY()

public:
	UBluecowDrinkCameraShake(const FObjectInitializer& ObjectInitializer);
};

UCLASS(abstract)
class AHuntOrDieCharacter : public ACharacter
{
	GENERATED_BODY()

	/** Pawn mesh: first person view (arms; seen only by self) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USkeletalMeshComponent* FirstPersonMesh;

	/** First person camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* FirstPersonCameraComponent;

	/** Replicated player inventory */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInventoryComponent> InventoryComponent;

	/** Replicated player attributes (health & stamina) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UPlayerAttribute> PlayerAttribute;

	/** Replicated player combat & death component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UPlayerCombatComponent> PlayerCombatComponent;

protected:

	/** Jump Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* JumpAction;

	/** Move Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* MoveAction;

	/** Look Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	class UInputAction* LookAction;

	/** Mouse Look Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	class UInputAction* MouseLookAction;

	/** Interact / Pickup Input Action (E) */
	UPROPERTY(EditAnywhere, Category ="Input")
	TObjectPtr<UInputAction> InteractAction;

	/** Use Equipped Item Input Action (Q) */
	UPROPERTY(EditAnywhere, Category ="Input")
	TObjectPtr<UInputAction> UseItemAction;

	/** Sprint Input Action (LeftShift) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category ="Input")
	TObjectPtr<UInputAction> SprintAction;

	/** Aim Spear Input Action (Right Mouse Button - Hold) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category ="Input")
	TObjectPtr<UInputAction> AimAction;

	/** Attack / Throw Spear Input Action (Left Mouse Button) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category ="Input")
	TObjectPtr<UInputAction> AttackAction;

	/** Hotbar Slot 1-5 Input Actions */
	UPROPERTY(EditAnywhere, Category ="Input")
	TObjectPtr<UInputAction> SelectSlot1Action;

	UPROPERTY(EditAnywhere, Category ="Input")
	TObjectPtr<UInputAction> SelectSlot2Action;

	UPROPERTY(EditAnywhere, Category ="Input")
	TObjectPtr<UInputAction> SelectSlot3Action;

	UPROPERTY(EditAnywhere, Category ="Input")
	TObjectPtr<UInputAction> SelectSlot4Action;

	UPROPERTY(EditAnywhere, Category ="Input")
	TObjectPtr<UInputAction> SelectSlot5Action;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category ="Interaction", meta = (ClampMin = "50.0"))
	float InteractTraceDistance = 300.f;

	/** Speed added to MaxWalkSpeed while sprinting */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category ="Movement", meta = (ClampMin = "0.0"))
	float SprintSpeedBoost = 250.f;

	/** Cached base MaxWalkSpeed from BeginPlay */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category ="Movement")
	float DefaultWalkSpeed = 500.f;

	/** Replicated sprint state */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_IsSprinting, Category ="Movement")
	bool bIsSprinting = false;

	/**
	 * Fixed Hotbar Slot Layout (0-based indices 0..4):
	 * - Slot 1 (Index 0): Weapon 1 (permanent - do NOT deduct quantity)
	 * - Slot 2 (Index 1): Weapon 2 (permanent - do NOT deduct quantity)
	 * - Slot 3 (Index 2): Delester / Energy Drink (consumable - deduct 1 on equip, return if unused)
	 * - Slot 4 (Index 3): Meat (deduct 1 on equip, return if unused)
	 * - Slot 5 (Index 4): Sausage (deduct 1 on equip, return if unused)
	 */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category ="Inventory")
	int32 ActiveHotbarSlotIndex = 0;

	/** ItemData of the item currently held in hand. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category ="Inventory|Held")
	TObjectPtr<UItemDataAsset> CurrentHeldItemData = nullptr;

	/** Original hotbar slot index from which the currently held item was equipped. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category ="Inventory|Held")
	int32 CurrentHeldSlotIndex = INDEX_NONE;

	/** True if the currently held item has already been consumed and should not be returned on unequip. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category ="Inventory|Held")
	bool bCurrentHeldConsumed = false;

	/** Spawned actor currently attached to the character's hand. */
	UPROPERTY(VisibleInstanceOnly, ReplicatedUsing = OnRep_CurrentHeldActor, BlueprintReadOnly, Category ="Inventory|Held")
	TObjectPtr<AActor> CurrentHeldActor = nullptr;

	/** True when the player is currently holding an ASpear in hand. */
	UPROPERTY(VisibleInstanceOnly, Replicated, BlueprintReadOnly, Category ="Combat|Spear")
	bool bHasSpearEquipped = false;

	/** True while holding Aim (RMB) with a spear equipped. */
	UPROPERTY(VisibleInstanceOnly, ReplicatedUsing = OnRep_IsAimingSpear, BlueprintReadOnly, Category ="Combat|Spear")
	bool bIsAimingSpear = false;

	/** True while the spear throw montage is playing. */
	UPROPERTY(VisibleInstanceOnly, Replicated, BlueprintReadOnly, Category ="Combat|Spear")
	bool bIsThrowingSpear = false;

	/** Montage played while holding Aim (RMB) with a spear equipped (Arms slot). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category ="Combat|Spear")
	TObjectPtr<UAnimMontage> SpearAimMontage = nullptr;

	/** Montage played when throwing the spear (contains UAnimNotify_ThrowSpear). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category ="Combat|Spear")
	TObjectPtr<UAnimMontage> SpearThrowMontage = nullptr;

	/** Launch speed of the thrown spear projectile (cm/s). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category ="Combat|Spear", meta = (ClampMin = "100.0"))
	float SpearThrowSpeed = 2400.f;

	/** Line-trace distance used to aim the thrown spear toward the center of the screen. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category ="Combat|Spear", meta = (ClampMin = "100.0"))
	float SpearThrowTraceDistance = 5000.f;

	/** True when the player is currently holding an ASword in hand. */
	UPROPERTY(VisibleInstanceOnly, Replicated, BlueprintReadOnly, Category ="Combat|Sword")
	bool bHasSwordEquipped = false;

	/** True while holding Block (RMB) with a sword equipped. */
	UPROPERTY(VisibleInstanceOnly, ReplicatedUsing = OnRep_IsBlockingSword, BlueprintReadOnly, Category ="Combat|Sword")
	bool bIsBlockingSword = false;

	/** True while a sword attack montage is active. */
	UPROPERTY(VisibleInstanceOnly, Replicated, BlueprintReadOnly, Category ="Combat|Sword")
	bool bIsAttackingSword = false;

	/** True while staggered after a sword strike is blocked. */
	UPROPERTY(VisibleInstanceOnly, Replicated, BlueprintReadOnly, Category ="Combat|Sword")
	bool bIsStunned = false;

	/** Sword Combo Attack 1 montage (Arms slot). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category ="Combat|Sword")
	TObjectPtr<UAnimMontage> SwordAttack1Montage = nullptr;

	/** Sword Combo Attack 2 montage (Arms slot). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category ="Combat|Sword")
	TObjectPtr<UAnimMontage> SwordAttack2Montage = nullptr;

	/** Sword Guard/Block loop montage (Arms slot). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category ="Combat|Sword")
	TObjectPtr<UAnimMontage> SwordBlockMontage = nullptr;

	/** Stun/recoil montage played on the attacker when their hit is blocked (Arms slot). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category ="Combat|Sword")
	TObjectPtr<UAnimMontage> SwordStunMontage = nullptr;

	/** Seconds into a sword swing when the hit sweep executes. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category ="Combat|Sword", meta = (ClampMin = "0.05"))
	float SwordHitDelay = 0.35f;

	/** Seconds into Attack 1 when the combo window opens / chains into Attack 2. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category ="Combat|Sword", meta = (ClampMin = "0.1"))
	float SwordComboChainTime = 0.85f;

	/** Upper-body montage played when consuming a Health or Stamina Energy Drink. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category ="Combat|Consumable")
	TObjectPtr<UAnimMontage> ConsumeEnergyDrinkMontage = nullptr;

	/** Seconds after Attack 1 finishes before the combo resets back to Attack 1. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category ="Combat|Sword", meta = (ClampMin = "0.1"))
	float SwordComboResetDelay = 0.65f;
	
public:
	AHuntOrDieCharacter();

protected:

	/** Called from Input Actions for movement input */
	void MoveInput(const FInputActionValue& Value);

	/** Called from Input Actions for looking input */
	void LookInput(const FInputActionValue& Value);

	/** Handles aim inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoAim(float Yaw, float Pitch);

	/** Handles move inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoMove(float Right, float Forward);

	/** Handles jump start inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpStart();

	/** Handles jump end inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpEnd();

	/** Attempts to pick up a targeted APickupable in front of the camera */
	UFUNCTION(BlueprintCallable, Category="Interaction")
	virtual void DoInteract();

	/** Entry point for using the currently selected/equipped item */
	UFUNCTION(BlueprintCallable, Category="Inventory")
	virtual void DoUseItem();

	/** Starts sprinting when SprintAction begins */
	UFUNCTION(BlueprintCallable, Category="Movement")
	virtual void StartSprint();

	/** Stops sprinting when SprintAction completes or is canceled */
	UFUNCTION(BlueprintCallable, Category="Movement")
	virtual void StopSprint();

	/** Starts aiming the equipped spear (RMB hold) */
	UFUNCTION(BlueprintCallable, Category="Combat|Spear")
	virtual void StartAim();

	/** Stops aiming the equipped spear (RMB release) */
	UFUNCTION(BlueprintCallable, Category="Combat|Spear")
	virtual void StopAim();

	/** Triggers spear throw when AttackAction (LMB) is pressed */
	UFUNCTION(BlueprintCallable, Category="Combat|Spear")
	virtual void DoAttack();

	UFUNCTION(Server, Reliable)
	void ServerSetAimingSpear(bool bNewAiming);

	UFUNCTION(Server, Reliable)
	void ServerStartSpearThrow(FVector_NetQuantize AimOrigin, FVector_NetQuantizeNormal AimDirection);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastPlaySpearThrowMontage();

	UFUNCTION(Server, Reliable)
	void ServerSetBlockingSword(bool bNewBlocking);

	UFUNCTION(Server, Reliable)
	void ServerStartSwordAttack();

	UFUNCTION(NetMulticast, Reliable)
	void MulticastPlaySwordMontage(UAnimMontage* MontageToPlay, float PlayRate = 1.0f);

	UFUNCTION(Server, Reliable)
	void ServerSetSprinting(bool bNewSprinting);

	UFUNCTION()
	void OnRep_IsSprinting();

	UFUNCTION()
	void OnRep_CurrentHeldActor();

	UFUNCTION()
	void OnRep_IsAimingSpear();

	UFUNCTION()
	void OnRep_IsBlockingSword();

	/**
	 * Selects one of the 5 hotbar slots (0-based index 0..4):
	 * 0: Weapon 1 | 1: Weapon 2 | 2: Delester | 3: Meat | 4: Sausage
	 */
	UFUNCTION(BlueprintCallable, Category="Inventory")
	void SelectHotbarSlot(int32 SlotIndex);

public:
	/** Activates a Radial Wheel wedge (0..5): calls Use() on Energy Drink, or equips Meat/Sausage/Weapon. */
	UFUNCTION(BlueprintCallable, Category="Inventory")
	void ActivateWheelSlot(int32 SlotIndex);

	/** Consumes an Energy Drink on the server and plays ConsumeEnergyDrinkMontage across clients. */
	UFUNCTION(BlueprintCallable, Category="Combat|Consumable")
	void UseEnergyDrink(int32 SlotIndex);

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION(NetMulticast, Reliable)
	void MulticastPlayConsumeEnergyDrinkMontage(UAnimMontage* OverrideMontage = nullptr, UItemDataAsset* ConsumedItemData = nullptr);

protected:

	UFUNCTION(Server, Reliable)
	void ServerSelectHotbarSlot(int32 SlotIndex);

	UFUNCTION(Server, Reliable)
	void ServerActivateWheelSlot(int32 SlotIndex);

	UFUNCTION(Server, Reliable)
	void ServerUseItem(int32 SlotIndex);

	UFUNCTION(Server, Reliable)
	void ServerTryPickup(APickupable* TargetPickup);

	UFUNCTION(Server, Reliable)
	void ServerDeliverSausage(ASausageDeliveryBasket* Basket);

	UFUNCTION()
	void HandlePlayerDeath();

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> ActiveDrinkMeshComponent = nullptr;

	float FallDuration = 0.0f;

	FOnMontageEnded DrinkMontageEndedDelegate;

	void OnDrinkMontageEnded(UAnimMontage* Montage, bool bInterrupted);
	void ClearActiveDrinkMesh();

private:
	void HandleSelectHotbarSlotServer(int32 ClampedIndex);
	void HandleActivateWheelSlotServer(int32 ClampedIndex);
	void HandleUseItemServer(int32 ClampedIndex);
	void HandleSetSprintingServer(bool bNewSprinting);
	void ApplySprintSpeed(bool bShouldSprint);
	void AttachHeldActorForPerspective(AActor* ActorToAttach);
	void UnequipCurrentHeldItemServer();
	void SpawnAndAttachHeldItem(UItemDataAsset* ItemData);

	UPROPERTY(Transient)
	TObjectPtr<ASausageDeliveryBasket> OverlappingDeliveryBasket = nullptr;

	FVector PendingThrowAimOrigin = FVector::ZeroVector;
	FVector PendingThrowAimDir = FVector::ForwardVector;
	bool bThrowReleasedThisSwing = false;
	FTimerHandle SpearThrowFinishTimerHandle;

	void FinishSpearThrowServer();
	void UpdateSpearAimMontagePlayback(bool bShouldPlay);
	bool IsAirborne() const;
	UPlayerAttribute* ResolvePlayerAttribute();

	int32 SwordComboStep = 0;
	bool bQueuedNextSwordCombo = false;
	bool bSwordComboWindowOpen = false;
	FTimerHandle SwordHitTimerHandle;
	FTimerHandle SwordComboChainTimerHandle;
	FTimerHandle SwordComboResetTimerHandle;
	FTimerHandle SwordStunTimerHandle;

	void PlaySwordAttackStepServer(int32 Step);
	void ExecuteSwordHitCheckServer();
	void HandleSwordComboChainPointServer();
	void ResetSwordComboServer();
	void ClearSwordStunServer();
	void ClearSwordTimersServer();
	void UpdateSwordBlockMontagePlayback(bool bShouldPlay);

protected:

	virtual void BeginPlay() override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Set up input action bindings */
	virtual void SetupPlayerInputComponent(UInputComponent* InputComponent) override;
	

public:

	/** Returns the first person mesh **/
	USkeletalMeshComponent* GetFirstPersonMesh() const { return FirstPersonMesh; }

	/** Returns first person camera component **/
	UCameraComponent* GetFirstPersonCameraComponent() const { return FirstPersonCameraComponent; }

	/** Returns player inventory component **/
	UFUNCTION(BlueprintPure, Category="Inventory")
	UInventoryComponent* GetInventoryComponent() const { return InventoryComponent; }

	/** Returns player attribute component **/
	UFUNCTION(BlueprintPure, Category="Attributes")
	UPlayerAttribute* GetPlayerAttribute() const { return PlayerAttribute; }

	/** Returns currently selected hotbar slot index (0..4) **/
	UFUNCTION(BlueprintPure, Category="Inventory")
	int32 GetActiveHotbarSlotIndex() const { return ActiveHotbarSlotIndex; }

	void SetOverlappingDeliveryBasket(ASausageDeliveryBasket* NewBasket);

	UFUNCTION(BlueprintPure, Category="Delivery")
	ASausageDeliveryBasket* GetOverlappingDeliveryBasket() const { return OverlappingDeliveryBasket; }

	UFUNCTION(BlueprintPure, Category="Delivery")
	bool HasSausageSelected() const;

	/** Consumes 1 selected sausage from the held item or active hotbar slot on the server. */
	int32 ConsumeSelectedSausageForDelivery(const ASausageDeliveryBasket* Basket);

	/** Called on the server by UAnimNotify_ThrowSpear (or fallback timer) to spawn & launch the spear. */
	void ExecuteSpearThrowRelease();

	UFUNCTION(BlueprintPure, Category="Combat|Spear")
	bool HasSpearEquipped() const { return bHasSpearEquipped; }

	UFUNCTION(BlueprintPure, Category="Combat|Spear")
	bool IsAimingSpear() const { return bIsAimingSpear; }

	UFUNCTION(BlueprintPure, Category="Combat|Spear")
	bool IsThrowingSpear() const { return bIsThrowingSpear; }

	UFUNCTION(BlueprintPure, Category="Combat|Sword")
	bool HasSwordEquipped() const { return bHasSwordEquipped; }

	UFUNCTION(BlueprintPure, Category="Combat|Sword")
	bool IsBlockingSword() const { return bIsBlockingSword; }

	UFUNCTION(BlueprintPure, Category="Combat|Sword")
	bool IsAttackingSword() const { return bIsAttackingSword; }

	UFUNCTION(BlueprintPure, Category="Combat|Sword")
	bool IsStunned() const { return bIsStunned; }

	UFUNCTION(BlueprintPure, Category="Team")
	EHuntOrDieTeam GetTeam() const;

	UFUNCTION(BlueprintPure, Category="Team")
	bool IsFriendlyTo(const AHuntOrDieCharacter* OtherCharacter) const;

	UFUNCTION(BlueprintPure, Category="Delivery|Team")
	bool IsOverlappingWrongTeamBasket() const;

	UFUNCTION(Client, Reliable)
	void ClientNotifyWrongBasket(const FText& FeedbackMessage);

	void NotifyWrongBasketLocal(const FText& FeedbackMessage);

	UPROPERTY(BlueprintAssignable, Category="Delivery|Events")
	FOnWrongTeamBasketFeedback OnWrongTeamBasketFeedback;

	UPROPERTY(BlueprintAssignable, Category="Inventory|Events")
	FOnHotbarSlotSelected OnHotbarSlotSelected;

	UPROPERTY(BlueprintAssignable, Category="Inventory|Events")
	FOnUseItemTriggered OnUseItemTriggered;

	UPROPERTY(BlueprintAssignable, Category="Delivery|Events")
	FOnDeliveryBasketOverlapChanged OnDeliveryBasketOverlapChanged;

	UPROPERTY(BlueprintAssignable, Category="Combat|Spear")
	FOnSpearAimStateChanged OnSpearAimStateChanged;

	UPROPERTY(BlueprintAssignable, Category="Combat|Spear")
	FOnSpearThrowTriggered OnSpearThrowTriggered;

	UPROPERTY(BlueprintAssignable, Category="Combat|Consumable")
	FOnLocalDrinkFeedback OnLocalDrinkFeedback;

	/** Blueprint hook fired on server and all clients when spear aim state changes. */
	UFUNCTION(BlueprintImplementableEvent, Category="Combat|Spear")
	void OnBP_SpearAimChanged(bool bIsAiming);

	/** Blueprint hook fired on server and all clients when spear throw montage should play. */
	UFUNCTION(BlueprintImplementableEvent, Category="Combat|Spear")
	void OnBP_SpearThrow();

};

