#include "TutorialWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/BackgroundBlur.h"
#include "Components/Border.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/SizeBoxSlot.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Domain/Widget/Menu/LanMenuWidget.h"
#include "Styling/SlateBrush.h"

namespace
{
	FSlateBrush MakeTutorialGlassBrush(const FLinearColor& Fill, const FLinearColor& Outline, float Radius, float Width = 1.5f)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.TintColor = FSlateColor(Fill);
		Brush.OutlineSettings.CornerRadii = FVector4(Radius, Radius, Radius, Radius);
		Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
		Brush.OutlineSettings.Color = FSlateColor(Outline);
		Brush.OutlineSettings.Width = Width;
		return Brush;
	}
}

UTutorialWidget::UTutorialWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	EnsureDefaultContent();
}

void UTutorialWidget::EnsureDefaultContent()
{
	if (RulesHeading.IsEmpty())
	{
		RulesHeading = FText::FromString(TEXT("Game Rules"));
	}

	if (RuleParagraphs.IsEmpty())
	{
		RuleParagraphs.Add(FText::FromString(TEXT("You will see a basket inside your area.")));
		RuleParagraphs.Add(FText::FromString(TEXT("Go out and hunt, then bring the meat to the center of the map and drop it into the machine that turns meat into Gooshtilan sausages.")));
		RuleParagraphs.Add(FText::FromString(TEXT("Watch out for wolves!")));
		RuleParagraphs.Add(FText::FromString(TEXT("If you spot your opponent, kill them before they kill you.")));
		RuleParagraphs.Add(FText::FromString(TEXT("The first player/team to deliver 5 sausages wins the match.")));
		RuleParagraphs.Add(FText::FromString(TEXT("During the match, drink Bluecow to recharge your Stamina (Energy) so you can sprint longer.")));
		RuleParagraphs.Add(FText::FromString(TEXT("When you take damage and your health drops, drink Slime before you die to restore your Health.")));
		RuleParagraphs.Add(FText::FromString(TEXT("You have two weapons: an Axe and a Spear. Use them to defend yourself, hunt animals, and take down your opponent.")));
		RuleParagraphs.Add(FText::FromString(TEXT("Survive and hunt.")));
	}

	if (ControlsHeading.IsEmpty())
	{
		ControlsHeading = FText::FromString(TEXT("Controls"));
	}

	if (ControlEntries.IsEmpty())
	{
		ControlEntries.Add({ FText::FromString(TEXT("W / A / S / D")), FText::FromString(TEXT("Move around")) });
		ControlEntries.Add({ FText::FromString(TEXT("Tab")), FText::FromString(TEXT("Open / Show Inventory (Radial Wheel)")) });
		ControlEntries.Add({ FText::FromString(TEXT("E")), FText::FromString(TEXT("Pick up items")) });
		ControlEntries.Add({ FText::FromString(TEXT("Q")), FText::FromString(TEXT("Drop Meat into the meat grinder / Drop Sausage into the basket")) });
		ControlEntries.Add({ FText::FromString(TEXT("Esc")), FText::FromString(TEXT("Pause the game")) });
	}
}

UTextBlock* UTutorialWidget::CreateTutorialText(const FText& Text, int32 FontSize, const FLinearColor& Color, ETextJustify::Type Justify)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Block->SetText(Text);
	Block->SetJustification(Justify);
	Block->SetColorAndOpacity(FSlateColor(Color));
	Block->SetAutoWrapText(true);
	FSlateFontInfo FontInfo = Block->GetFont();
	FontInfo.Size = FontSize;
	Block->SetFont(FontInfo);
	return Block;
}

TSharedRef<SWidget> UTutorialWidget::RebuildWidget()
{
	EnsureDefaultContent();

	if (WidgetTree != nullptr && WidgetTree->RootWidget == nullptr)
	{
		UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("TutorialRootCanvas"));
		WidgetTree->RootWidget = RootCanvas;

		// Dimmed backdrop
		UBorder* Dimmer = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Dimmer->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.50f));
		if (UCanvasPanelSlot* DimSlot = RootCanvas->AddChildToCanvas(Dimmer))
		{
			DimSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
			DimSlot->SetOffsets(FMargin(0.f));
		}

		// Centered Frosted Glass Card with Drop Shadow
		UOverlay* CardOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
		UBorder* Shadow = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Shadow->SetBrush(MakeTutorialGlassBrush(FLinearColor(0.f, 0.f, 0.f, 0.52f), FLinearColor::Transparent, 14.f, 0.f));
		Shadow->SetRenderTranslation(FVector2D(6.f, 8.f));
		if (UOverlaySlot* ShS = CardOverlay->AddChildToOverlay(Shadow))
		{
			ShS->SetHorizontalAlignment(HAlign_Fill);
			ShS->SetVerticalAlignment(VAlign_Fill);
		}

		UBackgroundBlur* Blur = WidgetTree->ConstructWidget<UBackgroundBlur>(UBackgroundBlur::StaticClass());
		Blur->SetBlurStrength(12.f);
		if (UOverlaySlot* BlS = CardOverlay->AddChildToOverlay(Blur))
		{
			BlS->SetHorizontalAlignment(HAlign_Fill);
			BlS->SetVerticalAlignment(VAlign_Fill);
		}

		UBorder* Card = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Card->SetBrush(MakeTutorialGlassBrush(FrostedSurfaceColor, PrimaryPurpleAccent, 14.f, 1.5f));
		Card->SetPadding(FMargin(28.f));
		Blur->SetContent(Card);

		UVerticalBox* MainVBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Card->SetContent(MainVBox);

		// Top Title
		UTextBlock* TitleText = CreateTutorialText(FText::FromString(TEXT("TUTORIAL")), 24, FLinearColor(0.95f, 0.92f, 1.f, 1.f), ETextJustify::Center);
		if (UVerticalBoxSlot* TS = MainVBox->AddChildToVerticalBox(TitleText))
		{
			TS->SetPadding(FMargin(0.f, 0.f, 0.f, 14.f));
		}

		// Scrollable Content Container
		ContentScrollBox = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("TutorialScrollBox"));
		if (UVerticalBoxSlot* ScrollSlot = MainVBox->AddChildToVerticalBox(ContentScrollBox))
		{
			ScrollSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			ScrollSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 16.f));
		}

		UVerticalBox* ScrollVBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		ContentScrollBox->AddChild(ScrollVBox);

		// Section 1: Game Rules
		UTextBlock* RulesHeader = CreateTutorialText(RulesHeading, 20, WarningYellowAccent, ETextJustify::Left);
		if (UVerticalBoxSlot* RH = ScrollVBox->AddChildToVerticalBox(RulesHeader))
		{
			RH->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
		}

		for (const FText& Rule : RuleParagraphs)
		{
			const FText BulletLine = FText::FromString(FString::Printf(TEXT("•  %s"), *Rule.ToString()));
			UTextBlock* RuleText = CreateTutorialText(BulletLine, 13, FLinearColor(0.93f, 0.93f, 0.97f, 1.f), ETextJustify::Left);
			if (UVerticalBoxSlot* RS = ScrollVBox->AddChildToVerticalBox(RuleText))
			{
				RS->SetPadding(FMargin(4.f, 0.f, 4.f, 8.f));
			}
		}

		// Divider Spacer
		UBorder* Divider = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Divider->SetBrushColor(FLinearColor(0.45f, 0.25f, 0.72f, 0.45f));
		USizeBox* DivSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		DivSize->SetHeightOverride(1.5f);
		DivSize->AddChild(Divider);
		if (UVerticalBoxSlot* DS = ScrollVBox->AddChildToVerticalBox(DivSize))
		{
			DS->SetPadding(FMargin(0.f, 10.f, 0.f, 14.f));
		}

		// Section 2: Controls (Left Key Badge | Right Description)
		UTextBlock* ControlsHeader = CreateTutorialText(ControlsHeading, 20, WarningYellowAccent, ETextJustify::Left);
		if (UVerticalBoxSlot* CH = ScrollVBox->AddChildToVerticalBox(ControlsHeader))
		{
			CH->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
		}

		for (const FTutorialControlEntry& Entry : ControlEntries)
		{
			UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());

			USizeBox* BadgeSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			BadgeSize->SetWidthOverride(160.f);
			BadgeSize->SetMinDesiredHeight(34.f);

			UBorder* BadgeBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			BadgeBorder->SetBrush(MakeTutorialGlassBrush(FLinearColor(0.16f, 0.12f, 0.26f, 0.94f), PrimaryPurpleAccent, 8.f, 1.5f));
			BadgeBorder->SetPadding(FMargin(10.f, 5.f));
			BadgeBorder->SetHorizontalAlignment(HAlign_Center);
			BadgeBorder->SetVerticalAlignment(VAlign_Center);
			BadgeBorder->SetContent(CreateTutorialText(Entry.KeyBadge, 13, WarningYellowAccent, ETextJustify::Center));
			BadgeSize->AddChild(BadgeBorder);

			if (UHorizontalBoxSlot* KS = Row->AddChildToHorizontalBox(BadgeSize))
			{
				KS->SetVerticalAlignment(VAlign_Center);
				KS->SetPadding(FMargin(0.f, 0.f, 18.f, 0.f));
			}

			UTextBlock* DescText = CreateTutorialText(Entry.Description, 14, FLinearColor::White, ETextJustify::Left);
			if (UHorizontalBoxSlot* DeS = Row->AddChildToHorizontalBox(DescText))
			{
				DeS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
				DeS->SetVerticalAlignment(VAlign_Center);
			}

			if (UVerticalBoxSlot* RowSlot = ScrollVBox->AddChildToVerticalBox(Row))
			{
				RowSlot->SetPadding(FMargin(4.f, 0.f, 4.f, 10.f));
			}
		}

		// Bottom Back Button
		BackButton = WidgetTree->ConstructWidget<UHuntOrDieMenuButton>(UHuntOrDieMenuButton::StaticClass(), TEXT("TutorialBackButton"));
		const FLinearColor Pressed(DangerRedAccent.R * 0.55f, DangerRedAccent.G * 0.55f, DangerRedAccent.B * 0.55f, 0.98f);
		BackButton->ConfigureTactileButton(HoverSound, DangerRedAccent, Pressed);

		USizeBox* BackBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		BackBox->SetMinDesiredWidth(160.f);
		BackBox->SetMinDesiredHeight(42.f);
		UTextBlock* BackLabel = CreateTutorialText(FText::FromString(TEXT("Back")), 14, FLinearColor::White, ETextJustify::Center);
		if (USizeBoxSlot* BS = Cast<USizeBoxSlot>(BackBox->AddChild(BackLabel)))
		{
			BS->SetHorizontalAlignment(HAlign_Center);
			BS->SetVerticalAlignment(VAlign_Center);
		}
		if (UButtonSlot* BSlot = Cast<UButtonSlot>(BackButton->AddChild(BackBox)))
		{
			BSlot->SetHorizontalAlignment(HAlign_Fill);
			BSlot->SetVerticalAlignment(VAlign_Center);
			BSlot->SetPadding(FMargin(12.f, 4.f));
		}

		if (UVerticalBoxSlot* BackSlot = MainVBox->AddChildToVerticalBox(BackButton))
		{
			BackSlot->SetHorizontalAlignment(HAlign_Left);
		}

		if (UCanvasPanelSlot* CardSlot = RootCanvas->AddChildToCanvas(CardOverlay))
		{
			CardSlot->SetAnchors(FAnchors(0.14f, 0.08f, 0.86f, 0.92f));
			CardSlot->SetOffsets(FMargin(0.f));
		}
	}

	return Super::RebuildWidget();
}

void UTutorialWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetIsFocusable(true);

	if (BackButton != nullptr)
	{
		BackButton->OnClicked.AddUniqueDynamic(this, &UTutorialWidget::OnBackClicked);
	}
}

void UTutorialWidget::OnBackClicked()
{
	SetVisibility(ESlateVisibility::Collapsed);
	OnBackRequested.Broadcast();
}
