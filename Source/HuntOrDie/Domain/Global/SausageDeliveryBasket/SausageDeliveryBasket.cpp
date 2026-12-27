#include "SausageDeliveryBasket.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Domain/ItemManage/ItemData/Data/ItemDataAsset.h"
#include "HuntOrDie.h"
#include "HuntOrDieCharacter.h"
#include "Net/UnrealNetwork.h"

ASausageDeliveryBasket::ASausageDeliveryBasket()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bAlwaysRelevant = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	BasketMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BasketMesh"));
	BasketMesh->SetupAttachment(Root);

	InteractionTrigger = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractionTrigger"));
	InteractionTrigger->SetupAttachment(Root);
	InteractionTrigger->SetBoxExtent(FVector(120.f, 120.f, 100.f));
	InteractionTrigger->SetRelativeLocation(FVector(0.f, 0.f, 60.f));
	InteractionTrigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionTrigger->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractionTrigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	InteractionTrigger->SetGenerateOverlapEvents(true);
}

void ASausageDeliveryBasket::BeginPlay()
{
	Super::BeginPlay();

	if (InteractionTrigger != nullptr)
	{
		InteractionTrigger->OnComponentBeginOverlap.AddDynamic(this, &ASausageDeliveryBasket::OnTriggerBeginOverlap);
		InteractionTrigger->OnComponentEndOverlap.AddDynamic(this, &ASausageDeliveryBasket::OnTriggerEndOverlap);
	}
}

void ASausageDeliveryBasket::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ASausageDeliveryBasket, DeliveredSausageCount);
}

bool ASausageDeliveryBasket::IsSausageItemData(const UItemDataAsset* ItemData) const
{
	if (ItemData == nullptr)
	{
		return false;
	}

	if (SausageItemData != nullptr)
	{
		return ItemData == SausageItemData;
	}

	return (!SausageItemID.IsNone() && ItemData->ItemID == SausageItemID)
		|| ItemData->ItemType == EItemType::Processed;
}

bool ASausageDeliveryBasket::IsCharacterInRange(const AHuntOrDieCharacter* Character) const
{
	if (Character == nullptr || InteractionTrigger == nullptr)
	{
		return false;
	}

	return InteractionTrigger->IsOverlappingActor(Character);
}

int32 ASausageDeliveryBasket::TryDeliverSausageServer(AHuntOrDieCharacter* Character)
{
	if (!HasAuthority() || Character == nullptr)
	{
		return 0;
	}

	if (!IsCharacterInRange(Character))
	{
		return 0;
	}

	const int32 DeliveredAmount = Character->ConsumeSelectedSausageForDelivery(this);
	if (DeliveredAmount <= 0)
	{
		return 0;
	}

	DeliveredSausageCount += DeliveredAmount;
	OnRep_DeliveredSausageCount();
	ForceNetUpdate();

	UE_LOG(LogHuntOrDie, Log, TEXT("SausageDeliveryBasket '%s' received %d sausage(s) from '%s'. Total=%d"),
		*GetName(), DeliveredAmount, *Character->GetName(), DeliveredSausageCount);

	return DeliveredAmount;
}

void ASausageDeliveryBasket::OnRep_DeliveredSausageCount()
{
	OnDeliveredCountChanged.Broadcast(DeliveredSausageCount);
}

void ASausageDeliveryBasket::OnTriggerBeginOverlap(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	if (AHuntOrDieCharacter* Character = Cast<AHuntOrDieCharacter>(OtherActor))
	{
		Character->SetOverlappingDeliveryBasket(this);
	}
}

void ASausageDeliveryBasket::OnTriggerEndOverlap(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex)
{
	if (AHuntOrDieCharacter* Character = Cast<AHuntOrDieCharacter>(OtherActor))
	{
		if (Character->GetOverlappingDeliveryBasket() == this)
		{
			Character->SetOverlappingDeliveryBasket(nullptr);
		}
	}
}
