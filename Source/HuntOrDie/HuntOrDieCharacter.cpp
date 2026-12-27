// Copyright Epic Games, Inc. All Rights Reserved.

#include "HuntOrDieCharacter.h"
#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Domain/Character/PlayerComponent/InventoryComponent/InventoryComponent.h"
#include "Domain/Character/PlayerComponent/PlayerAttributeComponent/PlayerAttribute.h"
#include "Domain/ItemManage/EquipItem/EquipItem.h"
#include "Domain/ItemManage/ItemData/Data/ItemDataAsset.h"
#include "Domain/ItemManage/Items/EnergyDrink/EnergyDrink.h"
#include "Domain/ItemManage/Items/RawMeat/RawMeat.h"
#include "Domain/ItemManage/PickupAble/Pickupable.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "InputActionValue.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HuntOrDie.h"
#include "Net/UnrealNetwork.h"

AHuntOrDieCharacter::AHuntOrDieCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	// Set size for collision capsule
	GetCapsuleComponent()->InitCapsuleSize(55.f, 96.0f);
	
	// Create the first person mesh that will be viewed only by this character's owner
	FirstPersonMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("First Person Mesh"));

	FirstPersonMesh->SetupAttachment(GetMesh());
	FirstPersonMesh->SetOnlyOwnerSee(true);
	FirstPersonMesh->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;
	FirstPersonMesh->SetCollisionProfileName(FName("NoCollision"));

	// Create the Camera Component	
	FirstPersonCameraComponent = CreateDefaultSubobject<UCameraComponent>(TEXT("First Person Camera"));
	FirstPersonCameraComponent->SetupAttachment(FirstPersonMesh, FName("head"));
	FirstPersonCameraComponent->SetRelativeLocationAndRotation(FVector(-2.8f, 5.89f, 0.0f), FRotator(0.0f, 90.0f, -90.0f));
	FirstPersonCameraComponent->bUsePawnControlRotation = true;
	FirstPersonCameraComponent->bEnableFirstPersonFieldOfView = true;
	FirstPersonCameraComponent->bEnableFirstPersonScale = true;
	FirstPersonCameraComponent->FirstPersonFieldOfView = 70.0f;
	FirstPersonCameraComponent->FirstPersonScale = 0.6f;

	// configure the character comps
	GetMesh()->SetOwnerNoSee(true);
	GetMesh()->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::WorldSpaceRepresentation;

	GetCapsuleComponent()->SetCapsuleSize(34.0f, 96.0f);

	// Configure character movement
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;
	GetCharacterMovement()->AirControl = 0.5f;

	InventoryComponent = CreateDefaultSubobject<UInventoryComponent>(TEXT("InventoryComponent"));
	PlayerAttribute = CreateDefaultSubobject<UPlayerAttribute>(TEXT("PlayerAttribute"));
}

void AHuntOrDieCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		DefaultWalkSpeed = MoveComp->MaxWalkSpeed;
	}
}

void AHuntOrDieCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!HasAuthority() || PlayerAttribute == nullptr)
	{
		return;
	}

	if (bIsSprinting)
	{
		const bool bIsMoving = GetVelocity().SizeSquared2D() > 1.f;
		if (bIsMoving)
		{
			PlayerAttribute->SetSprinting(true);
			PlayerAttribute->UpdateStamina(DeltaTime);

			if (PlayerAttribute->GetStamina() <= 0.f)
			{
				HandleSetSprintingServer(false);
			}
		}
	}
	else
	{
		PlayerAttribute->SetSprinting(false);
		PlayerAttribute->UpdateStamina(DeltaTime);
	}
}

void AHuntOrDieCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AHuntOrDieCharacter, CurrentHeldActor);
	DOREPLIFETIME(AHuntOrDieCharacter, bIsSprinting);
}

void AHuntOrDieCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{	
	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		// Jumping
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &AHuntOrDieCharacter::DoJumpStart);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &AHuntOrDieCharacter::DoJumpEnd);

		// Moving
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AHuntOrDieCharacter::MoveInput);

		// Looking/Aiming
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &AHuntOrDieCharacter::LookInput);
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &AHuntOrDieCharacter::LookInput);

		// Item Interaction & Hotbar
		if (InteractAction != nullptr)
		{
			EnhancedInputComponent->BindAction(InteractAction, ETriggerEvent::Started, this, &AHuntOrDieCharacter::DoInteract);
		}
		if (UseItemAction != nullptr)
		{
			EnhancedInputComponent->BindAction(UseItemAction, ETriggerEvent::Started, this, &AHuntOrDieCharacter::DoUseItem);
		}
		if (SprintAction != nullptr)
		{
			EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Started, this, &AHuntOrDieCharacter::StartSprint);
			EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Completed, this, &AHuntOrDieCharacter::StopSprint);
			EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Canceled, this, &AHuntOrDieCharacter::StopSprint);
		}

		const TObjectPtr<UInputAction> SlotActions[5] = {
			SelectSlot1Action, SelectSlot2Action, SelectSlot3Action, SelectSlot4Action, SelectSlot5Action
		};
		for (int32 SlotIdx = 0; SlotIdx < 5; ++SlotIdx)
		{
			if (SlotActions[SlotIdx] != nullptr)
			{
				EnhancedInputComponent->BindAction(SlotActions[SlotIdx], ETriggerEvent::Started, this, &AHuntOrDieCharacter::SelectHotbarSlot, SlotIdx);
			}
		}
	}
	else
	{
		UE_LOG(LogHuntOrDie, Error, TEXT("'%s' Failed to find an Enhanced Input Component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}


void AHuntOrDieCharacter::MoveInput(const FInputActionValue& Value)
{
	// get the Vector2D move axis
	FVector2D MovementVector = Value.Get<FVector2D>();

	// pass the axis values to the move input
	DoMove(MovementVector.X, MovementVector.Y);

}

void AHuntOrDieCharacter::LookInput(const FInputActionValue& Value)
{
	// get the Vector2D look axis
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	// pass the axis values to the aim input
	DoAim(LookAxisVector.X, LookAxisVector.Y);

}

void AHuntOrDieCharacter::DoAim(float Yaw, float Pitch)
{
	if (GetController())
	{
		// pass the rotation inputs
		AddControllerYawInput(Yaw);
		AddControllerPitchInput(Pitch);
	}
}

void AHuntOrDieCharacter::DoMove(float Right, float Forward)
{
	if (GetController())
	{
		// pass the move inputs
		AddMovementInput(GetActorRightVector(), Right);
		AddMovementInput(GetActorForwardVector(), Forward);
	}
}

void AHuntOrDieCharacter::DoJumpStart()
{
	// pass Jump to the character
	Jump();
}

void AHuntOrDieCharacter::DoJumpEnd()
{
	// pass StopJumping to the character
	StopJumping();
}

void AHuntOrDieCharacter::DoInteract()
{
	if (FirstPersonCameraComponent == nullptr || GetWorld() == nullptr)
	{
		return;
	}

	const FVector Start = FirstPersonCameraComponent->GetComponentLocation();
	const FVector End = Start + FirstPersonCameraComponent->GetForwardVector() * InteractTraceDistance;

	FHitResult HitResult;
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(InteractTrace), false, this);
	if (CurrentHeldActor != nullptr)
	{
		QueryParams.AddIgnoredActor(CurrentHeldActor);
	}

	if (GetWorld()->LineTraceSingleByChannel(HitResult, Start, End, ECC_Visibility, QueryParams))
	{
		if (APickupable* HitPickup = Cast<APickupable>(HitResult.GetActor()))
		{
			ServerTryPickup(HitPickup);
		}
	}
}

void AHuntOrDieCharacter::DoUseItem()
{
	OnUseItemTriggered.Broadcast(ActiveHotbarSlotIndex);

	if (HasAuthority())
	{
		HandleUseItemServer(ActiveHotbarSlotIndex);
	}
	else
	{
		ServerUseItem(ActiveHotbarSlotIndex);
	}
}

void AHuntOrDieCharacter::StartSprint()
{
	if (PlayerAttribute == nullptr || PlayerAttribute->GetStamina() <= 0.f)
	{
		return;
	}

	ApplySprintSpeed(true);

	if (HasAuthority())
	{
		HandleSetSprintingServer(true);
	}
	else
	{
		ServerSetSprinting(true);
	}
}

void AHuntOrDieCharacter::StopSprint()
{
	ApplySprintSpeed(false);

	if (HasAuthority())
	{
		HandleSetSprintingServer(false);
	}
	else
	{
		ServerSetSprinting(false);
	}
}

void AHuntOrDieCharacter::ServerSetSprinting_Implementation(bool bNewSprinting)
{
	HandleSetSprintingServer(bNewSprinting);
}

void AHuntOrDieCharacter::HandleSetSprintingServer(bool bNewSprinting)
{
	if (!HasAuthority())
	{
		return;
	}

	const bool bCanSprint = bNewSprinting && PlayerAttribute != nullptr && PlayerAttribute->GetStamina() > 0.f;
	bIsSprinting = bCanSprint;
	ApplySprintSpeed(bIsSprinting);

	if (PlayerAttribute != nullptr)
	{
		PlayerAttribute->SetSprinting(bIsSprinting);
	}
}

void AHuntOrDieCharacter::OnRep_IsSprinting()
{
	ApplySprintSpeed(bIsSprinting);
}

void AHuntOrDieCharacter::ApplySprintSpeed(bool bShouldSprint)
{
	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->MaxWalkSpeed = bShouldSprint ? (DefaultWalkSpeed + SprintSpeedBoost) : DefaultWalkSpeed;
	}
}

void AHuntOrDieCharacter::ServerUseItem_Implementation(int32 SlotIndex)
{
	const int32 ClampedIndex = FMath::Clamp(SlotIndex, 0, 4);
	ActiveHotbarSlotIndex = ClampedIndex;
	HandleUseItemServer(ClampedIndex);
}

void AHuntOrDieCharacter::HandleUseItemServer(int32 ClampedIndex)
{
	if (!HasAuthority() || !IsValid(CurrentHeldActor) || CurrentHeldSlotIndex == INDEX_NONE)
	{
		return;
	}

	// If the currently held item was already deducted from its slot on equip,
	// consuming it now uses that held unit without double-deducting.
	if (CurrentHeldItemData != nullptr && CurrentHeldItemData->bDeductQuantityOnEquip)
	{
		bCurrentHeldConsumed = true;

		if (ARawMeat* DroppedMeat = Cast<ARawMeat>(CurrentHeldActor))
		{
			DroppedMeat->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
			DroppedMeat->SetOwner(nullptr);
			DroppedMeat->SetLifeSpan(0.f);
			DroppedMeat->SetReplicateMovement(true);

			if (FirstPersonCameraComponent != nullptr)
			{
				const FVector DropLocation = FirstPersonCameraComponent->GetComponentLocation() + FirstPersonCameraComponent->GetForwardVector() * 100.f;
				DroppedMeat->SetActorLocation(DropLocation, false, nullptr, ETeleportType::TeleportPhysics);
			}

			if (UStaticMeshComponent* MeshComp = DroppedMeat->GetItemMesh())
			{
				MeshComp->IgnoreActorWhenMoving(this, true);
			}

			DroppedMeat->SetDroppedState(true);
		}
		else if (AEnergyDrink* Drink = Cast<AEnergyDrink>(CurrentHeldActor))
		{
			Drink->Consume(this);
		}
		else if (CurrentHeldActor != nullptr)
		{
			if (AEquipItem* EquipItem = Cast<AEquipItem>(CurrentHeldActor))
			{
				EquipItem->Unequip(true);
			}
			CurrentHeldActor->Destroy();
		}

		CurrentHeldActor = nullptr;
		CurrentHeldItemData = nullptr;
		CurrentHeldSlotIndex = INDEX_NONE;
		return;
	}

	if (InventoryComponent == nullptr)
	{
		return;
	}

	const TArray<FInventorySlot>& Slots = InventoryComponent->GetSlots();
	if (!Slots.IsValidIndex(ClampedIndex) || Slots[ClampedIndex].IsEmpty())
	{
		return;
	}

	if (!InventoryComponent->DeductFromSlot(ClampedIndex, 1))
	{
		return;
	}

	// If the slot is now empty and an actor was still held (e.g. bDeductQuantityOnEquip == false),
	// unequip and destroy the held actor.
	if (Slots[ClampedIndex].IsEmpty() && CurrentHeldActor != nullptr)
	{
		if (AEquipItem* EquipItem = Cast<AEquipItem>(CurrentHeldActor))
		{
			EquipItem->Unequip(true);
		}
		CurrentHeldActor->Destroy();
		CurrentHeldActor = nullptr;
		CurrentHeldItemData = nullptr;
		CurrentHeldSlotIndex = INDEX_NONE;
		bCurrentHeldConsumed = false;
	}
}

void AHuntOrDieCharacter::SelectHotbarSlot(int32 SlotIndex)
{
	const int32 ClampedIndex = FMath::Clamp(SlotIndex, 0, 4);
	ActiveHotbarSlotIndex = ClampedIndex;
	OnHotbarSlotSelected.Broadcast(ActiveHotbarSlotIndex);

	if (HasAuthority())
	{
		HandleSelectHotbarSlotServer(ClampedIndex);
	}
	else
	{
		ServerSelectHotbarSlot(ClampedIndex);
	}
}

void AHuntOrDieCharacter::ServerSelectHotbarSlot_Implementation(int32 SlotIndex)
{
	const int32 ClampedIndex = FMath::Clamp(SlotIndex, 0, 4);
	ActiveHotbarSlotIndex = ClampedIndex;
	HandleSelectHotbarSlotServer(ClampedIndex);
}

void AHuntOrDieCharacter::HandleSelectHotbarSlotServer(int32 ClampedIndex)
{
	if (!HasAuthority())
	{
		return;
	}

	UnequipCurrentHeldItemServer();

	if (InventoryComponent == nullptr)
	{
		return;
	}

	const TArray<FInventorySlot>& Slots = InventoryComponent->GetSlots();
	if (!Slots.IsValidIndex(ClampedIndex) || Slots[ClampedIndex].IsEmpty())
	{
		return;
	}

	UItemDataAsset* NewItemData = Slots[ClampedIndex].ItemData;
	if (NewItemData == nullptr)
	{
		return;
	}

	if (NewItemData->bDeductQuantityOnEquip)
	{
		if (Slots[ClampedIndex].Quantity < 1 || !InventoryComponent->DeductFromSlot(ClampedIndex, 1))
		{
			return;
		}
	}

	CurrentHeldItemData = NewItemData;
	CurrentHeldSlotIndex = ClampedIndex;
	bCurrentHeldConsumed = false;
	SpawnAndAttachHeldItem(NewItemData);
}

void AHuntOrDieCharacter::UnequipCurrentHeldItemServer()
{
	if (!HasAuthority())
	{
		return;
	}

	if (CurrentHeldItemData != nullptr && CurrentHeldItemData->bDeductQuantityOnEquip && !bCurrentHeldConsumed && InventoryComponent != nullptr)
	{
		InventoryComponent->ReturnToSlot(CurrentHeldSlotIndex, CurrentHeldItemData, 1);
	}

	if (CurrentHeldActor != nullptr)
	{
		if (AEquipItem* EquipItem = Cast<AEquipItem>(CurrentHeldActor))
		{
			EquipItem->Unequip(true);
		}
		CurrentHeldActor->Destroy();
		CurrentHeldActor = nullptr;
	}

	CurrentHeldItemData = nullptr;
	CurrentHeldSlotIndex = INDEX_NONE;
	bCurrentHeldConsumed = false;
}

void AHuntOrDieCharacter::SpawnAndAttachHeldItem(UItemDataAsset* ItemData)
{
	if (!HasAuthority() || ItemData == nullptr || ItemData->HeldActorClass == nullptr || GetWorld() == nullptr)
	{
		return;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.Instigator = this;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AActor* SpawnedActor = GetWorld()->SpawnActor<AActor>(ItemData->HeldActorClass, GetActorTransform(), SpawnParams);
	if (SpawnedActor == nullptr)
	{
		return;
	}

	CurrentHeldActor = SpawnedActor;

	if (AEquipItem* EquipItem = Cast<AEquipItem>(SpawnedActor))
	{
		USceneComponent* InitialTarget = IsLocallyControlled() ? Cast<USceneComponent>(FirstPersonMesh) : Cast<USceneComponent>(GetMesh());
		EquipItem->Equip(this, InitialTarget, NAME_None);
	}
	else
	{
		if (APickupable* Pickup = Cast<APickupable>(SpawnedActor))
		{
			Pickup->SetEquippedState(true);
		}
		else
		{
			SpawnedActor->SetActorEnableCollision(false);
		}
	}

	AttachHeldActorForPerspective(SpawnedActor);
}

void AHuntOrDieCharacter::OnRep_CurrentHeldActor()
{
	if (IsValid(CurrentHeldActor))
	{
		AttachHeldActorForPerspective(CurrentHeldActor);
	}
}

void AHuntOrDieCharacter::AttachHeldActorForPerspective(AActor* ActorToAttach)
{
	if (!IsValid(ActorToAttach))
	{
		return;
	}

	USkeletalMeshComponent* TargetMesh = nullptr;
	FName TargetSocket = NAME_None;

	if (IsLocallyControlled())
	{
		TargetMesh = FirstPersonMesh;
		TargetSocket = FName(TEXT("HandGrip_R"));
	}
	else
	{
		TargetMesh = GetMesh();
		if (TargetMesh != nullptr)
		{
			if (TargetMesh->DoesSocketExist(FName(TEXT("HandGrip_R"))))
			{
				TargetSocket = FName(TEXT("HandGrip_R"));
			}
			else if (TargetMesh->DoesSocketExist(FName(TEXT("hand_r"))))
			{
				TargetSocket = FName(TEXT("hand_r"));
			}
		}
	}

	if (APickupable* Pickup = Cast<APickupable>(ActorToAttach))
	{
		if (UStaticMeshComponent* MeshComp = Pickup->GetItemMesh())
		{
			MeshComp->SetOnlyOwnerSee(false);
			MeshComp->SetOwnerNoSee(false);
		}
	}

	if (TargetMesh != nullptr)
	{
		ActorToAttach->AttachToComponent(TargetMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TargetSocket);
	}
}

void AHuntOrDieCharacter::ServerTryPickup_Implementation(APickupable* TargetPickup)
{
	if (TargetPickup != nullptr)
	{
		TargetPickup->TryPickup(this);
	}
}
