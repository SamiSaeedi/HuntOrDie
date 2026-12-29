#pragma once

#include "CoreMinimal.h"
#include "Domain/Global/Animal/PassiveAnimalCharacter.h"
#include "Fox.generated.h"

/** Small passive animal: 15 HP (1 hit), drops 1 meat. */
UCLASS(Blueprintable)
class HUNTORDIE_API AFox : public APassiveAnimalCharacter
{
	GENERATED_BODY()

public:
	AFox();
};
