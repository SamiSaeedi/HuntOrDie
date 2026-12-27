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

	static ConstructorHelpers::FClassFinder<UUserWidget> AmmoHUDWidgetFinder(TEXT("/Game/Domain/Widgets/Widget/WBP_AmmoHUD.WBP_AmmoHUD_C"));
	if (AmmoHUDWidgetFinder.Succeeded())
	{
		AmmoHUDWidgetClass = AmmoHUDWidgetFinder.Class;
	}

	static ConstructorHelpers::FClassFinder<UUserWidget> SausageDeliveryHUDWidgetFinder(TEXT("/Game/Domain/Widgets/Widget/WBP_SausageDeliveryHUD.WBP_SausageDeliveryHUD_C"));
	if (SausageDeliveryHUDWidgetFinder.Succeeded())
	{
		SausageDeliveryHUDWidgetClass = SausageDeliveryHUDWidgetFinder.Class;
	}
}

void APlayerHUD::BeginPlay()
{
	Super::BeginPlay();

	if (APlayerController* OwningPlayerController = GetOwningPlayerController())
	{
		if (!IsValid(InGameWidget) && InGameWidgetClass)
		{
			InGameWidget = CreateWidget<UUserWidget>(OwningPlayerController, InGameWidgetClass);
			if (InGameWidget)
			{
				InGameWidget->AddToViewport();
			}
		}

		if (!IsValid(AmmoHUDWidget) && AmmoHUDWidgetClass)
		{
			AmmoHUDWidget = CreateWidget<UUserWidget>(OwningPlayerController, AmmoHUDWidgetClass);
			if (AmmoHUDWidget)
			{
				AmmoHUDWidget->AddToViewport();
			}
		}

		if (!IsValid(SausageDeliveryHUDWidget) && SausageDeliveryHUDWidgetClass)
		{
			SausageDeliveryHUDWidget = CreateWidget<UUserWidget>(OwningPlayerController, SausageDeliveryHUDWidgetClass);
			if (SausageDeliveryHUDWidget)
			{
				SausageDeliveryHUDWidget->AddToViewport();
			}
		}
	}
}
