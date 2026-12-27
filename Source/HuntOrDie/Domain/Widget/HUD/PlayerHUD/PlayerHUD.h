#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "PlayerHUD.generated.h"

class UUserWidget;

UCLASS()
class HUNTORDIE_API APlayerHUD : public AHUD
{
	GENERATED_BODY()

public:
	APlayerHUD();

protected:
	virtual void BeginPlay() override;

	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UUserWidget> InGameWidgetClass;

	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UUserWidget> AmmoHUDWidgetClass;

	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UUserWidget> SausageDeliveryHUDWidgetClass;

	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> InGameWidget;

	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> AmmoHUDWidget;

	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> SausageDeliveryHUDWidget;
};
