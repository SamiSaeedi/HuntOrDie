#include "PlayerHUD.h"
#include "Blueprint/UserWidget.h"
#include "GameFramework/PlayerController.h"
#include "UObject/ConstructorHelpers.h"

APlayerHUD::APlayerHUD()
{
	static ConstructorHelpers::FClassFinder<UUserWidget> InGameWidgetFinder(TEXT("/Game/Domain/Widgets/Widget/WBP_InGame.WBP_InGame_C"));
	if (InGameWidgetFinder.Succeeded())
	{
		InGameWidgetClass = InGameWidgetFinder.Class;
	}
}

void APlayerHUD::BeginPlay()
{
	Super::BeginPlay();

	if (IsValid(InGameWidget) || !InGameWidgetClass)
	{
		return;
	}

	if (APlayerController* OwningPlayerController = GetOwningPlayerController())
	{
		InGameWidget = CreateWidget<UUserWidget>(OwningPlayerController, InGameWidgetClass);
		if (InGameWidget)
		{
			InGameWidget->AddToViewport();
		}
	}
}
