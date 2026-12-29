#include "AnimalAIController.h"
#include "Domain/Global/Animal/AnimalCharacterBase.h"
#include "HuntOrDie.h"
#include "HuntOrDieCharacter.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISenseConfig_Sight.h"

AAnimalAIController::AAnimalAIController()
{
	SightPerception = CreateDefaultSubobject<UAIPerceptionComponent>(TEXT("SightPerception"));
	SetPerceptionComponent(*SightPerception);

	SightConfig = CreateDefaultSubobject<UAISenseConfig_Sight>(TEXT("SightConfig"));
	SightConfig->SightRadius = 1400.f;
	SightConfig->LoseSightRadius = 1800.f;
	SightConfig->PeripheralVisionAngleDegrees = 90.f;
	SightConfig->SetMaxAge(5.0f);
	SightConfig->DetectionByAffiliation.bDetectEnemies = true;
	SightConfig->DetectionByAffiliation.bDetectNeutrals = true;
	SightConfig->DetectionByAffiliation.bDetectFriendlies = true;

	SightPerception->ConfigureSense(*SightConfig);
	SightPerception->SetDominantSense(SightConfig->GetSenseImplementation());
}

void AAnimalAIController::BeginPlay()
{
	Super::BeginPlay();

	if (SightPerception != nullptr)
	{
		SightPerception->OnTargetPerceptionUpdated.AddUniqueDynamic(this, &AAnimalAIController::HandleTargetPerceptionUpdated);
	}
}

void AAnimalAIController::HandleTargetPerceptionUpdated(AActor* Actor, FAIStimulus Stimulus)
{
	if (!HasAuthority() || Actor == nullptr || !Stimulus.WasSuccessfullySensed())
	{
		return;
	}

	AHuntOrDieCharacter* Player = Cast<AHuntOrDieCharacter>(Actor);
	if (Player == nullptr)
	{
		return;
	}

	if (AAnimalCharacterBase* Animal = Cast<AAnimalCharacterBase>(GetPawn()))
	{
		if (Animal->GetAnimalState() != EAnimalState::Dead)
		{
			UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Animal Sight Detected: '%s' saw Player '%s'"),
				*GetNameSafe(Animal), *GetNameSafe(Player));
			Animal->OnPlayerSightedServer(Player);
		}
	}
}
