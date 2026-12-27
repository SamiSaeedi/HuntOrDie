// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Domain/ItemManage/Weapons/Weapon.h"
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
class UAnimMontage;
struct FInputActionValue;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnHotbarSlotSelected, int32, SlotIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnUseItemTriggered, int32, ActiveSlotIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnDeliveryBasketOverlapChanged, ASausageDeliveryBasket*, Basket);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnEquippedWeaponChanged, bool, bHasWeaponEquipped);

/**
 *  A basic first person character
 */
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

	/** Fire Weapon Input Action (Left Mouse Button) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category ="Input")
	TObjectPtr<UInputAction> WeaponFireAction;

	/** Reload Weapon Input Action (R) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category ="Input")
	TObjectPtr<UInputAction> ReloadAction;

	/** Toggle Weapon Fire Mode Input Action (G) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category ="Input")
	TObjectPtr<UInputAction> ToggleFireModeAction;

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
	float SprintSpeedBoost = 300.f;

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

	/** Persisted weapon magazine ammo (replicated for HUD and equip sync). */
	UPROPERTY(VisibleInstanceOnly, ReplicatedUsing = OnRep_WeaponHUDState, BlueprintReadOnly, Category ="Weapon|Ammo")
	int32 WeaponMagAmmo = 30;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category ="Weapon|Ammo")
	int32 WeaponMaxMagAmmo = 30;

	/** Persisted weapon reserve ammo (replicated for HUD and equip sync). */
	UPROPERTY(VisibleInstanceOnly, ReplicatedUsing = OnRep_WeaponHUDState, BlueprintReadOnly, Category ="Weapon|Ammo")
	int32 WeaponReserveAmmo = 60;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category ="Weapon|Ammo")
	int32 WeaponMaxReserveAmmo = 60;

	UPROPERTY(VisibleInstanceOnly, ReplicatedUsing = OnRep_WeaponFireMode, BlueprintReadOnly, Category ="Weapon|Combat")
	EFireMode WeaponFireMode = EFireMode::FullAuto;

	UPROPERTY(VisibleInstanceOnly, ReplicatedUsing = OnRep_WeaponReloading, BlueprintReadOnly, Category ="Weapon|Combat")
	bool bWeaponReloading = false;

	/** Replicated weapon-equipped flag for AnimBP on both Owner and Simulated Proxies. */
	UPROPERTY(VisibleInstanceOnly, ReplicatedUsing = OnRep_IsWeaponEquipped, BlueprintReadOnly, Category ="Weapon")
	bool bIsWeaponEquipped = false;

	/** Replicated upper-body rifle fire montage played on GetMesh(). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category ="Weapon|Animation")
	TObjectPtr<UAnimMontage> RifleFireMontage = nullptr;

	/** Replicated upper-body rifle reload montage played on GetMesh(). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category ="Weapon|Animation")
	TObjectPtr<UAnimMontage> RifleReloadMontage = nullptr;
	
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

	UFUNCTION(Server, Reliable)
	void ServerSetSprinting(bool bNewSprinting);

	UFUNCTION()
	void OnRep_IsSprinting();

	UFUNCTION()
	void OnRep_CurrentHeldActor();

	/**
	 * Selects one of the 5 hotbar slots (0-based index 0..4):
	 * 0: Weapon 1 | 1: Weapon 2 | 2: Delester | 3: Meat | 4: Sausage
	 */
	UFUNCTION(BlueprintCallable, Category="Inventory")
	void SelectHotbarSlot(int32 SlotIndex);

	UFUNCTION(Server, Reliable)
	void ServerSelectHotbarSlot(int32 SlotIndex);

	UFUNCTION(Server, Reliable)
	void ServerUseItem(int32 SlotIndex);

	UFUNCTION(Server, Reliable)
	void ServerTryPickup(APickupable* TargetPickup);

	UFUNCTION(Server, Reliable)
	void ServerDeliverSausage(ASausageDeliveryBasket* Basket);

	UFUNCTION(BlueprintCallable, Category="Weapon|Combat")
	void StartFire();

	UFUNCTION(BlueprintCallable, Category="Weapon|Combat")
	void StopFire();

	UFUNCTION(BlueprintCallable, Category="Weapon|Combat")
	void ReloadWeapon();

	UFUNCTION(BlueprintCallable, Category="Weapon|Combat")
	void ToggleFireMode();

	UFUNCTION(Server, Reliable)
	void ServerStartFire();

	UFUNCTION(Server, Reliable)
	void ServerStopFire();

	UFUNCTION(Server, Reliable)
	void ServerReloadWeapon();

	UFUNCTION(Server, Reliable)
	void ServerToggleFireMode();

	UFUNCTION()
	void OnRep_WeaponHUDState();

	UFUNCTION()
	void OnRep_WeaponFireMode();

	UFUNCTION()
	void OnRep_WeaponReloading();

	UFUNCTION()
	void OnRep_IsWeaponEquipped();

	UFUNCTION()
	void HandleEquippedWeaponAmmoChanged(int32 MagAmmo, int32 MaxMag, int32 ReserveAmmo, int32 MaxReserve);

	UFUNCTION()
	void HandleEquippedWeaponFireModeChanged(EFireMode NewFireMode);

	UFUNCTION()
	void HandleEquippedWeaponReloadStateChanged(bool bReloading);

	UFUNCTION()
	void HandleEquippedWeaponFired();

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastPlayWeaponFireMontage();

	UFUNCTION()
	void HandlePlayerDeath();

private:
	void HandleSelectHotbarSlotServer(int32 ClampedIndex);
	void HandleUseItemServer(int32 ClampedIndex);
	void HandleSetSprintingServer(bool bNewSprinting);
	void ApplySprintSpeed(bool bShouldSprint);
	void AttachHeldActorForPerspective(AActor* ActorToAttach);
	void UnequipCurrentHeldItemServer();
	void SpawnAndAttachHeldItem(UItemDataAsset* ItemData);
	void PlayWeaponMontageOnMeshes(UAnimMontage* Montage) const;
	void StopWeaponMontageOnMeshes(UAnimMontage* Montage, float BlendOutTime = 0.2f) const;

	UPROPERTY(Transient)
	TObjectPtr<ASausageDeliveryBasket> OverlappingDeliveryBasket = nullptr;

protected:

	virtual void BeginPlay() override;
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

	/** Adds rounds to persisted weapon reserve ammo (clamped to WeaponMaxReserveAmmo). Server only. */
	UFUNCTION(BlueprintCallable, Category="Weapon|Ammo")
	int32 AddWeaponReserveAmmo(int32 Amount);

	UFUNCTION(BlueprintPure, Category="Weapon|Ammo")
	int32 GetWeaponMagAmmo() const { return WeaponMagAmmo; }

	UFUNCTION(BlueprintPure, Category="Weapon|Ammo")
	int32 GetWeaponMaxMagAmmo() const { return WeaponMaxMagAmmo; }

	UFUNCTION(BlueprintPure, Category="Weapon|Ammo")
	int32 GetWeaponReserveAmmo() const { return WeaponReserveAmmo; }

	UFUNCTION(BlueprintPure, Category="Weapon|Ammo")
	int32 GetWeaponMaxReserveAmmo() const { return WeaponMaxReserveAmmo; }

	UFUNCTION(BlueprintPure, Category="Weapon|Combat")
	EFireMode GetWeaponFireMode() const { return WeaponFireMode; }

	UFUNCTION(BlueprintPure, Category="Weapon|Combat")
	bool IsWeaponReloading() const { return bWeaponReloading; }

	UFUNCTION(BlueprintPure, Category="Weapon")
	AWeapon* GetEquippedWeapon() const;

	UFUNCTION(BlueprintPure, Category="Weapon")
	bool IsWeaponEquipped() const { return bIsWeaponEquipped || GetEquippedWeapon() != nullptr; }

	void SetOverlappingDeliveryBasket(ASausageDeliveryBasket* NewBasket);

	UFUNCTION(BlueprintPure, Category="Delivery")
	ASausageDeliveryBasket* GetOverlappingDeliveryBasket() const { return OverlappingDeliveryBasket; }

	UFUNCTION(BlueprintPure, Category="Delivery")
	bool HasSausageSelected() const;

	/** Consumes 1 selected sausage from the held item or active hotbar slot on the server. */
	int32 ConsumeSelectedSausageForDelivery(const ASausageDeliveryBasket* Basket);

	UPROPERTY(BlueprintAssignable, Category="Inventory|Events")
	FOnHotbarSlotSelected OnHotbarSlotSelected;

	UPROPERTY(BlueprintAssignable, Category="Inventory|Events")
	FOnUseItemTriggered OnUseItemTriggered;

	UPROPERTY(BlueprintAssignable, Category="Delivery|Events")
	FOnDeliveryBasketOverlapChanged OnDeliveryBasketOverlapChanged;

	UPROPERTY(BlueprintAssignable, Category="Weapon|Events")
	FOnWeaponAmmoChanged OnWeaponAmmoChanged;

	UPROPERTY(BlueprintAssignable, Category="Weapon|Events")
	FOnWeaponFireModeChanged OnWeaponFireModeChanged;

	UPROPERTY(BlueprintAssignable, Category="Weapon|Events")
	FOnWeaponReloadStateChanged OnWeaponReloadStateChanged;

	UPROPERTY(BlueprintAssignable, Category="Weapon|Events")
	FOnEquippedWeaponChanged OnEquippedWeaponChanged;

};

