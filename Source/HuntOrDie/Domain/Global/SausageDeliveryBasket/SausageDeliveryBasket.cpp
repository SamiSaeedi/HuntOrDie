#include "SausageDeliveryBasket.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Domain/ItemManage/ItemData/Data/ItemDataAsset.h"
#include "Domain/Team/HuntOrDieGameState.h"
#include "Domain/Team/HuntOrDiePlayerState.h"
#include "Engine/World.h"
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
	DOREPLIFETIME(ASausageDeliveryBasket, BasketTeam);
}

bool ASausageDeliveryBasket::IsSameTeam(const AHuntOrDieCharacter* Character) const
{
	if (Character == nullptr)
	{
		return false;
	}

	if (BasketTeam == EHuntOrDieTeam::None)
	{
		return true;
	}

	return Character->GetTeam() == BasketTeam;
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

	if (!IsSameTeam(Character))
	{
		UE_LOG(LogHuntOrDie, Warning, TEXT("[HOD-TRACE] SausageDelivery REJECTED: Basket='%s' (BasketTeam=%d) vs Player='%s' (PlayerTeam=%d)"),
			*GetName(), static_cast<int32>(BasketTeam), *Character->GetName(), static_cast<int32>(Character->GetTeam()));
		Character->ClientNotifyWrongBasket(WrongTeamMessage);
		return 0;
	}

	if (!IsCharacterInRange(Character))
	{
		return 0;
	}

	const int32 DeliveredAmount = Character->ConsumeSelectedSausageForDelivery(this);
	if (DeliveredAmount <= 0)
	{
		UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] SausageDelivery SKIPPED (no sausage selected): Player='%s' at Basket='%s'"),
			*Character->GetName(), *GetName());
		return 0;
	}

	DeliveredSausageCount += DeliveredAmount;
	OnRep_DeliveredSausageCount();
	ForceNetUpdate();

	int32 OldPlayerSausages = 0;
	int32 NewPlayerSausages = 0;
	if (AHuntOrDiePlayerState* HDPS = Character->GetPlayerState<AHuntOrDiePlayerState>())
	{
		OldPlayerSausages = HDPS->GetDeliveredSausages();
		HDPS->AddDeliveredSausagesServer(DeliveredAmount);
		NewPlayerSausages = HDPS->GetDeliveredSausages();
	}

	int32 TeamAScoreNow = 0;
	int32 TeamBScoreNow = 0;
	if (UWorld* World = GetWorld())
	{
		if (AHuntOrDieGameState* HDGS = World->GetGameState<AHuntOrDieGameState>())
		{
			HDGS->AddTeamScoreServer(BasketTeam, DeliveredAmount);
			TeamAScoreNow = HDGS->GetTeamScore(EHuntOrDieTeam::TeamA);
			TeamBScoreNow = HDGS->GetTeamScore(EHuntOrDieTeam::TeamB);
		}
	}

	UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] SausageDelivery ACCEPTED: Basket='%s' (Team=%d), Player='%s' (Team=%d), PlayerSausages %d->%d, TeamAScore=%d, TeamBScore=%d"),
		*GetName(), static_cast<int32>(BasketTeam), *Character->GetName(), static_cast<int32>(Character->GetTeam()),
		OldPlayerSausages, NewPlayerSausages, TeamAScoreNow, TeamBScoreNow);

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

		if (Character->IsLocallyControlled() && !IsSameTeam(Character))
		{
			Character->NotifyWrongBasketLocal(WrongTeamMessage);
		}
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
