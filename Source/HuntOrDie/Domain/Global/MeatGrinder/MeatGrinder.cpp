#include "MeatGrinder.h"
#include "Components/ArrowComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Domain/ItemManage/ItemData/Data/ItemDataAsset.h"
#include "Domain/ItemManage/Items/RawMeat/RawMeat.h"
#include "Domain/ItemManage/PickupAble/Pickupable.h"
#include "Engine/World.h"
#include "HuntOrDie.h"
#include "Net/UnrealNetwork.h"

AMeatGrinder::AMeatGrinder()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	GrinderMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GrinderMesh"));
	GrinderMesh->SetupAttachment(Root);

	InputHopperCollision = CreateDefaultSubobject<UBoxComponent>(TEXT("InputHopperCollision"));
	InputHopperCollision->SetupAttachment(Root);
	InputHopperCollision->SetBoxExtent(FVector(35.f, 35.f, 25.f));
	InputHopperCollision->SetRelativeLocation(FVector(0.f, 0.f, 110.f));
	InputHopperCollision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InputHopperCollision->SetCollisionResponseToAllChannels(ECR_Ignore);
	InputHopperCollision->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Overlap);
	InputHopperCollision->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Overlap);
	InputHopperCollision->SetGenerateOverlapEvents(true);

	OutputSpawnPoint = CreateDefaultSubobject<UArrowComponent>(TEXT("OutputSpawnPoint"));
	OutputSpawnPoint->SetupAttachment(Root);
	OutputSpawnPoint->SetRelativeLocation(FVector(65.f, 0.f, 45.f));
}

void AMeatGrinder::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority() && InputHopperCollision != nullptr)
	{
		InputHopperCollision->OnComponentBeginOverlap.AddDynamic(this, &AMeatGrinder::OnHopperBeginOverlap);
	}
}

void AMeatGrinder::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AMeatGrinder, BufferedMeatCount);
}

void AMeatGrinder::OnHopperBeginOverlap(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	if (!HasAuthority() || OtherActor == nullptr || OtherActor == this || OtherActor->IsActorBeingDestroyed())
	{
		return;
	}

	APickupable* Pickup = Cast<APickupable>(OtherActor);
	if (!IsAcceptedRawMeat(Pickup))
	{
		return;
	}

	const int32 IncomingQuantity = FMath::Max(1, Pickup->GetQuantity());
	BufferedMeatCount += IncomingQuantity;

	UE_LOG(LogHuntOrDie, Log, TEXT("MeatGrinder '%s' accepted %d raw meat unit(s) from '%s'. BufferedMeatCount=%d"),
		*GetName(), IncomingQuantity, *Pickup->GetName(), BufferedMeatCount);

	Pickup->Destroy();
	ProcessBufferedMeatServer();
}

bool AMeatGrinder::IsAcceptedRawMeat(const APickupable* Pickup) const
{
	if (Pickup == nullptr || Pickup->IsEquipped())
	{
		return false;
	}

	if (RawMeatItemData != nullptr)
	{
		return Pickup->GetItemData() == RawMeatItemData;
	}

	return Pickup->IsA<ARawMeat>();
}

void AMeatGrinder::ProcessBufferedMeatServer()
{
	if (!HasAuthority() || SausagePickupClass == nullptr || GetWorld() == nullptr || OutputSpawnPoint == nullptr)
	{
		return;
	}

	const int32 BatchSize = FMath::Max(1, RequiredMeatCount);
	const int32 SpawnCount = FMath::Max(1, OutputSausageCount);

	while (BufferedMeatCount >= BatchSize)
	{
		BufferedMeatCount -= BatchSize;

		const FTransform BaseSpawnTransform = OutputSpawnPoint->GetComponentTransform();
		for (int32 Index = 0; Index < SpawnCount; ++Index)
		{
			FTransform SpawnTransform = BaseSpawnTransform;
			if (Index > 0)
			{
				SpawnTransform.AddToTranslation(FVector(0.f, Index * 20.f, Index * 10.f));
			}

			FActorSpawnParameters SpawnParams;
			SpawnParams.Owner = this;
			SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

			APickupable* SpawnedSausage = GetWorld()->SpawnActor<APickupable>(SausagePickupClass, SpawnTransform, SpawnParams);
			if (SpawnedSausage != nullptr)
			{
				UE_LOG(LogHuntOrDie, Log, TEXT("MeatGrinder '%s' spawned sausage '%s' at %s"),
					*GetName(), *SpawnedSausage->GetName(), *SpawnTransform.GetLocation().ToString());
			}
		}
	}
}
