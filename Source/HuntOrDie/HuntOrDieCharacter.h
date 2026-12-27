// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"
#include "HuntOrDieCharacter.generated.h"

class UInputComponent;
class USkeletalMeshComponent;
class UCameraComponent;
class UInputAction;
class UInventoryComponent;
class UItemDataAsset;
class APickupable;
struct FInputActionValue;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnHotbarSlotSelected, int32, SlotIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnUseItemTriggered, int32, ActiveSlotIndex);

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
	UPROPERTY(VisibleInstanceOnly, Replicated, BlueprintReadOnly, Category ="Inventory|Held")
	TObjectPtr<AActor> CurrentHeldActor = nullptr;
	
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

	/**
	 * Selects one of the 5 hotbar slots (0-based index 0..4):
	 * 0: Weapon 1 | 1: Weapon 2 | 2: Delester | 3: Meat | 4: Sausage
	 */
	UFUNCTION(BlueprintCallable, Category="Inventory")
	void SelectHotbarSlot(int32 SlotIndex);

	UFUNCTION(Server, Reliable)
	void ServerSelectHotbarSlot(int32 SlotIndex);

	UFUNCTION(Server, Reliable)
	void ServerTryPickup(APickupable* TargetPickup);

private:
	void HandleSelectHotbarSlotServer(int32 ClampedIndex);
	void UnequipCurrentHeldItemServer();
	void SpawnAndAttachHeldItem(UItemDataAsset* ItemData);

protected:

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

	/** Returns currently selected hotbar slot index (0..4) **/
	UFUNCTION(BlueprintPure, Category="Inventory")
	int32 GetActiveHotbarSlotIndex() const { return ActiveHotbarSlotIndex; }

	UPROPERTY(BlueprintAssignable, Category="Inventory|Events")
	FOnHotbarSlotSelected OnHotbarSlotSelected;

	UPROPERTY(BlueprintAssignable, Category="Inventory|Events")
	FOnUseItemTriggered OnUseItemTriggered;

};

