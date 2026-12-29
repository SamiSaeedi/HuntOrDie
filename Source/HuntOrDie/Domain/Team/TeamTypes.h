#pragma once

#include "CoreMinimal.h"
#include "TeamTypes.generated.h"

UENUM(BlueprintType)
enum class EHuntOrDieTeam : uint8
{
	None UMETA(DisplayName = "None"),
	TeamA UMETA(DisplayName = "Team A (Camp 1)"),
	TeamB UMETA(DisplayName = "Team B (Camp 2)")
};
