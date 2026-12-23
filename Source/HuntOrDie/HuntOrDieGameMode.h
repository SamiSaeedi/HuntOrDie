// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "HuntOrDieGameMode.generated.h"

/**
 *  Simple GameMode for a first person game
 */
UCLASS(abstract)
class AHuntOrDieGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AHuntOrDieGameMode();
};



