#pragma once

#include "CoreMinimal.h"
#include "Domain/Global/Animal/PassiveAnimalCharacter.h"
#include "Boar.generated.h"

/** Large passive animal: 30 HP (2 hits), drops 2 pop-up meats. */
UCLASS(Blueprintable)
class HUNTORDIE_API ABoar : public APassiveAnimalCharacter
{
	GENERATED_BODY()

public:
	ABoar();
};
