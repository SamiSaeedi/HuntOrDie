// Copyright Epic Games, Inc. All Rights Reserved.

#include "HuntOrDieCharacter.h"
#include "Engine/OverlapResult.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Domain/Character/PlayerComponent/InventoryComponent/InventoryComponent.h"
#include "Domain/Character/PlayerComponent/PlayerAttributeComponent/PlayerAttribute.h"
#include "Domain/Character/PlayerComponent/PlayerCombatComponent/PlayerCombatComponent.h"
#include "Domain/Global/Animal/AnimalCharacterBase.h"
#include "Domain/Global/SausageDeliveryBasket/SausageDeliveryBasket.h"
#include "Kismet/GameplayStatics.h"
#include "Domain/ItemManage/EquipItem/EquipItem.h"
#include "Domain/ItemManage/ItemData/Data/ItemDataAsset.h"
#include "Domain/ItemManage/Items/EnergyDrink/EnergyDrink.h"
#include "Domain/ItemManage/Items/RawMeat/RawMeat.h"
#include "Domain/ItemManage/Items/Sausage/Sausage.h"
#include "Domain/ItemManage/Items/Spear/Spear.h"
#include "Domain/ItemManage/Items/Sword/Sword.h"
#include "Domain/ItemManage/PickupAble/Pickupable.h"
#include "Domain/Team/HuntOrDiePlayerState.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HuntOrDie.h"
#include "HuntOrDieGameMode.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

void UBluecowCameraShakePattern::UpdateShakePatternImpl(const FCameraShakePatternUpdateParams& Params, FCameraShakePatternUpdateResult& OutResult)
{
	Elapsed += Params.DeltaTime;
	const float Alpha = FMath::Clamp(1.f - (Elapsed / ShakeDuration), 0.f, 1.f);
	OutResult.Rotation = FRotator(
		FMath::Sin(Elapsed * 28.f) * 0.55f * Alpha,
		FMath::Cos(Elapsed * 23.f) * 0.35f * Alpha,
		0.f
	);
}

UBluecowDrinkCameraShake::UBluecowDrinkCameraShake(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bSingleInstance = true;
	SetRootShakePattern(CreateDefaultSubobject<UBluecowCameraShakePattern>(TEXT("BluecowPattern")));
}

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
	FirstPersonMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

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
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	GetCapsuleComponent()->SetCapsuleSize(34.0f, 96.0f);

	// Configure character movement
	GetCharacterMovement()->MaxWalkSpeed = DefaultWalkSpeed;
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;
	GetCharacterMovement()->AirControl = 0.5f;

	InventoryComponent = CreateDefaultSubobject<UInventoryComponent>(TEXT("InventoryComponent"));
	PlayerAttribute = CreateDefaultSubobject<UPlayerAttribute>(TEXT("PlayerAttribute"));
	PlayerCombatComponent = CreateDefaultSubobject<UPlayerCombatComponent>(TEXT("PlayerCombatComponent"));

	static ConstructorHelpers::FObjectFinder<UInputAction> DefaultSprintAction(TEXT("/Game/Input/Actions/IA_Sprint.IA_Sprint"));
	if (DefaultSprintAction.Succeeded())
	{
		SprintAction = DefaultSprintAction.Object;
	}
}

void AHuntOrDieCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		DefaultWalkSpeed = 500.f;
		MoveComp->MaxWalkSpeed = DefaultWalkSpeed;
	}

	if (PlayerCombatComponent != nullptr)
	{
		PlayerCombatComponent->OnPlayerDeath.AddUniqueDynamic(this, &AHuntOrDieCharacter::HandlePlayerDeath);
	}

	ResolvePlayerAttribute();
	UE_LOG(LogHuntOrDie, Log, TEXT("BeginPlay '%s': PlayerAttribute=%s, Stamina=%.1f"),
		*GetNameSafe(this), *GetNameSafe(PlayerAttribute), PlayerAttribute ? PlayerAttribute->GetStamina() : -1.f);

	if (IsLocallyControlled())
	{
		if (const APlayerController* PC = Cast<APlayerController>(GetController()))
		{
			if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
			{
				if (SprintAction == nullptr)
				{
					SprintAction = LoadObject<UInputAction>(nullptr, TEXT("/Game/Input/Actions/IA_Sprint.IA_Sprint"));
				}
				if (SprintAction != nullptr && Subsystem->QueryKeysMappedToAction(SprintAction).Num() == 0)
				{
					if (UInputMappingContext* DefaultIMC = LoadObject<UInputMappingContext>(nullptr, TEXT("/Game/Input/IMC_Default.IMC_Default")))
					{
						Subsystem->AddMappingContext(DefaultIMC, 0);
						UE_LOG(LogHuntOrDie, Warning, TEXT("Sprint fix: added IMC_Default because IA_Sprint had 0 mapped keys on '%s'."), *GetNameSafe(this));
					}
				}
			}
		}
	}
}

void AHuntOrDieCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	UPlayerAttribute* Attr = ResolvePlayerAttribute();
	if (!HasAuthority() || Attr == nullptr)
	{
		return;
	}

	if (bIsSprinting)
	{
		const bool bIsMoving = GetVelocity().SizeSquared2D() > 1.f;
		if (bIsMoving)
		{
			Attr->SetSprinting(true);
			Attr->UpdateStamina(DeltaTime);

			if (Attr->GetStamina() <= 0.f)
			{
				HandleSetSprintingServer(false);
			}
		}
		else
		{
			Attr->SetSprinting(false);
			Attr->UpdateStamina(DeltaTime);
		}
	}
	else
	{
		Attr->SetSprinting(false);
		Attr->UpdateStamina(DeltaTime);
	}

	if (PlayerCombatComponent != nullptr && PlayerCombatComponent->IsAlive() && GetCharacterMovement() != nullptr)
	{
		if (GetCharacterMovement()->IsFalling())
		{
			FallDuration += DeltaTime;
			if (FallDuration > 3.0f)
			{
				FallDuration = 0.0f;
				UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Fall Death: Player='%s' fell > 3.0s -> killing"), *GetNameSafe(this));
				if (UPlayerAttribute* FallAttr = ResolvePlayerAttribute())
				{
					FallAttr->TakeDamage(FallAttr->GetMaxHealth());
				}
				PlayerCombatComponent->Die();
			}
		}
		else
		{
			FallDuration = 0.0f;
		}
	}
	else
	{
		FallDuration = 0.0f;
	}
}

void AHuntOrDieCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AHuntOrDieCharacter, CurrentHeldActor);
	DOREPLIFETIME(AHuntOrDieCharacter, bIsSprinting);
	DOREPLIFETIME(AHuntOrDieCharacter, bHasSpearEquipped);
	DOREPLIFETIME(AHuntOrDieCharacter, bIsAimingSpear);
	DOREPLIFETIME(AHuntOrDieCharacter, bIsThrowingSpear);
	DOREPLIFETIME(AHuntOrDieCharacter, bHasSwordEquipped);
	DOREPLIFETIME(AHuntOrDieCharacter, bIsBlockingSword);
	DOREPLIFETIME(AHuntOrDieCharacter, bIsAttackingSword);
	DOREPLIFETIME(AHuntOrDieCharacter, bIsStunned);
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
		if (SprintAction == nullptr)
		{
			SprintAction = LoadObject<UInputAction>(nullptr, TEXT("/Game/Input/Actions/IA_Sprint.IA_Sprint"));
		}

		if (SprintAction != nullptr)
		{
			EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Started, this, &AHuntOrDieCharacter::StartSprint);
			EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Completed, this, &AHuntOrDieCharacter::StopSprint);
			EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Canceled, this, &AHuntOrDieCharacter::StopSprint);
			UE_LOG(LogHuntOrDie, Log, TEXT("'%s': Bound SprintAction '%s'."), *GetNameSafe(this), *GetNameSafe(SprintAction));
		}
		else
		{
			UE_LOG(LogHuntOrDie, Warning, TEXT("'%s': SprintAction is null in SetupPlayerInputComponent!"), *GetNameSafe(this));
		}
		if (AimAction != nullptr)
		{
			EnhancedInputComponent->BindAction(AimAction, ETriggerEvent::Started, this, &AHuntOrDieCharacter::StartAim);
			EnhancedInputComponent->BindAction(AimAction, ETriggerEvent::Completed, this, &AHuntOrDieCharacter::StopAim);
			EnhancedInputComponent->BindAction(AimAction, ETriggerEvent::Canceled, this, &AHuntOrDieCharacter::StopAim);
		}
		if (AttackAction != nullptr)
		{
			EnhancedInputComponent->BindAction(AttackAction, ETriggerEvent::Started, this, &AHuntOrDieCharacter::DoAttack);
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
	if (IsValid(OverlappingDeliveryBasket))
	{
		if (!OverlappingDeliveryBasket->IsSameTeam(this))
		{
			NotifyWrongBasketLocal(OverlappingDeliveryBasket->GetWrongTeamMessage());
			return;
		}

		if (HasSausageSelected())
		{
			if (HasAuthority())
			{
				OverlappingDeliveryBasket->TryDeliverSausageServer(this);
			}
			else
			{
				ServerDeliverSausage(OverlappingDeliveryBasket);
			}
			return;
		}
	}

	if (FirstPersonCameraComponent == nullptr || GetWorld() == nullptr)
	{
		return;
	}

	const FVector Start = FirstPersonCameraComponent->GetComponentLocation();
	const FVector End = Start + FirstPersonCameraComponent->GetForwardVector() * InteractTraceDistance;

	APickupable* BestPickup = nullptr;

	// 1. Exact crosshair line trace first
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
			if (HitPickup->CanBePickedUpBy(this))
			{
				BestPickup = HitPickup;
			}
		}
	}

	// 2. Generous sphere sweep fallback (75cm radius) for easy pickup without pixel-perfect aim
	if (BestPickup == nullptr)
	{
		TArray<FHitResult> SweepHits;
		const FCollisionShape SweepSphere = FCollisionShape::MakeSphere(75.f);
		if (GetWorld()->SweepMultiByChannel(SweepHits, Start, End, FQuat::Identity, ECC_Visibility, SweepSphere, QueryParams))
		{
			float BestDistSq = FLT_MAX;
			const FVector PlayerLoc = GetActorLocation();
			for (const FHitResult& Hit : SweepHits)
			{
				if (APickupable* Candidate = Cast<APickupable>(Hit.GetActor()))
				{
					if (Candidate->CanBePickedUpBy(this))
					{
						const float DistSq = FVector::DistSquared(PlayerLoc, Candidate->GetActorLocation());
						if (DistSq < BestDistSq)
						{
							BestDistSq = DistSq;
							BestPickup = Candidate;
						}
					}
				}
			}
		}
	}

	// 3. Nearby overlap fallback (160cm radius around player)
	if (BestPickup == nullptr)
	{
		TArray<FOverlapResult> Overlaps;
		const FCollisionShape OverlapSphere = FCollisionShape::MakeSphere(160.f);
		if (GetWorld()->OverlapMultiByChannel(Overlaps, GetActorLocation(), FQuat::Identity, ECC_Visibility, OverlapSphere, QueryParams))
		{
			float BestDistSq = FLT_MAX;
			const FVector PlayerLoc = GetActorLocation();
			for (const FOverlapResult& Ov : Overlaps)
			{
				if (APickupable* Candidate = Cast<APickupable>(Ov.GetActor()))
				{
					if (Candidate->CanBePickedUpBy(this))
					{
						const float DistSq = FVector::DistSquared(PlayerLoc, Candidate->GetActorLocation());
						if (DistSq < BestDistSq)
						{
							BestDistSq = DistSq;
							BestPickup = Candidate;
						}
					}
				}
			}
		}
	}

	if (BestPickup != nullptr)
	{
		if (HasAuthority())
		{
			BestPickup->TryPickup(this);
		}
		else
		{
			ServerTryPickup(BestPickup);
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
	UPlayerAttribute* Attr = ResolvePlayerAttribute();
	if (Attr == nullptr || Attr->GetStamina() <= 0.f)
	{
		UE_LOG(LogHuntOrDie, Warning, TEXT("StartSprint blocked on '%s': PlayerAttribute=%s, Stamina=%.2f"),
			*GetNameSafe(this), *GetNameSafe(Attr), Attr ? Attr->GetStamina() : -1.f);
		return;
	}

	ApplySprintSpeed(true);
	UE_LOG(LogHuntOrDie, Log, TEXT("StartSprint on '%s': MaxWalkSpeed=%.1f, Stamina=%.1f"),
		*GetNameSafe(this), GetCharacterMovement() ? GetCharacterMovement()->MaxWalkSpeed : -1.f, Attr->GetStamina());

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

	UPlayerAttribute* Attr = ResolvePlayerAttribute();
	const bool bCanSprint = bNewSprinting && Attr != nullptr && Attr->GetStamina() > 0.f;
	bIsSprinting = bCanSprint;
	ApplySprintSpeed(bIsSprinting);

	if (Attr != nullptr)
	{
		Attr->SetSprinting(bIsSprinting);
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
	const int32 ClampedIndex = FMath::Clamp(SlotIndex, 0, 6);
	ActiveHotbarSlotIndex = ClampedIndex;
	HandleUseItemServer(ClampedIndex);
}

void AHuntOrDieCharacter::HandleUseItemServer(int32 ClampedIndex)
{
	if (!HasAuthority() || !IsValid(CurrentHeldActor) || CurrentHeldSlotIndex == INDEX_NONE)
	{
		return;
	}

	// Sausages are only delivered at the basket via E, never consumed via Q
	if (CurrentHeldActor->IsA<ASausage>() || (CurrentHeldItemData != nullptr && (CurrentHeldItemData->ItemID == FName(TEXT("Sausage")) || CurrentHeldItemData->ItemType == EItemType::Processed)))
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
			UAnimMontage* DrinkMontage = CurrentHeldItemData->UseMontage ? CurrentHeldItemData->UseMontage.Get() : Drink->GetUseMontage();
			Drink->Consume(this);
			MulticastPlayConsumeEnergyDrinkMontage(DrinkMontage, CurrentHeldItemData);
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
		if (ASword* EquippedSword = Cast<ASword>(CurrentHeldActor))
	{
		EquippedSword->MulticastSetSlashTrailActive(false);
	}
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
		if (ASword* EquippedSword = Cast<ASword>(CurrentHeldActor))
	{
		EquippedSword->MulticastSetSlashTrailActive(false);
	}
	CurrentHeldItemData = nullptr;
		CurrentHeldSlotIndex = INDEX_NONE;
		bCurrentHeldConsumed = false;
	}
}

void AHuntOrDieCharacter::SelectHotbarSlot(int32 SlotIndex)
{
	const int32 ClampedIndex = FMath::Clamp(SlotIndex, 0, 6);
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

void AHuntOrDieCharacter::ActivateWheelSlot(int32 SlotIndex)
{
	const int32 ClampedIndex = FMath::Clamp(SlotIndex, 0, 6);
	ActiveHotbarSlotIndex = ClampedIndex;
	OnHotbarSlotSelected.Broadcast(ActiveHotbarSlotIndex);

	if (HasAuthority())
	{
		HandleActivateWheelSlotServer(ClampedIndex);
	}
	else
	{
		ServerActivateWheelSlot(ClampedIndex);
	}
}

void AHuntOrDieCharacter::ServerActivateWheelSlot_Implementation(int32 SlotIndex)
{
	const int32 ClampedIndex = FMath::Clamp(SlotIndex, 0, 6);
	ActiveHotbarSlotIndex = ClampedIndex;
	HandleActivateWheelSlotServer(ClampedIndex);
}

void AHuntOrDieCharacter::UseEnergyDrink(int32 SlotIndex)
{
	if (!HasAuthority() || InventoryComponent == nullptr)
	{
		return;
	}

	const TArray<FInventorySlot>& Slots = InventoryComponent->GetSlots();
	if (!Slots.IsValidIndex(SlotIndex) || Slots[SlotIndex].IsEmpty())
	{
		return;
	}

	UItemDataAsset* ItemData = Slots[SlotIndex].ItemData;
	if (ItemData == nullptr)
	{
		return;
	}

	if (CurrentHeldSlotIndex == SlotIndex)
	{
		bCurrentHeldConsumed = true;
		UnequipCurrentHeldItemServer();
	}

	if (InventoryComponent->DeductFromSlot(SlotIndex, 1))
	{
		UAnimMontage* MontageToPlay = ItemData->UseMontage;
		if (UWorld* World = GetWorld())
		{
			TSubclassOf<AEnergyDrink> DrinkClass = AEnergyDrink::StaticClass();
			if (ItemData->HeldActorClass != nullptr && ItemData->HeldActorClass->IsChildOf(AEnergyDrink::StaticClass()))
			{
				DrinkClass = *ItemData->HeldActorClass;
			}
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (AEnergyDrink* TempDrink = World->SpawnActor<AEnergyDrink>(DrinkClass, GetActorLocation(), FRotator::ZeroRotator, Params))
			{
				if (MontageToPlay == nullptr)
				{
					MontageToPlay = TempDrink->GetUseMontage();
				}
				TempDrink->Consume(this);
				TempDrink->Destroy();
			}
		}

		MulticastPlayConsumeEnergyDrinkMontage(MontageToPlay, ItemData);
		UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] UseEnergyDrink: Player='%s', Slot=%d, Item='%s'"),
			*GetNameSafe(this), SlotIndex, *ItemData->GetName());
	}
}

void AHuntOrDieCharacter::MulticastPlayConsumeEnergyDrinkMontage_Implementation(UAnimMontage* OverrideMontage, UItemDataAsset* ConsumedItemData)
{
	ClearActiveDrinkMesh();

	if (IsLocallyControlled() && ConsumedItemData != nullptr)
	{
		const FString IdStr = ConsumedItemData->ItemID.ToString().ToLower();
		const FString AssetStr = ConsumedItemData->GetName().ToLower();
		if (IdStr.Contains(TEXT("bluecow")) || IdStr.Contains(TEXT("dilistir")) || AssetStr.Contains(TEXT("dilistir")))
		{
			if (APlayerController* PC = Cast<APlayerController>(GetController()))
			{
				PC->ClientStartCameraShake(UBluecowDrinkCameraShake::StaticClass(), 1.0f);
			}
			OnLocalDrinkFeedback.Broadcast(EDrinkFeedbackType::Bluecow, 15.f);
		}
		else if (IdStr.Contains(TEXT("slime")) || AssetStr.Contains(TEXT("slime")))
		{
			OnLocalDrinkFeedback.Broadcast(EDrinkFeedbackType::Slime, 15.f);
		}
	}

	UAnimMontage* MontageToPlay = OverrideMontage != nullptr ? OverrideMontage : ConsumeEnergyDrinkMontage.Get();
	if (MontageToPlay == nullptr || GetMesh() == nullptr)
	{
		return;
	}

	UAnimInstance* AnimInst = GetMesh()->GetAnimInstance();
	if (AnimInst == nullptr)
	{
		return;
	}

	const float PlayedLen = AnimInst->Montage_Play(MontageToPlay, 1.0f);
	if (PlayedLen <= 0.f)
	{
		return;
	}

	// Attach the drink mesh to HandGrip_R locally on Server and every Client
	UStaticMesh* DrinkStaticMesh = ConsumedItemData ? ConsumedItemData->WorldMesh.Get() : nullptr;
	if (DrinkStaticMesh == nullptr && ConsumedItemData != nullptr && ConsumedItemData->HeldActorClass != nullptr)
	{
		if (const APickupable* DefaultPickup = Cast<APickupable>(ConsumedItemData->HeldActorClass->GetDefaultObject()))
		{
			if (const UStaticMeshComponent* DefaultMeshComp = DefaultPickup->GetItemMesh())
			{
				DrinkStaticMesh = DefaultMeshComp->GetStaticMesh();
			}
		}
	}

	if (DrinkStaticMesh != nullptr)
	{
		UStaticMeshComponent* DrinkMeshComp = NewObject<UStaticMeshComponent>(this);
		DrinkMeshComp->SetStaticMesh(DrinkStaticMesh);
		DrinkMeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		DrinkMeshComp->SetSimulatePhysics(false);
		DrinkMeshComp->SetCastShadow(false);
		DrinkMeshComp->RegisterComponent();

		const FName HandSocket(TEXT("BlueCow_lSocket"));
		const FName TargetSocket = GetMesh()->DoesSocketExist(HandSocket) ? HandSocket : FName(TEXT("hand_l"));
		DrinkMeshComp->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, TargetSocket);
		if (ConsumedItemData != nullptr)
		{
			DrinkMeshComp->SetRelativeLocation(ConsumedItemData->AttachLocationOffset);
			DrinkMeshComp->SetRelativeRotation(ConsumedItemData->AttachRotationOffset);
			DrinkMeshComp->SetRelativeScale3D(ConsumedItemData->AttachScale);
		}
		ActiveDrinkMeshComponent = DrinkMeshComp;
	}

	DrinkMontageEndedDelegate.BindUObject(this, &AHuntOrDieCharacter::OnDrinkMontageEnded);
	AnimInst->Montage_SetEndDelegate(DrinkMontageEndedDelegate, MontageToPlay);

	UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Drink Montage [%s]: Player='%s' -> Playing '%s' (Len=%.2fs, Mesh='%s')"),
		HasAuthority() ? TEXT("Server") : TEXT("Client"),
		*GetNameSafe(this), *GetNameSafe(MontageToPlay), PlayedLen, *GetNameSafe(DrinkStaticMesh));
}

void AHuntOrDieCharacter::OnDrinkMontageEnded(UAnimMontage* Montage, bool bInterrupted)
{
	ClearActiveDrinkMesh();
}

void AHuntOrDieCharacter::ClearActiveDrinkMesh()
{
	if (ActiveDrinkMeshComponent != nullptr)
	{
		ActiveDrinkMeshComponent->DestroyComponent();
		ActiveDrinkMeshComponent = nullptr;
	}
}

void AHuntOrDieCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ClearActiveDrinkMesh();
	Super::EndPlay(EndPlayReason);
}

void AHuntOrDieCharacter::HandleActivateWheelSlotServer(int32 ClampedIndex)
{
	if (!HasAuthority() || InventoryComponent == nullptr)
	{
		return;
	}

	const TArray<FInventorySlot>& Slots = InventoryComponent->GetSlots();
	if (!Slots.IsValidIndex(ClampedIndex) || Slots[ClampedIndex].IsEmpty())
	{
		return;
	}

	UItemDataAsset* ItemData = Slots[ClampedIndex].ItemData;
	if (ItemData == nullptr)
	{
		return;
	}

	const bool bIsEnergyDrink = (ItemData->ItemType == EItemType::Consumable)
		|| (ItemData->HeldActorClass != nullptr && ItemData->HeldActorClass->IsChildOf(AEnergyDrink::StaticClass()));

	if (bIsEnergyDrink)
	{
		UseEnergyDrink(ClampedIndex);
		return;
	}

	UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Wheel Equip Item: Player='%s', Slot=%d, Item='%s'"),
		*GetNameSafe(this), ClampedIndex, *ItemData->GetName());
	HandleSelectHotbarSlotServer(ClampedIndex);
}

void AHuntOrDieCharacter::ServerSelectHotbarSlot_Implementation(int32 SlotIndex)
{
	const int32 ClampedIndex = FMath::Clamp(SlotIndex, 0, 6);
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

	const bool bWasAiming = bIsAimingSpear;
	const bool bWasBlocking = bIsBlockingSword;
	if (ASword* EquippedSword = Cast<ASword>(CurrentHeldActor))
	{
		EquippedSword->MulticastSetSlashTrailActive(false);
	}
	CurrentHeldItemData = nullptr;
	CurrentHeldSlotIndex = INDEX_NONE;
	bCurrentHeldConsumed = false;
	bHasSpearEquipped = false;
	bIsAimingSpear = false;
	bIsThrowingSpear = false;
	bThrowReleasedThisSwing = false;
	bHasSwordEquipped = false;
	bIsBlockingSword = false;
	bIsAttackingSword = false;
	SwordComboStep = 0;
	bQueuedNextSwordCombo = false;
	bSwordComboWindowOpen = false;
	ClearSwordTimersServer();

	if (bWasAiming)
	{
		OnSpearAimStateChanged.Broadcast(false);
		OnBP_SpearAimChanged(false);
		UpdateSpearAimMontagePlayback(false);
	}
	if (bWasBlocking)
	{
		UpdateSwordBlockMontagePlayback(false);
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(SpearThrowFinishTimerHandle);
	}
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
	bHasSpearEquipped = SpawnedActor->IsA<ASpear>();
	bHasSwordEquipped = SpawnedActor->IsA<ASword>();
	if (!bHasSpearEquipped)
	{
		bIsAimingSpear = false;
		bIsThrowingSpear = false;
	}
	if (!bHasSwordEquipped)
	{
		bIsBlockingSword = false;
		bIsAttackingSword = false;
		SwordComboStep = 0;
		bQueuedNextSwordCombo = false;
		bSwordComboWindowOpen = false;
	}

	if (AEquipItem* EquipItem = Cast<AEquipItem>(SpawnedActor))
	{
		const bool bUseFirstPersonMesh = IsLocallyControlled()
			&& FirstPersonMesh != nullptr
			&& !FirstPersonMesh->bHiddenInGame
			&& FirstPersonMesh->IsVisible()
			&& FirstPersonMesh->GetSkeletalMeshAsset() != nullptr;
		USceneComponent* InitialTarget = bUseFirstPersonMesh ? Cast<USceneComponent>(FirstPersonMesh) : Cast<USceneComponent>(GetMesh());
		EquipItem->Equip(this, InitialTarget, ItemData->AttachSocketName);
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

	const bool bUseFirstPersonMesh = IsLocallyControlled()
		&& FirstPersonMesh != nullptr
		&& !FirstPersonMesh->bHiddenInGame
		&& FirstPersonMesh->IsVisible()
		&& FirstPersonMesh->GetSkeletalMeshAsset() != nullptr;

	USkeletalMeshComponent* TargetMesh = bUseFirstPersonMesh ? FirstPersonMesh : GetMesh();

	const UItemDataAsset* ItemData = CurrentHeldItemData.Get();
	if (ItemData == nullptr)
	{
		if (const APickupable* Pickup = Cast<APickupable>(ActorToAttach))
		{
			ItemData = Pickup->GetItemData();
		}
	}

	ActorToAttach->SetActorHiddenInGame(false);

	if (APickupable* Pickup = Cast<APickupable>(ActorToAttach))
	{
		if (UStaticMeshComponent* MeshComp = Pickup->GetItemMesh())
		{
			MeshComp->SetOnlyOwnerSee(false);
			MeshComp->SetOwnerNoSee(false);
			MeshComp->SetHiddenInGame(false);
		}
		if (USkeletalMeshComponent* SkelMeshComp = Pickup->GetItemSkeletalMesh())
		{
			SkelMeshComp->SetOnlyOwnerSee(false);
			SkelMeshComp->SetOwnerNoSee(false);
			SkelMeshComp->SetHiddenInGame(false);
		}
	}

	if (TargetMesh == nullptr)
	{
		return;
	}

	FName TargetSocket = NAME_None;
	if (ItemData != nullptr && !ItemData->AttachSocketName.IsNone())
	{
		if (TargetMesh->DoesSocketExist(ItemData->AttachSocketName))
		{
			TargetSocket = ItemData->AttachSocketName;
		}
		else
		{
			UE_LOG(LogHuntOrDie, Warning, TEXT("AttachHeldActorForPerspective: AttachSocketName '%s' on '%s' does not exist on mesh '%s'."),
				*ItemData->AttachSocketName.ToString(), *ItemData->GetName(), *TargetMesh->GetName());
		}
	}
	else
	{
		UE_LOG(LogHuntOrDie, Warning, TEXT("AttachHeldActorForPerspective: AttachSocketName is None or ItemData is null for '%s'."),
			*ActorToAttach->GetName());
	}

	ActorToAttach->AttachToComponent(TargetMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TargetSocket);

	if (ActorToAttach->IsA<ASword>())
	{
		// Axe snaps directly to the hand socket with zero DataAsset offset
		ActorToAttach->SetActorRelativeLocation(FVector::ZeroVector);
		ActorToAttach->SetActorRelativeRotation(FRotator::ZeroRotator);
		ActorToAttach->SetActorRelativeScale3D(FVector::OneVector);
	}
	else if (ItemData != nullptr)
	{
		ActorToAttach->SetActorRelativeLocation(ItemData->AttachLocationOffset);
		ActorToAttach->SetActorRelativeRotation(ItemData->AttachRotationOffset);
		ActorToAttach->SetActorRelativeScale3D(ItemData->AttachScale);
	}
}

void AHuntOrDieCharacter::ServerTryPickup_Implementation(APickupable* TargetPickup)
{
	if (TargetPickup != nullptr)
	{
		TargetPickup->TryPickup(this);
	}
}

void AHuntOrDieCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	FallDuration = 0.0f;

	if (!HasAuthority() || NewController == nullptr || InventoryComponent == nullptr)
	{
		return;
	}

	if (AHuntOrDiePlayerState* HDPS = NewController->GetPlayerState<AHuntOrDiePlayerState>())
	{
		TArray<FInventorySlot> SavedWeapons;
		HDPS->ConsumeSavedWeaponsForRespawn(SavedWeapons);
		if (SavedWeapons.Num() > 0)
		{
			for (const FInventorySlot& WeaponSlot : SavedWeapons)
			{
				if (WeaponSlot.ItemData != nullptr && WeaponSlot.Quantity > 0)
				{
					InventoryComponent->AddItem(WeaponSlot.ItemData, WeaponSlot.Quantity);
					UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Respawn Restore: Player='%s', RestoredWeapon='%s', Qty=%d"),
						*HDPS->GetPlayerName(), *WeaponSlot.ItemData->GetName(), WeaponSlot.Quantity);
				}
			}

			HandleSelectHotbarSlotServer(0);
		}
	}
}

void AHuntOrDieCharacter::HandlePlayerDeath()
{
	FallDuration = 0.0f;
	ClearActiveDrinkMesh();

	// Both server & clients: disable movement/collision and enter ragdoll
	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->StopMovementImmediately();
		MoveComp->DisableMovement();
	}

	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	if (USkeletalMeshComponent* BodyMesh = GetMesh())
	{
		if (UAnimInstance* AnimInst = BodyMesh->GetAnimInstance())
		{
			AnimInst->StopAllMontages(0.1f);
		}
		BodyMesh->SetCollisionProfileName(TEXT("Ragdoll"));
		BodyMesh->SetSimulatePhysics(true);
		BodyMesh->SetAllBodiesSimulatePhysics(true);
		BodyMesh->WakeAllRigidBodies();
		BodyMesh->bBlendPhysics = true;
	}

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (PC->IsLocalController())
		{
			PC->SetIgnoreMoveInput(true);
			PC->SetIgnoreLookInput(true);
		}
	}

	if (!HasAuthority())
	{
		return;
	}

	const FString PlayerLabel = GetPlayerState() ? GetPlayerState()->GetPlayerName() : GetName();
	UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Death Triggered: Player='%s', Pawn='%s', Loc=%s"),
		*PlayerLabel, *GetNameSafe(this), *GetActorLocation().ToString());

	bIsSprinting = false;
	bIsAimingSpear = false;
	bIsBlockingSword = false;
	ClearSwordTimersServer();

	// Return any unconsumed held item back to inventory before sorting weapons vs drops
	bCurrentHeldConsumed = false;
	UnequipCurrentHeldItemServer();

	TArray<FInventorySlot> PreservedWeapons;
	if (InventoryComponent != nullptr)
	{
		const TArray<FInventorySlot> SlotsSnapshot = InventoryComponent->GetSlots();
		UWorld* World = GetWorld();
		const FVector DeathLoc = GetActorLocation();

		for (int32 SlotIdx = 0; SlotIdx < SlotsSnapshot.Num(); ++SlotIdx)
		{
			const FInventorySlot& Slot = SlotsSnapshot[SlotIdx];
			if (Slot.IsEmpty())
			{
				continue;
			}

			if (Slot.ItemData->ItemType == EItemType::Weapon)
			{
				PreservedWeapons.Add(Slot);
				UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Death Preserve Weapon: Player='%s', Slot=%d, Item='%s', Qty=%d"),
					*PlayerLabel, SlotIdx, *Slot.ItemData->GetName(), Slot.Quantity);
			}
			else
			{
				if (World != nullptr)
				{
					TSubclassOf<APickupable> DropClass = APickupable::StaticClass();
					if (Slot.ItemData->HeldActorClass != nullptr && Slot.ItemData->HeldActorClass->IsChildOf(APickupable::StaticClass()))
					{
						DropClass = *Slot.ItemData->HeldActorClass;
					}

					const float AngleRad = FMath::FRandRange(0.f, 2.f * PI);
					const float Radius = FMath::FRandRange(25.f, 65.f);
					const FVector SpawnLoc = DeathLoc + FVector(FMath::Cos(AngleRad) * Radius, FMath::Sin(AngleRad) * Radius, 35.f);
					const FRotator SpawnRot(0.f, FMath::FRandRange(0.f, 360.f), 0.f);

					FActorSpawnParameters SpawnParams;
					SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
					if (APickupable* Dropped = World->SpawnActor<APickupable>(DropClass, SpawnLoc, SpawnRot, SpawnParams))
					{
						Dropped->InitializeDroppedPickup(Slot.ItemData, Slot.Quantity);
						UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Death Drop Item: Player='%s', Slot=%d, Item='%s', Type=%d, Qty=%d, Class='%s', Loc=%s"),
							*PlayerLabel, SlotIdx, *Slot.ItemData->GetName(), static_cast<int32>(Slot.ItemData->ItemType),
							Slot.Quantity, *GetNameSafe(DropClass.Get()), *SpawnLoc.ToString());
					}
				}

				InventoryComponent->DeductFromSlot(SlotIdx, Slot.Quantity);
			}
		}

		InventoryComponent->ClearInventory();
	}

	if (AHuntOrDiePlayerState* HDPS = GetPlayerState<AHuntOrDiePlayerState>())
	{
		HDPS->SaveWeaponsForRespawn(PreservedWeapons);
	}

	if (UWorld* World = GetWorld())
	{
		if (AHuntOrDieGameMode* GM = World->GetAuthGameMode<AHuntOrDieGameMode>())
		{
			GM->NotifyPlayerDied(GetController());
		}
	}
}

void AHuntOrDieCharacter::StartAim()
{
	if (bHasSpearEquipped)
	{
		if (bIsThrowingSpear || bIsAimingSpear)
		{
			return;
		}

		bIsAimingSpear = true;
		OnSpearAimStateChanged.Broadcast(true);
		OnBP_SpearAimChanged(true);
		UpdateSpearAimMontagePlayback(true);
		if (!HasAuthority())
		{
			ServerSetAimingSpear(true);
		}
		return;
	}

	if (bHasSwordEquipped && !bIsAttackingSword && !bIsStunned && !bIsBlockingSword)
	{
		bIsBlockingSword = true;
		UpdateSwordBlockMontagePlayback(true);
		if (!HasAuthority())
		{
			ServerSetBlockingSword(true);
		}
	}
}

void AHuntOrDieCharacter::StopAim()
{
	if (bIsAimingSpear)
	{
		bIsAimingSpear = false;
		OnSpearAimStateChanged.Broadcast(false);
		OnBP_SpearAimChanged(false);
		UpdateSpearAimMontagePlayback(false);
		if (!HasAuthority())
		{
			ServerSetAimingSpear(false);
		}
	}

	if (bIsBlockingSword)
	{
		bIsBlockingSword = false;
		UpdateSwordBlockMontagePlayback(false);
		if (!HasAuthority())
		{
			ServerSetBlockingSword(false);
		}
	}
}

void AHuntOrDieCharacter::ServerSetAimingSpear_Implementation(bool bNewAiming)
{
	const bool bTargetAiming = bNewAiming && bHasSpearEquipped && !bIsThrowingSpear;
	if (bIsAimingSpear != bTargetAiming)
	{
		bIsAimingSpear = bTargetAiming;
		OnSpearAimStateChanged.Broadcast(bIsAimingSpear);
		OnBP_SpearAimChanged(bIsAimingSpear);
		UpdateSpearAimMontagePlayback(bIsAimingSpear);
	}
}

void AHuntOrDieCharacter::OnRep_IsAimingSpear()
{
	OnSpearAimStateChanged.Broadcast(bIsAimingSpear);
	OnBP_SpearAimChanged(bIsAimingSpear);
	UpdateSpearAimMontagePlayback(bIsAimingSpear);
}

void AHuntOrDieCharacter::UpdateSpearAimMontagePlayback(bool bShouldPlay)
{
	if (SpearAimMontage == nullptr || GetMesh() == nullptr)
	{
		return;
	}

	if (UAnimInstance* AnimInst = GetMesh()->GetAnimInstance())
	{
		if (bShouldPlay)
		{
			if (!AnimInst->Montage_IsPlaying(SpearAimMontage))
			{
				AnimInst->Montage_Play(SpearAimMontage, 1.0f);
			}
		}
		else if (AnimInst->Montage_IsPlaying(SpearAimMontage))
		{
			AnimInst->Montage_Stop(0.15f, SpearAimMontage);
		}
	}
}

void AHuntOrDieCharacter::DoAttack()
{
	if (IsAirborne())
	{
		return;
	}

	if (bHasSpearEquipped)
	{
		if (bIsThrowingSpear)
		{
			return;
		}

		FVector AimOrigin = GetActorLocation();
		FVector AimDirection = GetActorForwardVector();
		if (FirstPersonCameraComponent != nullptr)
		{
			AimOrigin = FirstPersonCameraComponent->GetComponentLocation();
			AimDirection = FirstPersonCameraComponent->GetForwardVector();
		}
		else
		{
			FRotator EyesRot;
			GetActorEyesViewPoint(AimOrigin, EyesRot);
			AimDirection = EyesRot.Vector();
		}

		ServerStartSpearThrow(AimOrigin, AimDirection);
		return;
	}

	if (bHasSwordEquipped && !bIsStunned && !bIsBlockingSword)
	{
		ServerStartSwordAttack();
	}
}

void AHuntOrDieCharacter::ServerStartSpearThrow_Implementation(FVector_NetQuantize AimOrigin, FVector_NetQuantizeNormal AimDirection)
{
	if (!HasAuthority() || !bHasSpearEquipped || bIsThrowingSpear || IsAirborne() || !IsValid(Cast<ASpear>(CurrentHeldActor)))
	{
		return;
	}

	const bool bWasAiming = bIsAimingSpear;
	bIsThrowingSpear = true;
	bIsAimingSpear = false;
	bThrowReleasedThisSwing = false;
	if (bWasAiming)
	{
		OnSpearAimStateChanged.Broadcast(false);
		OnBP_SpearAimChanged(false);
		UpdateSpearAimMontagePlayback(false);
	}

	// Sanity-check client aim origin against server character location
	const FVector ClientOrigin(AimOrigin);
	if (FVector::DistSquared(ClientOrigin, GetActorLocation()) > FMath::Square(300.f))
	{
		FRotator EyesRot;
		GetActorEyesViewPoint(PendingThrowAimOrigin, EyesRot);
		PendingThrowAimDir = EyesRot.Vector().GetSafeNormal();
	}
	else
	{
		PendingThrowAimOrigin = ClientOrigin;
		PendingThrowAimDir = FVector(AimDirection).GetSafeNormal();
	}

	if (PendingThrowAimDir.IsNearlyZero())
	{
		PendingThrowAimDir = GetBaseAimRotation().Vector().GetSafeNormal();
	}

	MulticastPlaySpearThrowMontage();

	if (UWorld* World = GetWorld())
	{
		const float MontageLen = (SpearThrowMontage != nullptr) ? SpearThrowMontage->GetPlayLength() : 0.67f;
		World->GetTimerManager().SetTimer(
			SpearThrowFinishTimerHandle,
			this,
			&AHuntOrDieCharacter::FinishSpearThrowServer,
			FMath::Max(0.15f, MontageLen),
			false
		);
	}
}

void AHuntOrDieCharacter::MulticastPlaySpearThrowMontage_Implementation()
{
	OnSpearThrowTriggered.Broadcast();
	OnBP_SpearThrow();

	if (SpearThrowMontage != nullptr && GetMesh() != nullptr)
	{
		if (UAnimInstance* AnimInst = GetMesh()->GetAnimInstance())
		{
			AnimInst->Montage_Play(SpearThrowMontage, 1.0f);
		}
	}
}

void AHuntOrDieCharacter::ExecuteSpearThrowRelease()
{
	if (!HasAuthority() || !bHasSpearEquipped || bThrowReleasedThisSwing)
	{
		return;
	}

	bThrowReleasedThisSwing = true;

	UWorld* World = GetWorld();
	if (World == nullptr)
	{
		return;
	}

	const FVector TraceEnd = PendingThrowAimOrigin + PendingThrowAimDir * SpearThrowTraceDistance;
	FHitResult HitResult;
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(SpearAimTrace), false, this);
	if (CurrentHeldActor != nullptr)
	{
		QueryParams.AddIgnoredActor(CurrentHeldActor);
	}

	FVector TargetPoint = TraceEnd;
	if (World->LineTraceSingleByChannel(HitResult, PendingThrowAimOrigin, TraceEnd, ECC_Visibility, QueryParams))
	{
		TargetPoint = HitResult.ImpactPoint;
	}

	FVector SpawnLocation = PendingThrowAimOrigin + PendingThrowAimDir * 60.f;
	if (GetMesh() != nullptr && CurrentHeldItemData != nullptr && !CurrentHeldItemData->AttachSocketName.IsNone() && GetMesh()->DoesSocketExist(CurrentHeldItemData->AttachSocketName))
	{
		SpawnLocation = GetMesh()->GetSocketLocation(CurrentHeldItemData->AttachSocketName);
	}

	const FVector LaunchDir = (TargetPoint - SpawnLocation).GetSafeNormal();
	const FRotator SpawnRotation = LaunchDir.Rotation();

	TSubclassOf<AActor> SpearClass = (CurrentHeldItemData != nullptr && CurrentHeldItemData->HeldActorClass != nullptr)
		? CurrentHeldItemData->HeldActorClass
		: TSubclassOf<AActor>(ASpear::StaticClass());

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.Instigator = this;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	if (ASpear* LaunchedSpear = Cast<ASpear>(World->SpawnActor<AActor>(SpearClass, SpawnLocation, SpawnRotation, SpawnParams)))
	{
		LaunchedSpear->LaunchAsProjectile(LaunchDir, this);
	}

	// Consume the held spear from inventory (if not already deducted on equip) so switching slots won't return a phantom copy
	if (CurrentHeldItemData != nullptr && !CurrentHeldItemData->bDeductQuantityOnEquip && InventoryComponent != nullptr)
	{
		if (CurrentHeldSlotIndex != INDEX_NONE)
		{
			InventoryComponent->DeductFromSlot(CurrentHeldSlotIndex, 1);
		}
		else
		{
			InventoryComponent->RemoveItem(CurrentHeldItemData, 1);
		}
	}
	bCurrentHeldConsumed = true;
	bHasSpearEquipped = false;
	bIsAimingSpear = false;

	if (CurrentHeldActor != nullptr)
	{
		CurrentHeldActor->Destroy();
		CurrentHeldActor = nullptr;
	}

	if (ASword* EquippedSword = Cast<ASword>(CurrentHeldActor))
	{
		EquippedSword->MulticastSetSlashTrailActive(false);
	}
	CurrentHeldItemData = nullptr;
	CurrentHeldSlotIndex = INDEX_NONE;
}

void AHuntOrDieCharacter::FinishSpearThrowServer()
{
	if (!HasAuthority())
	{
		return;
	}

	if (!bThrowReleasedThisSwing && bHasSpearEquipped)
	{
		ExecuteSpearThrowRelease();
	}

	bIsThrowingSpear = false;
	bThrowReleasedThisSwing = false;
}

void AHuntOrDieCharacter::ServerSetBlockingSword_Implementation(bool bNewBlocking)
{
	const bool bTargetBlocking = bNewBlocking && bHasSwordEquipped && !bIsAttackingSword && !bIsStunned;
	if (bIsBlockingSword != bTargetBlocking)
	{
		bIsBlockingSword = bTargetBlocking;
		UpdateSwordBlockMontagePlayback(bIsBlockingSword);
	}
}

void AHuntOrDieCharacter::OnRep_IsBlockingSword()
{
	UpdateSwordBlockMontagePlayback(bIsBlockingSword);
}

void AHuntOrDieCharacter::UpdateSwordBlockMontagePlayback(bool bShouldPlay)
{
	if (SwordBlockMontage == nullptr || GetMesh() == nullptr)
	{
		return;
	}

	if (UAnimInstance* AnimInst = GetMesh()->GetAnimInstance())
	{
		if (bShouldPlay)
		{
			if (!AnimInst->Montage_IsPlaying(SwordBlockMontage))
			{
				AnimInst->Montage_Play(SwordBlockMontage, 1.0f);
			}
		}
		else if (AnimInst->Montage_IsPlaying(SwordBlockMontage))
		{
			AnimInst->Montage_Stop(0.15f, SwordBlockMontage);
		}
	}
}

void AHuntOrDieCharacter::ServerStartSwordAttack_Implementation()
{
	if (!HasAuthority() || !bHasSwordEquipped || bIsStunned || bIsBlockingSword || IsAirborne())
	{
		return;
	}

	if (bIsAttackingSword)
	{
		if (SwordComboStep == 1)
		{
			bQueuedNextSwordCombo = true;
		}
		return;
	}

	const int32 NextStep = (SwordComboStep == 1 && bSwordComboWindowOpen) ? 2 : 1;
	PlaySwordAttackStepServer(NextStep);
}

void AHuntOrDieCharacter::PlaySwordAttackStepServer(int32 Step)
{
	if (!HasAuthority() || !bHasSwordEquipped || bIsStunned)
	{
		return;
	}

	ClearSwordTimersServer();

	bIsAttackingSword = true;
	SwordComboStep = Step;
	bQueuedNextSwordCombo = false;
	bSwordComboWindowOpen = false;

	ASword* EquippedSword = Cast<ASword>(CurrentHeldActor);
	UAnimMontage* MontageToPlay = (Step == 2) ? SwordAttack2Montage : SwordAttack1Montage;
	if (MontageToPlay != nullptr)
	{
		MulticastPlaySwordMontage(MontageToPlay, 1.25f);
	}
	if (EquippedSword != nullptr)
	{
		EquippedSword->MulticastSetSlashTrailActive(true);
	}

	const float ChainTime = (EquippedSword != nullptr) ? EquippedSword->GetAttackCooldown() : SwordComboChainTime;

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			SwordHitTimerHandle,
			this,
			&AHuntOrDieCharacter::ExecuteSwordHitCheckServer,
			FMath::Max(0.05f, SwordHitDelay),
			false
		);

		World->GetTimerManager().SetTimer(
			SwordComboChainTimerHandle,
			this,
			&AHuntOrDieCharacter::HandleSwordComboChainPointServer,
			FMath::Max(0.15f, ChainTime),
			false
		);
	}
}

void AHuntOrDieCharacter::MulticastPlaySwordMontage_Implementation(UAnimMontage* MontageToPlay, float PlayRate)
{
	if (MontageToPlay == nullptr || GetMesh() == nullptr)
	{
		return;
	}

	if (UAnimInstance* AnimInst = GetMesh()->GetAnimInstance())
	{
		AnimInst->Montage_Play(MontageToPlay, PlayRate);
	}
}

void AHuntOrDieCharacter::ExecuteSwordHitCheckServer()
{
	if (!HasAuthority() || !bHasSwordEquipped || !bIsAttackingSword || bIsStunned)
	{
		return;
	}

	UWorld* World = GetWorld();
	const ASword* EquippedSword = Cast<ASword>(CurrentHeldActor);
	if (World == nullptr || EquippedSword == nullptr)
	{
		return;
	}

	FVector TraceStart = GetActorLocation();
	FVector TraceDir = GetBaseAimRotation().Vector();
	if (FirstPersonCameraComponent != nullptr)
	{
		TraceStart = FirstPersonCameraComponent->GetComponentLocation();
		TraceDir = FirstPersonCameraComponent->GetForwardVector();
	}

	const FVector TraceEnd = TraceStart + TraceDir * EquippedSword->GetAttackRange();
	FHitResult HitResult;
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(SwordMeleeSweep), false, this);
	if (CurrentHeldActor != nullptr)
	{
		QueryParams.AddIgnoredActor(CurrentHeldActor);
	}

	const bool bHit = World->SweepSingleByChannel(
		HitResult,
		TraceStart,
		TraceEnd,
		FQuat::Identity,
		ECC_Pawn,
		FCollisionShape::MakeSphere(EquippedSword->GetAttackRadius()),
		QueryParams
	);

	if (!bHit)
	{
		return;
	}

	if (AAnimalCharacterBase* TargetAnimal = Cast<AAnimalCharacterBase>(HitResult.GetActor()))
	{
		const float StrikeDamage = (SwordComboStep == 2) ? EquippedSword->GetCombo2Damage() : EquippedSword->GetCombo1Damage();
		UGameplayStatics::ApplyDamage(TargetAnimal, StrikeDamage, GetController(), this, nullptr);
		return;
	}

	if (AHuntOrDieCharacter* TargetChar = Cast<AHuntOrDieCharacter>(HitResult.GetActor()))
	{
		const FVector ToAttacker = (GetActorLocation() - TargetChar->GetActorLocation()).GetSafeNormal2D();
		float TargetBlockAngle = 120.f;
		if (const ASword* TargetSword = Cast<ASword>(TargetChar->CurrentHeldActor))
		{
			TargetBlockAngle = TargetSword->GetBlockAngle();
		}
		const float MinBlockDot = FMath::Cos(FMath::DegreesToRadians(FMath::Clamp(TargetBlockAngle, 10.f, 360.f) * 0.5f));
		const bool bFacingAttacker = FVector::DotProduct(TargetChar->GetActorForwardVector().GetSafeNormal2D(), ToAttacker) >= MinBlockDot;

		if (TargetChar->IsBlockingSword() && bFacingAttacker)
		{
			// Attack was blocked: stagger/stun the attacker (capped at Min(MontageLength, MaxStunDuration))
			ClearSwordTimersServer();
			bIsAttackingSword = false;
			bIsStunned = true;
			SwordComboStep = 0;
			bQueuedNextSwordCombo = false;
			bSwordComboWindowOpen = false;

			if (ASword* AttackerSword = Cast<ASword>(CurrentHeldActor))
			{
				AttackerSword->MulticastSetSlashTrailActive(false);
			}
			if (ASword* DefenderSword = Cast<ASword>(TargetChar->CurrentHeldActor))
			{
				DefenderSword->MulticastPlayBlockImpactVFX();
			}

			if (SwordStunMontage != nullptr)
			{
				MulticastPlaySwordMontage(SwordStunMontage, 1.0f);
			}

			const float StunMontageLen = (SwordStunMontage != nullptr) ? SwordStunMontage->GetPlayLength() : 1.0f;
			const float ClampedStunDuration = FMath::Min(StunMontageLen, EquippedSword->GetMaxStunDuration());

			World->GetTimerManager().SetTimer(
				SwordStunTimerHandle,
				this,
				&AHuntOrDieCharacter::ClearSwordStunServer,
				FMath::Max(0.1f, ClampedStunDuration),
				false
			);
			return;
		}

		if (UPlayerCombatComponent* TargetCombat = TargetChar->FindComponentByClass<UPlayerCombatComponent>())
		{
			const float StrikeDamage = (SwordComboStep == 2) ? EquippedSword->GetCombo2Damage() : EquippedSword->GetCombo1Damage();
			TargetCombat->ReceiveDamage(StrikeDamage);
		}
	}
}

void AHuntOrDieCharacter::HandleSwordComboChainPointServer()
{
	if (!HasAuthority())
	{
		return;
	}

	if (ASword* EquippedSword = Cast<ASword>(CurrentHeldActor))
	{
		EquippedSword->MulticastSetSlashTrailActive(false);
	}

	if (SwordComboStep == 1 && bQueuedNextSwordCombo && bHasSwordEquipped && !bIsStunned)
	{
		PlaySwordAttackStepServer(2);
		return;
	}

	bIsAttackingSword = false;

	if (SwordComboStep == 1 && bHasSwordEquipped && !bIsStunned)
	{
		bSwordComboWindowOpen = true;
		const ASword* EquippedSword = Cast<ASword>(CurrentHeldActor);
		const float WindowTime = (EquippedSword != nullptr) ? EquippedSword->GetComboWindowTime() : SwordComboResetDelay;
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimer(
				SwordComboResetTimerHandle,
				this,
				&AHuntOrDieCharacter::ResetSwordComboServer,
				FMath::Max(0.1f, WindowTime),
				false
			);
		}
	}
	else
	{
		ResetSwordComboServer();
	}
}

void AHuntOrDieCharacter::ResetSwordComboServer()
{
	SwordComboStep = 0;
	bQueuedNextSwordCombo = false;
	bSwordComboWindowOpen = false;
	bIsAttackingSword = false;
}

void AHuntOrDieCharacter::ClearSwordStunServer()
{
	bIsStunned = false;
}

void AHuntOrDieCharacter::ClearSwordTimersServer()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(SwordHitTimerHandle);
		World->GetTimerManager().ClearTimer(SwordComboChainTimerHandle);
		World->GetTimerManager().ClearTimer(SwordComboResetTimerHandle);
		World->GetTimerManager().ClearTimer(SwordStunTimerHandle);
	}
}

EHuntOrDieTeam AHuntOrDieCharacter::GetTeam() const
{
	if (const AHuntOrDiePlayerState* HDPS = GetPlayerState<AHuntOrDiePlayerState>())
	{
		return HDPS->GetTeam();
	}
	return EHuntOrDieTeam::None;
}

bool AHuntOrDieCharacter::IsFriendlyTo(const AHuntOrDieCharacter* OtherCharacter) const
{
	if (OtherCharacter == nullptr)
	{
		return false;
	}

	const EHuntOrDieTeam MyTeam = GetTeam();
	return MyTeam != EHuntOrDieTeam::None && MyTeam == OtherCharacter->GetTeam();
}

bool AHuntOrDieCharacter::IsOverlappingWrongTeamBasket() const
{
	return IsValid(OverlappingDeliveryBasket) && !OverlappingDeliveryBasket->IsSameTeam(this);
}

void AHuntOrDieCharacter::ClientNotifyWrongBasket_Implementation(const FText& FeedbackMessage)
{
	NotifyWrongBasketLocal(FeedbackMessage);
}

void AHuntOrDieCharacter::NotifyWrongBasketLocal(const FText& FeedbackMessage)
{
	OnWrongTeamBasketFeedback.Broadcast(FeedbackMessage);

	if (IsLocallyControlled() && GEngine != nullptr)
	{
		GEngine->AddOnScreenDebugMessage(
			static_cast<uint64>(GetUniqueID()) + 9901ULL,
			2.5f,
			FColor::Red,
			FeedbackMessage.ToString()
		);
	}
}

bool AHuntOrDieCharacter::IsAirborne() const
{
	return GetCharacterMovement() != nullptr && GetCharacterMovement()->IsFalling();
}

UPlayerAttribute* AHuntOrDieCharacter::ResolvePlayerAttribute()
{
	if (PlayerAttribute == nullptr)
	{
		PlayerAttribute = FindComponentByClass<UPlayerAttribute>();
	}
	if (PlayerAttribute == nullptr && HasAuthority())
	{
		PlayerAttribute = NewObject<UPlayerAttribute>(this, TEXT("PlayerAttribute_Runtime"));
		if (PlayerAttribute != nullptr)
		{
			PlayerAttribute->RegisterComponent();
			UE_LOG(LogHuntOrDie, Warning, TEXT("Created runtime UPlayerAttribute fallback on '%s'."), *GetNameSafe(this));
		}
	}
	return PlayerAttribute;
}

void AHuntOrDieCharacter::SetOverlappingDeliveryBasket(ASausageDeliveryBasket* NewBasket)
{
	if (OverlappingDeliveryBasket == NewBasket)
	{
		return;
	}

	OverlappingDeliveryBasket = NewBasket;
	OnDeliveryBasketOverlapChanged.Broadcast(OverlappingDeliveryBasket);
}

bool AHuntOrDieCharacter::HasSausageSelected() const
{
	if (CurrentHeldActor != nullptr && CurrentHeldActor->IsA<ASausage>())
	{
		return true;
	}

	if (CurrentHeldItemData != nullptr)
	{
		if (CurrentHeldItemData->ItemID == FName(TEXT("Sausage")) || CurrentHeldItemData->ItemType == EItemType::Processed)
		{
			return true;
		}
	}

	if (InventoryComponent != nullptr && ActiveHotbarSlotIndex != INDEX_NONE)
	{
		const TArray<FInventorySlot>& Slots = InventoryComponent->GetSlots();
		if (Slots.IsValidIndex(ActiveHotbarSlotIndex) && !Slots[ActiveHotbarSlotIndex].IsEmpty())
		{
			const UItemDataAsset* SlotItem = Slots[ActiveHotbarSlotIndex].ItemData;
			if (SlotItem != nullptr && (SlotItem->ItemID == FName(TEXT("Sausage")) || SlotItem->ItemType == EItemType::Processed))
			{
				return true;
			}
		}
	}

	return false;
}

void AHuntOrDieCharacter::ServerDeliverSausage_Implementation(ASausageDeliveryBasket* Basket)
{
	if (IsValid(Basket))
	{
		Basket->TryDeliverSausageServer(this);
	}
}

int32 AHuntOrDieCharacter::ConsumeSelectedSausageForDelivery(const ASausageDeliveryBasket* Basket)
{
	if (!HasAuthority() || Basket == nullptr)
	{
		return 0;
	}

	// Case 1: Held sausage was already deducted from its slot on equip
	if (CurrentHeldItemData != nullptr && CurrentHeldItemData->bDeductQuantityOnEquip && !bCurrentHeldConsumed && Basket->IsSausageItemData(CurrentHeldItemData))
	{
		bCurrentHeldConsumed = true;
		if (CurrentHeldActor != nullptr)
		{
			if (AEquipItem* EquipItem = Cast<AEquipItem>(CurrentHeldActor))
			{
				EquipItem->Unequip(true);
			}
			CurrentHeldActor->Destroy();
			CurrentHeldActor = nullptr;
		}
		if (ASword* EquippedSword = Cast<ASword>(CurrentHeldActor))
	{
		EquippedSword->MulticastSetSlashTrailActive(false);
	}
	CurrentHeldItemData = nullptr;
		CurrentHeldSlotIndex = INDEX_NONE;
		return 1;
	}

	// Case 2: Deduct 1 from the active hotbar slot if it holds sausage
	if (InventoryComponent != nullptr && ActiveHotbarSlotIndex != INDEX_NONE)
	{
		const TArray<FInventorySlot>& Slots = InventoryComponent->GetSlots();
		if (Slots.IsValidIndex(ActiveHotbarSlotIndex) && !Slots[ActiveHotbarSlotIndex].IsEmpty())
		{
			const UItemDataAsset* SlotItem = Slots[ActiveHotbarSlotIndex].ItemData;
			if (Basket->IsSausageItemData(SlotItem) && InventoryComponent->DeductFromSlot(ActiveHotbarSlotIndex, 1))
			{
				if (Slots[ActiveHotbarSlotIndex].IsEmpty() && CurrentHeldActor != nullptr)
				{
					if (AEquipItem* EquipItem = Cast<AEquipItem>(CurrentHeldActor))
					{
						EquipItem->Unequip(true);
					}
					CurrentHeldActor->Destroy();
					CurrentHeldActor = nullptr;
					if (ASword* EquippedSword = Cast<ASword>(CurrentHeldActor))
	{
		EquippedSword->MulticastSetSlashTrailActive(false);
	}
	CurrentHeldItemData = nullptr;
					CurrentHeldSlotIndex = INDEX_NONE;
					bCurrentHeldConsumed = false;
				}
				return 1;
			}
		}
	}

	return 0;
}
