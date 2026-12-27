// Copyright Epic Games, Inc. All Rights Reserved.

#include "HuntOrDieGameMode.h"
#include "Domain/Widget/HUD/PlayerHUD/PlayerHUD.h"

AHuntOrDieGameMode::AHuntOrDieGameMode()
{
	HUDClass = APlayerHUD::StaticClass();
}
