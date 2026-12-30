#include "DeathRespawnWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

TSharedRef<SWidget> UDeathRespawnWidget::RebuildWidget()
{
	if (WidgetTree != nullptr && WidgetTree->RootWidget == nullptr)
	{
		UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("DeathRootCanvas"));
		WidgetTree->RootWidget = RootCanvas;

		UBorder* Backdrop = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("DeathBackdrop"));
		Backdrop->SetBrushColor(FLinearColor(0.02f, 0.0f, 0.0f, 0.65f));
		Backdrop->SetPadding(FMargin(48.f, 32.f));
		Backdrop->SetHorizontalAlignment(HAlign_Center);
		Backdrop->SetVerticalAlignment(VAlign_Center);
		if (UCanvasPanelSlot* FullSlot = RootCanvas->AddChildToCanvas(Backdrop))
		{
			FullSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
			FullSlot->SetOffsets(FMargin(0.f));
		}

		UVerticalBox* VBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("DeathVBox"));
		Backdrop->SetContent(VBox);

		TitleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("DeathTitleText"));
		TitleText->SetText(FText::FromString(TEXT("تو مردی!")));
		TitleText->SetJustification(ETextJustify::Center);
		{
			FSlateFontInfo TitleFont = TitleText->GetFont();
			TitleFont.Size = 44;
			TitleText->SetFont(TitleFont);
		}
		TitleText->SetColorAndOpacity(FSlateColor(FLinearColor(0.95f, 0.15f, 0.15f, 1.f)));
		if (UVerticalBoxSlot* TitleSlot = VBox->AddChildToVerticalBox(TitleText))
		{
			TitleSlot->SetHorizontalAlignment(HAlign_Center);
			TitleSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 18.f));
		}

		CountdownText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("DeathCountdownText"));
		CountdownText->SetText(FText::FromString(TEXT("3")));
		CountdownText->SetJustification(ETextJustify::Center);
		{
			FSlateFontInfo CountFont = CountdownText->GetFont();
			CountFont.Size = 56;
			CountdownText->SetFont(CountFont);
		}
		CountdownText->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		if (UVerticalBoxSlot* CountSlot = VBox->AddChildToVerticalBox(CountdownText))
		{
			CountSlot->SetHorizontalAlignment(HAlign_Center);
		}
	}

	return Super::RebuildWidget();
}

void UDeathRespawnWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (TitleText == nullptr)
	{
		TitleText = Cast<UTextBlock>(GetWidgetFromName(TEXT("DeathTitleText")));
	}
	if (CountdownText == nullptr)
	{
		CountdownText = Cast<UTextBlock>(GetWidgetFromName(TEXT("DeathCountdownText")));
	}
}

void UDeathRespawnWidget::ShowDeathCountdown(int32 SecondsRemaining)
{
	SetVisibility(ESlateVisibility::Visible);

	if (TitleText != nullptr)
	{
		TitleText->SetText(FText::FromString(TEXT("You Died!")));
		TitleText->SetColorAndOpacity(FSlateColor(FLinearColor(0.95f, 0.15f, 0.15f, 1.f)));
	}
	if (CountdownText != nullptr)
	{
		CountdownText->SetVisibility(ESlateVisibility::Visible);
		CountdownText->SetText(FText::AsNumber(FMath::Max(0, SecondsRemaining)));
	}
}

void UDeathRespawnWidget::ShowRespawnedMessage()
{
	SetVisibility(ESlateVisibility::Visible);

	if (TitleText != nullptr)
	{
		TitleText->SetText(FText::FromString(TEXT("You Respawned! Keep going!")));
		TitleText->SetColorAndOpacity(FSlateColor(FLinearColor(0.2f, 0.95f, 0.35f, 1.f)));
	}
	if (CountdownText != nullptr)
	{
		CountdownText->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UDeathRespawnWidget::HideDeathScreen()
{
	SetVisibility(ESlateVisibility::Collapsed);
}
