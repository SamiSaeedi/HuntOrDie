#include "LanMenuWidget.h"
#include "AudioDevice.h"
#include "Blueprint/WidgetTree.h"
#include "Components/AudioComponent.h"
#include "Components/BackgroundBlur.h"
#include "Components/Border.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/CircularThrobber.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScaleBox.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/SizeBoxSlot.h"
#include "Components/Slider.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Domain/Network/MenuGameMode.h"
#include "Domain/Network/MenuGameState.h"
#include "Domain/Widget/Tutorial/TutorialWidget.h"
#include "Engine/Font.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/PlatformApplicationMisc.h"
#include "HAL/PlatformProcess.h"
#include "HuntOrDie.h"
#include "Kismet/GameplayStatics.h"
#include "Styling/SlateBrush.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	FSlateBrush MakeRoundedGlassBrush(const FLinearColor& FillColor, const FLinearColor& OutlineColor, float CornerRadius, float OutlineWidth = 1.5f)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.TintColor = FSlateColor(FillColor);
		Brush.OutlineSettings.CornerRadii = FVector4(CornerRadius, CornerRadius, CornerRadius, CornerRadius);
		Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
		Brush.OutlineSettings.Color = FSlateColor(OutlineColor);
		Brush.OutlineSettings.Width = OutlineWidth;
		return Brush;
	}
}

void ULanSessionJoinButton::InitSessionButton(int32 InSessionIndex)
{
	SessionIndex = InSessionIndex;
	OnClicked.AddDynamic(this, &ULanSessionJoinButton::HandleClicked);
}

void ULanSessionJoinButton::HandleClicked()
{
	OnJoinSessionClicked.ExecuteIfBound(SessionIndex);
}

void UHuntOrDieMenuButton::ConfigureTactileButton(USoundBase* InHoverSound, const FLinearColor& InBaseTint, const FLinearColor& InPressedTint)
{
	HoverSoundAsset = InHoverSound != nullptr
		? InHoverSound
		: LoadObject<USoundBase>(nullptr, TEXT("/Game/Meusick/turning_pages-soft-ui-hover-tick-608625.turning_pages-soft-ui-hover-tick-608625"));
	ClickSoundAsset = LoadObject<USoundBase>(nullptr, TEXT("/Game/Meusick/vadim_makes_sound-game-ui-confirm-selection-sound-2-547852.vadim_makes_sound-game-ui-confirm-selection-sound-2-547852"));
	NormalTint = InBaseTint;
	BaseTint = InBaseTint;
	PressedTint = InPressedTint;
	SetBackgroundColor(BaseTint);

	OnHovered.AddUniqueDynamic(this, &UHuntOrDieMenuButton::OnButtonHovered);
	OnUnhovered.AddUniqueDynamic(this, &UHuntOrDieMenuButton::OnButtonUnhovered);
	OnPressed.AddUniqueDynamic(this, &UHuntOrDieMenuButton::OnButtonPressed);
	OnReleased.AddUniqueDynamic(this, &UHuntOrDieMenuButton::OnButtonReleased);
	OnClicked.AddUniqueDynamic(this, &UHuntOrDieMenuButton::OnButtonClicked);
}

void UHuntOrDieMenuButton::SetActiveState(bool bIsActive, const FLinearColor& ActiveHighlightTint)
{
	BaseTint = bIsActive ? ActiveHighlightTint : NormalTint;
	SetBackgroundColor(BaseTint);
}

void UHuntOrDieMenuButton::OnButtonHovered()
{
	SetRenderTranslation(FVector2D(0.f, 3.f));
	if (HoverSoundAsset != nullptr)
	{
		UGameplayStatics::PlaySound2D(this, HoverSoundAsset, 0.7f);
	}
}

void UHuntOrDieMenuButton::OnButtonUnhovered()
{
	SetRenderTranslation(FVector2D::ZeroVector);
	SetBackgroundColor(BaseTint);
}

void UHuntOrDieMenuButton::OnButtonPressed()
{
	SetBackgroundColor(PressedTint);
}

void UHuntOrDieMenuButton::OnButtonReleased()
{
	SetBackgroundColor(BaseTint);
}

void UHuntOrDieMenuButton::OnButtonClicked()
{
	if (ClickSoundAsset != nullptr)
	{
		UGameplayStatics::PlaySound2D(this, ClickSoundAsset, 0.85f);
	}
}

UTextBlock* ULanMenuWidget::CreateStyledText(const FString& Text, int32 FontSize, const FLinearColor& Color, ETextJustify::Type Justify)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Block->SetText(FText::FromString(Text));
	Block->SetJustification(Justify);
	Block->SetColorAndOpacity(FSlateColor(Color));
	FSlateFontInfo FontInfo = Block->GetFont();
	FontInfo.Size = FontSize;
	Block->SetFont(FontInfo);
	return Block;
}

UEditableTextBox* ULanMenuWidget::CreateStyledInputBox(int32 FontSize)
{
	UEditableTextBox* InputBox = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass());
	InputBox->SetText(FText::GetEmpty());
	InputBox->SetHintText(FText::GetEmpty());

	FEditableTextBoxStyle Style = InputBox->GetWidgetStyle();
	Style.TextStyle.Font.Size = FontSize;
	Style.TextStyle.ColorAndOpacity = FSlateColor(FLinearColor::Black);
	Style.ForegroundColor = FSlateColor(FLinearColor::Black);

	const FLinearColor LightSurface(0.92f, 0.92f, 0.95f, 0.96f);
	const FLinearColor SubtleBorder(0.42f, 0.40f, 0.52f, 0.85f);
	Style.BackgroundImageNormal = MakeRoundedGlassBrush(LightSurface, SubtleBorder, 10.f, 1.5f);
	Style.BackgroundImageHovered = MakeRoundedGlassBrush(FLinearColor(0.96f, 0.96f, 0.99f, 0.98f), PrimaryPurpleAccent, 10.f, 1.8f);
	Style.BackgroundImageFocused = MakeRoundedGlassBrush(FLinearColor::White, PrimaryPurpleAccent, 10.f, 2.2f);
	Style.BackgroundImageReadOnly = MakeRoundedGlassBrush(FLinearColor(0.80f, 0.80f, 0.84f, 0.85f), SubtleBorder, 10.f, 1.0f);
	Style.Padding = FMargin(12.f, 8.f);

	InputBox->SetWidgetStyle(Style);
	return InputBox;
}

UWidget* ULanMenuWidget::WrapWithFrostedCard(UWidget* InnerContent, const FLinearColor& BorderColor, float CornerRadius, FMargin InPadding)
{
	UOverlay* ShadowOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());

	UBorder* DropShadow = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	DropShadow->SetBrush(MakeRoundedGlassBrush(FLinearColor(0.f, 0.f, 0.f, 0.45f), FLinearColor::Transparent, CornerRadius, 0.f));
	DropShadow->SetRenderTranslation(FVector2D(4.f, 6.f));
	if (UOverlaySlot* ShadowSlot = ShadowOverlay->AddChildToOverlay(DropShadow))
	{
		ShadowSlot->SetHorizontalAlignment(HAlign_Fill);
		ShadowSlot->SetVerticalAlignment(VAlign_Fill);
	}

	UBackgroundBlur* Blur = WidgetTree->ConstructWidget<UBackgroundBlur>(UBackgroundBlur::StaticClass());
	Blur->SetBlurStrength(12.f);
	if (UOverlaySlot* BlurSlot = ShadowOverlay->AddChildToOverlay(Blur))
	{
		BlurSlot->SetHorizontalAlignment(HAlign_Fill);
		BlurSlot->SetVerticalAlignment(VAlign_Fill);
	}

	UBorder* CardBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	CardBorder->SetBrush(MakeRoundedGlassBrush(FrostedSurfaceColor, BorderColor, CornerRadius, 1.5f));
	CardBorder->SetPadding(InPadding);
	CardBorder->SetContent(InnerContent);
	Blur->SetContent(CardBorder);

	return ShadowOverlay;
}

UHuntOrDieMenuButton* ULanMenuWidget::CreateTactileButton(const FString& LabelText, const FLinearColor& AccentColor, int32 FontSize, FVector2D MinSize)
{
	UHuntOrDieMenuButton* Btn = WidgetTree->ConstructWidget<UHuntOrDieMenuButton>(UHuntOrDieMenuButton::StaticClass());
	const FLinearColor PressedColor(AccentColor.R * 0.55f, AccentColor.G * 0.55f, AccentColor.B * 0.55f, 0.98f);
	Btn->ConfigureTactileButton(HoverSound, AccentColor, PressedColor);

	USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	if (MinSize.X > 0.f) Box->SetMinDesiredWidth(MinSize.X);
	if (MinSize.Y > 0.f) Box->SetMinDesiredHeight(MinSize.Y);

	UTextBlock* Label = CreateStyledText(LabelText, FontSize, FLinearColor::White, ETextJustify::Center);
	if (USizeBoxSlot* SizeSlot = Cast<USizeBoxSlot>(Box->AddChild(Label)))
	{
		SizeSlot->SetHorizontalAlignment(HAlign_Center);
		SizeSlot->SetVerticalAlignment(VAlign_Center);
	}

	if (UButtonSlot* BtnSlot = Cast<UButtonSlot>(Btn->AddChild(Box)))
	{
		BtnSlot->SetHorizontalAlignment(HAlign_Fill);
		BtnSlot->SetVerticalAlignment(VAlign_Center);
		BtnSlot->SetPadding(FMargin(12.f, 4.f));
	}

	return Btn;
}

ULanMenuWidget::ULanMenuWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	static ConstructorHelpers::FObjectFinder<UTexture2D> BgFinder(TEXT("/Game/Gemini_Generated_Image_107d8a520a008a18.Gemini_Generated_Image_107d8a520a008a18"));
	if (BgFinder.Succeeded())
	{
		MenuBackgroundTexture = BgFinder.Object;
	}
}

TSharedRef<SWidget> ULanMenuWidget::RebuildWidget()
{
	if (WidgetTree != nullptr && WidgetTree->RootWidget == nullptr)
	{
		UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("MenuRootCanvas"));
		WidgetTree->RootWidget = RootCanvas;

		if (MenuBackgroundTexture == nullptr)
		{
			MenuBackgroundTexture = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Gemini_Generated_Image_107d8a520a008a18.Gemini_Generated_Image_107d8a520a008a18"));
		}

		if (MenuBackgroundTexture != nullptr)
		{
			UScaleBox* BgScaleBox = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("MenuBackgroundScaleBox"));
			BgScaleBox->SetStretch(EStretch::ScaleToFill);

			UImage* BgImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("MenuBackgroundImage"));
			BgImage->SetBrushFromTexture(MenuBackgroundTexture, false);
			BgScaleBox->AddChild(BgImage);

			if (UCanvasPanelSlot* BgSlot = RootCanvas->AddChildToCanvas(BgScaleBox))
			{
				BgSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
				BgSlot->SetOffsets(FMargin(0.f));
				BgSlot->SetZOrder(-10);
			}
		}

		BuildLeftNavigation(RootCanvas);
		BuildRightPanelHost(RootCanvas);
	}

	return Super::RebuildWidget();
}

void ULanMenuWidget::BuildLeftNavigation(UCanvasPanel* RootCanvas)
{
	UVerticalBox* NavVBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("LeftNavVBox"));

	UTextBlock* BrandTitle = CreateStyledText(TEXT("HUNT OR DIE"), 22, FLinearColor(0.92f, 0.88f, 1.f, 1.f), ETextJustify::Center);
	if (UVerticalBoxSlot* TitleSlot = NavVBox->AddChildToVerticalBox(BrandTitle))
	{
		TitleSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 20.f));
	}

	const FLinearColor NeutralNavColor(0.15f, 0.15f, 0.21f, 0.90f);
	auto AddNavBtn = [&](TObjectPtr<UHuntOrDieMenuButton>& OutBtn, const FString& Label, const FLinearColor& Accent)
	{
		OutBtn = CreateTactileButton(Label, Accent, 13, FVector2D(0.f, 42.f));
		if (UVerticalBoxSlot* BtnSlot = NavVBox->AddChildToVerticalBox(OutBtn))
		{
			BtnSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 13.f));
		}
	};

	AddNavBtn(NavCreateButton, TEXT("Create Game"), NeutralNavColor);
	AddNavBtn(NavJoinButton, TEXT("Join Game"), NeutralNavColor);
	AddNavBtn(NavSettingsButton, TEXT("Settings"), NeutralNavColor);
	AddNavBtn(NavCreditsButton, TEXT("Credits"), NeutralNavColor);
	AddNavBtn(NavTutorialButton, TEXT("Tutorial"), FLinearColor(0.12f, 0.12f, 0.17f, 0.72f));
	AddNavBtn(NavExitButton, TEXT("Exit"), DangerRedAccent);

	USpacer* BottomSpacer = WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass());
	if (UVerticalBoxSlot* SpSlot = NavVBox->AddChildToVerticalBox(BottomSpacer))
	{
		SpSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}

	UTextBlock* VersionLabel = CreateStyledText(TEXT("v0.1"), 11, FLinearColor(0.60f, 0.60f, 0.70f, 0.85f), ETextJustify::Center);
	NavVBox->AddChildToVerticalBox(VersionLabel);

	UWidget* NavCard = WrapWithFrostedCard(NavVBox, PrimaryPurpleAccent, 12.f, FMargin(18.f));
	if (UCanvasPanelSlot* NavSlot = RootCanvas->AddChildToCanvas(NavCard))
	{
		NavSlot->SetAnchors(FAnchors(0.04f, 0.12f, 0.25f, 0.88f));
		NavSlot->SetOffsets(FMargin(0.f));
	}
}

void ULanMenuWidget::BuildRightPanelHost(UCanvasPanel* RootCanvas)
{
	RightPanelContentOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("RightPanelOverlay"));

	CreateGamePanel = BuildCreateGamePanel();
	JoinGamePanel = BuildJoinGamePanel();
	LobbyPanel = BuildLobbyPanel();
	SettingsPanel = BuildSettingsPanel();
	CreditsPanel = BuildCreditsPanel();

	auto AddTabChild = [&](UWidget* Child)
	{
		Child->SetVisibility(ESlateVisibility::Collapsed);
		if (UOverlaySlot* TabSlot = RightPanelContentOverlay->AddChildToOverlay(Child))
		{
			TabSlot->SetHorizontalAlignment(HAlign_Fill);
			TabSlot->SetVerticalAlignment(VAlign_Fill);
		}
	};

	AddTabChild(CreateGamePanel);
	AddTabChild(JoinGamePanel);
	AddTabChild(LobbyPanel);
	AddTabChild(SettingsPanel);
	AddTabChild(CreditsPanel);

	UWidget* RightCard = WrapWithFrostedCard(RightPanelContentOverlay, FLinearColor(0.32f, 0.26f, 0.45f, 0.75f), 14.f, FMargin(22.f));
	RightPanelFrame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("RightFrameHolder"));
	RightPanelFrame->SetBrushColor(FLinearColor::Transparent);
	RightPanelFrame->SetContent(RightCard);
	RightPanelFrame->SetVisibility(ESlateVisibility::Collapsed);
	RightPanelFrame->SetRenderOpacity(0.f);

	if (UCanvasPanelSlot* RightSlot = RootCanvas->AddChildToCanvas(RightPanelFrame))
	{
		RightSlot->SetAnchors(FAnchors(0.30f, 0.12f, 0.86f, 0.88f));
		RightSlot->SetOffsets(FMargin(0.f));
	}
}

UWidget* ULanMenuWidget::BuildCreateGamePanel()
{
	USizeBox* WrapperBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	WrapperBox->SetMaxDesiredWidth(600.f);

	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	WrapperBox->AddChild(Box);

	UTextBlock* Header = CreateStyledText(TEXT("HuntOrDie  —  Create Game"), 20, FLinearColor(0.95f, 0.92f, 1.f, 1.f));
	if (UVerticalBoxSlot* HS = Box->AddChildToVerticalBox(Header))
	{
		HS->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
	}

	// Host IP Explanatory Note on top line, then Host IP (larger bold) + Copy button underneath
	HostIPNoteText = CreateStyledText(
		TEXT("If the server isn't found automatically, copy this IP manually into the Join field."),
		11, WarningYellowAccent);
	HostIPNoteText->SetAutoWrapText(true);
	if (UVerticalBoxSlot* NoteSlot = Box->AddChildToVerticalBox(HostIPNoteText))
	{
		NoteSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
	}

	UHorizontalBox* HostIPRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	if (UVerticalBoxSlot* IPS = Box->AddChildToVerticalBox(HostIPRow))
	{
		IPS->SetPadding(FMargin(0.f, 0.f, 0.f, 14.f));
	}
	HostIPValueText = CreateStyledText(TEXT("..."), 18, FLinearColor::White);
	{
		FSlateFontInfo BoldFont = HostIPValueText->GetFont();
		BoldFont.TypefaceFontName = FName(TEXT("Bold"));
		HostIPValueText->SetFont(BoldFont);
	}
	if (UHorizontalBoxSlot* ValS = HostIPRow->AddChildToHorizontalBox(HostIPValueText))
	{
		ValS->SetVerticalAlignment(VAlign_Center);
		ValS->SetPadding(FMargin(0.f, 0.f, 12.f, 0.f));
	}
	CopyHostIPButton = CreateTactileButton(TEXT("Copy"), PrimaryPurpleAccent, 12, FVector2D(84.f, 34.f));
	if (UHorizontalBoxSlot* CopyS = HostIPRow->AddChildToHorizontalBox(CopyHostIPButton))
	{
		CopyS->SetVerticalAlignment(VAlign_Center);
	}

	Box->AddChildToVerticalBox(CreateStyledText(TEXT("Team Name"), 13, FLinearColor(0.88f, 0.88f, 0.95f, 1.f)));

	CreateTeamNameInput = CreateStyledInputBox(13);
	if (UVerticalBoxSlot* TS = Box->AddChildToVerticalBox(CreateTeamNameInput))
	{
		TS->SetPadding(FMargin(0.f, 6.f, 0.f, 4.f));
	}

	UTextBlock* Helper = CreateStyledText(TEXT("English letters and numbers only"), 11, FLinearColor(0.68f, 0.68f, 0.78f, 1.f));
	if (UVerticalBoxSlot* HelpS = Box->AddChildToVerticalBox(Helper))
	{
		HelpS->SetPadding(FMargin(0.f, 0.f, 0.f, 14.f));
	}

	MaxPlayersButton = WidgetTree->ConstructWidget<UHuntOrDieMenuButton>(UHuntOrDieMenuButton::StaticClass());
	MaxPlayersButton->ConfigureTactileButton(HoverSound, FLinearColor(0.16f, 0.16f, 0.24f, 0.92f), FLinearColor(0.10f, 0.10f, 0.16f, 0.98f));
	{
		USizeBox* MPSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		MPSize->SetMinDesiredHeight(38.f);
		MaxPlayersLabel = CreateStyledText(TEXT("Max Players: 2 (1v1)"), 12, FLinearColor::White, ETextJustify::Center);
		if (USizeBoxSlot* MPSlot = Cast<USizeBoxSlot>(MPSize->AddChild(MaxPlayersLabel)))
		{
			MPSlot->SetHorizontalAlignment(HAlign_Center);
			MPSlot->SetVerticalAlignment(VAlign_Center);
		}
		if (UButtonSlot* BSlot = Cast<UButtonSlot>(MaxPlayersButton->AddChild(MPSize)))
		{
			BSlot->SetHorizontalAlignment(HAlign_Fill);
			BSlot->SetVerticalAlignment(VAlign_Center);
		}
	}
	if (UVerticalBoxSlot* MS = Box->AddChildToVerticalBox(MaxPlayersButton))
	{
		MS->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
	}

	HostStartButton = CreateTactileButton(TEXT("Host"), PrimaryPurpleAccent, 14, FVector2D(0.f, 42.f));
	if (UVerticalBoxSlot* HostS = Box->AddChildToVerticalBox(HostStartButton))
	{
		HostS->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
	}

	UHorizontalBox* StatusRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Box->AddChildToVerticalBox(StatusRow);

	HostWaitingSpinner = WidgetTree->ConstructWidget<UCircularThrobber>(UCircularThrobber::StaticClass());
	HostWaitingSpinner->SetNumberOfPieces(8);
	HostWaitingSpinner->SetPeriod(0.9f);
	HostWaitingSpinner->SetRadius(12.f);
	HostWaitingSpinner->SetVisibility(ESlateVisibility::Collapsed);
	if (UHorizontalBoxSlot* SpinS = StatusRow->AddChildToHorizontalBox(HostWaitingSpinner))
	{
		SpinS->SetVerticalAlignment(VAlign_Center);
		SpinS->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
	}

	CreateStatusText = CreateStyledText(TEXT(""), 12, WarningYellowAccent);
	if (UHorizontalBoxSlot* StatS = StatusRow->AddChildToHorizontalBox(CreateStatusText))
	{
		StatS->SetVerticalAlignment(VAlign_Center);
	}

	USpacer* Spacer = WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass());
	if (UVerticalBoxSlot* Sp = Box->AddChildToVerticalBox(Spacer))
	{
		Sp->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}

	UHuntOrDieMenuButton* BackBtn = CreateTactileButton(TEXT("Back"), DangerRedAccent, 12, FVector2D(120.f, 36.f));
	BackBtn->OnClicked.AddDynamic(this, &ULanMenuWidget::OnBackButtonClicked);
	if (UVerticalBoxSlot* BS = Box->AddChildToVerticalBox(BackBtn))
	{
		BS->SetHorizontalAlignment(HAlign_Left);
	}

	return WrapperBox;
}

UWidget* ULanMenuWidget::BuildJoinGamePanel()
{
	UOverlay* RootOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	if (UOverlaySlot* MainSlot = RootOverlay->AddChildToOverlay(Box))
	{
		MainSlot->SetHorizontalAlignment(HAlign_Fill);
		MainSlot->SetVerticalAlignment(VAlign_Fill);
	}

	UTextBlock* Header = CreateStyledText(TEXT("Join Game"), 20, FLinearColor(0.95f, 0.92f, 1.f, 1.f));
	if (UVerticalBoxSlot* HS = Box->AddChildToVerticalBox(Header))
	{
		HS->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
	}

	Box->AddChildToVerticalBox(CreateStyledText(TEXT("Team Name"), 13, FLinearColor(0.88f, 0.88f, 0.95f, 1.f)));

	JoinTeamNameInput = CreateStyledInputBox(13);
	if (UVerticalBoxSlot* TS = Box->AddChildToVerticalBox(JoinTeamNameInput))
	{
		TS->SetPadding(FMargin(0.f, 6.f, 0.f, 4.f));
	}

	UTextBlock* Helper = CreateStyledText(TEXT("English letters and numbers only"), 11, FLinearColor(0.68f, 0.68f, 0.78f, 1.f));
	if (UVerticalBoxSlot* HelpS = Box->AddChildToVerticalBox(Helper))
	{
		HelpS->SetPadding(FMargin(0.f, 0.f, 0.f, 14.f));
	}

	UHorizontalBox* Split = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	if (UVerticalBoxSlot* SplitSlot = Box->AddChildToVerticalBox(Split))
	{
		SplitSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		SplitSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
	}

	// Left: Direct IP + Paste
	UVerticalBox* DirectCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	if (UHorizontalBoxSlot* DCSlot = Split->AddChildToHorizontalBox(DirectCol))
	{
		DCSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		DCSlot->SetPadding(FMargin(0.f, 0.f, 14.f, 0.f));
	}
	DirectCol->AddChildToVerticalBox(CreateStyledText(TEXT("Direct IP Connection"), 13, FLinearColor(0.88f, 0.88f, 0.96f, 1.f)));

	UHorizontalBox* IPRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	if (UVerticalBoxSlot* IPS = DirectCol->AddChildToVerticalBox(IPRow))
	{
		IPS->SetPadding(FMargin(0.f, 8.f, 0.f, 10.f));
	}
	DirectIPInput = CreateStyledInputBox(13);
	if (UHorizontalBoxSlot* InSlot = IPRow->AddChildToHorizontalBox(DirectIPInput))
	{
		InSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		InSlot->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
	}
	PasteIPButton = CreateTactileButton(TEXT("Paste"), FLinearColor(0.18f, 0.16f, 0.28f, 0.92f), 12, FVector2D(76.f, 38.f));
	IPRow->AddChildToHorizontalBox(PasteIPButton);

	DirectConnectButton = CreateTactileButton(TEXT("Connect / Join"), PrimaryPurpleAccent, 13, FVector2D(0.f, 40.f));
	DirectCol->AddChildToVerticalBox(DirectConnectButton);

	DirectIPValidationText = CreateStyledText(TEXT(""), 12, FLinearColor::White);
	if (UVerticalBoxSlot* VS = DirectCol->AddChildToVerticalBox(DirectIPValidationText))
	{
		VS->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
	}

	// Right: LAN Rooms list + Refresh
	UVerticalBox* LanCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	if (UHorizontalBoxSlot* LCSlot = Split->AddChildToHorizontalBox(LanCol))
	{
		LCSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		LCSlot->SetPadding(FMargin(14.f, 0.f, 0.f, 0.f));
	}
	LanCol->AddChildToVerticalBox(CreateStyledText(TEXT("LAN Rooms"), 13, FLinearColor(0.88f, 0.88f, 0.96f, 1.f)));

	RefreshJoinButton = CreateTactileButton(TEXT("Refresh"), FLinearColor(0.18f, 0.16f, 0.28f, 0.92f), 12, FVector2D(0.f, 36.f));
	if (UVerticalBoxSlot* RS = LanCol->AddChildToVerticalBox(RefreshJoinButton))
	{
		RS->SetPadding(FMargin(0.f, 8.f, 0.f, 10.f));
	}

	SessionsScrollBox = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
	if (UVerticalBoxSlot* SS = LanCol->AddChildToVerticalBox(SessionsScrollBox))
	{
		SS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}

	UHuntOrDieMenuButton* BackBtn = CreateTactileButton(TEXT("Back"), DangerRedAccent, 12, FVector2D(120.f, 36.f));
	BackBtn->OnClicked.AddDynamic(this, &ULanMenuWidget::OnBackButtonClicked);
	if (UVerticalBoxSlot* BS = Box->AddChildToVerticalBox(BackBtn))
	{
		BS->SetHorizontalAlignment(HAlign_Left);
	}

	// 2-Second Loading Overlay
	JoinLoadingOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	JoinLoadingOverlay->SetVisibility(ESlateVisibility::Collapsed);
	UBorder* LoadBg = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	LoadBg->SetBrush(MakeRoundedGlassBrush(FLinearColor(0.03f, 0.03f, 0.06f, 0.92f), PrimaryPurpleAccent, 12.f, 2.f));
	LoadBg->SetHorizontalAlignment(HAlign_Center);
	LoadBg->SetVerticalAlignment(VAlign_Center);
	JoinLoadingText = CreateStyledText(TEXT("Valid IP — Connecting to Lobby..."), 16, FLinearColor(0.35f, 0.95f, 0.45f, 1.f), ETextJustify::Center);
	LoadBg->SetContent(JoinLoadingText);
	if (UOverlaySlot* LSlot = JoinLoadingOverlay->AddChildToOverlay(LoadBg))
	{
		LSlot->SetHorizontalAlignment(HAlign_Fill);
		LSlot->SetVerticalAlignment(VAlign_Fill);
	}
	if (UOverlaySlot* OSlot = RootOverlay->AddChildToOverlay(JoinLoadingOverlay))
	{
		OSlot->SetHorizontalAlignment(HAlign_Fill);
		OSlot->SetVerticalAlignment(VAlign_Fill);
	}

	return RootOverlay;
}

UWidget* ULanMenuWidget::BuildLobbyPanel()
{
	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());

	UTextBlock* Header = CreateStyledText(TEXT("MATCH LOBBY"), 20, FLinearColor(0.95f, 0.92f, 1.f, 1.f), ETextJustify::Center);
	if (UVerticalBoxSlot* HS = Box->AddChildToVerticalBox(Header))
	{
		HS->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
	}

	LobbyJoinedBannerText = CreateStyledText(TEXT(""), 13, WarningYellowAccent, ETextJustify::Center);
	if (UVerticalBoxSlot* JB = Box->AddChildToVerticalBox(LobbyJoinedBannerText))
	{
		JB->SetPadding(FMargin(0.f, 0.f, 0.f, 14.f));
	}

	UHorizontalBox* TeamsRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	if (UVerticalBoxSlot* TR = Box->AddChildToVerticalBox(TeamsRow))
	{
		TR->SetPadding(FMargin(0.f, 0.f, 0.f, 16.f));
	}

	LobbyTeam1Text = CreateStyledText(TEXT("HOST (Team 1)\nWaiting..."), 14, FLinearColor(0.85f, 0.92f, 1.f, 1.f), ETextJustify::Left);
	if (UHorizontalBoxSlot* T1S = TeamsRow->AddChildToHorizontalBox(LobbyTeam1Text))
	{
		T1S->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}

	LobbyTeam2Text = CreateStyledText(TEXT("JOINER (Team 2)\nWaiting..."), 14, FLinearColor(1.f, 0.88f, 0.85f, 1.f), ETextJustify::Right);
	if (UHorizontalBoxSlot* T2S = TeamsRow->AddChildToHorizontalBox(LobbyTeam2Text))
	{
		T2S->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}

	LobbyCountdownText = CreateStyledText(TEXT("Waiting for both players to Ready..."), 22, WarningYellowAccent, ETextJustify::Center);
	if (UVerticalBoxSlot* CS = Box->AddChildToVerticalBox(LobbyCountdownText))
	{
		CS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		CS->SetVerticalAlignment(VAlign_Center);
	}

	UHorizontalBox* ActionsRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Box->AddChildToVerticalBox(ActionsRow);

	LobbyCancelButton = CreateTactileButton(TEXT("Back"), DangerRedAccent, 13, FVector2D(130.f, 40.f));
	if (UHorizontalBoxSlot* CanS = ActionsRow->AddChildToHorizontalBox(LobbyCancelButton))
	{
		CanS->SetPadding(FMargin(0.f, 0.f, 12.f, 0.f));
	}

	USpacer* MidSpacer = WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass());
	if (UHorizontalBoxSlot* MS = ActionsRow->AddChildToHorizontalBox(MidSpacer))
	{
		MS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}

	LobbyReadyButton = WidgetTree->ConstructWidget<UHuntOrDieMenuButton>(UHuntOrDieMenuButton::StaticClass());
	LobbyReadyButton->ConfigureTactileButton(HoverSound, PrimaryPurpleAccent, FLinearColor(0.22f, 0.12f, 0.36f, 0.98f));
	USizeBox* ReadySize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	ReadySize->SetMinDesiredWidth(160.f);
	ReadySize->SetMinDesiredHeight(40.f);
	LobbyReadyButtonLabel = CreateStyledText(TEXT("Ready"), 13, FLinearColor::White, ETextJustify::Center);
	if (USizeBoxSlot* RSlot = Cast<USizeBoxSlot>(ReadySize->AddChild(LobbyReadyButtonLabel)))
	{
		RSlot->SetHorizontalAlignment(HAlign_Center);
		RSlot->SetVerticalAlignment(VAlign_Center);
	}
	if (UButtonSlot* RBSlot = Cast<UButtonSlot>(LobbyReadyButton->AddChild(ReadySize)))
	{
		RBSlot->SetHorizontalAlignment(HAlign_Fill);
		RBSlot->SetVerticalAlignment(VAlign_Center);
	}
	ActionsRow->AddChildToHorizontalBox(LobbyReadyButton);

	return Box;
}

UWidget* ULanMenuWidget::BuildSettingsPanel()
{
	USizeBox* WrapperBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	WrapperBox->SetMaxDesiredWidth(540.f);

	UOverlay* RootOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	WrapperBox->AddChild(RootOverlay);

	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	if (UOverlaySlot* MS = RootOverlay->AddChildToOverlay(Box))
	{
		MS->SetHorizontalAlignment(HAlign_Fill);
		MS->SetVerticalAlignment(VAlign_Fill);
	}

	UTextBlock* Header = CreateStyledText(TEXT("Settings"), 20, FLinearColor(0.95f, 0.92f, 1.f, 1.f));
	if (UVerticalBoxSlot* HS = Box->AddChildToVerticalBox(Header))
	{
		HS->SetPadding(FMargin(0.f, 0.f, 0.f, 14.f));
	}

	// Master Volume 0..100 (Brightness removed)
	UHorizontalBox* VolRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	VolRow->AddChildToHorizontalBox(CreateStyledText(TEXT("Master Volume"), 13));
	USpacer* VolSp = WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass());
	if (UHorizontalBoxSlot* S1 = VolRow->AddChildToHorizontalBox(VolSp)) S1->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	VolumeValueText = CreateStyledText(TEXT("100"), 13, WarningYellowAccent);
	VolRow->AddChildToHorizontalBox(VolumeValueText);
	Box->AddChildToVerticalBox(VolRow);

	VolumeSlider = WidgetTree->ConstructWidget<USlider>(USlider::StaticClass());
	VolumeSlider->SetMinValue(0.f);
	VolumeSlider->SetMaxValue(100.f);
	VolumeSlider->SetValue(100.f);
	if (UVerticalBoxSlot* VS = Box->AddChildToVerticalBox(VolumeSlider))
	{
		VS->SetPadding(FMargin(0.f, 6.f, 0.f, 16.f));
	}

	// Compact Graphics Quality Presets
	Box->AddChildToVerticalBox(CreateStyledText(TEXT("Graphics Quality"), 13));
	UHorizontalBox* QualRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	if (UVerticalBoxSlot* QS = Box->AddChildToVerticalBox(QualRow))
	{
		QS->SetPadding(FMargin(0.f, 8.f, 0.f, 10.f));
	}
	QualityLowButton = CreateTactileButton(TEXT("Low"), PrimaryPurpleAccent, 12, FVector2D(0.f, 36.f));
	QualityMedButton = CreateTactileButton(TEXT("Medium"), PrimaryPurpleAccent, 12, FVector2D(0.f, 36.f));
	QualityEpicButton = CreateTactileButton(TEXT("Epic"), PrimaryPurpleAccent, 12, FVector2D(0.f, 36.f));
	if (UHorizontalBoxSlot* Q1 = QualRow->AddChildToHorizontalBox(QualityLowButton)) { Q1->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); Q1->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f)); }
	if (UHorizontalBoxSlot* Q2 = QualRow->AddChildToHorizontalBox(QualityMedButton)) { Q2->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); Q2->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f)); }
	if (UHorizontalBoxSlot* Q3 = QualRow->AddChildToHorizontalBox(QualityEpicButton)) { Q3->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); }

	UTextBlock* LowDetails = CreateStyledText(
		TEXT("Low disables/reduces: Dynamic Shadows, Lumen Global Illumination, Reflections, Post-Processing, Foliage Density, Particle Effects, and Anti-Aliasing."),
		11, FLinearColor(0.75f, 0.75f, 0.85f, 1.f));
	LowDetails->SetAutoWrapText(true);
	if (UVerticalBoxSlot* LS = Box->AddChildToVerticalBox(LowDetails))
	{
		LS->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
	}

	SettingsStatusText = CreateStyledText(TEXT(""), 12, FLinearColor(0.35f, 0.95f, 0.45f, 1.f));
	Box->AddChildToVerticalBox(SettingsStatusText);

	USpacer* BotSp = WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass());
	if (UVerticalBoxSlot* BSp = Box->AddChildToVerticalBox(BotSp)) BSp->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	UHuntOrDieMenuButton* BackBtn = CreateTactileButton(TEXT("Back"), DangerRedAccent, 12, FVector2D(120.f, 36.f));
	BackBtn->OnClicked.AddDynamic(this, &ULanMenuWidget::OnBackButtonClicked);
	if (UVerticalBoxSlot* BackS = Box->AddChildToVerticalBox(BackBtn)) BackS->SetHorizontalAlignment(HAlign_Left);

	// Confirmation Modal
	QualityConfirmOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	QualityConfirmOverlay->SetVisibility(ESlateVisibility::Collapsed);
	UBorder* ConfirmBox = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	ConfirmBox->SetBrush(MakeRoundedGlassBrush(FLinearColor(0.05f, 0.04f, 0.08f, 0.95f), WarningYellowAccent, 12.f, 2.f));
	ConfirmBox->SetPadding(FMargin(20.f));
	ConfirmBox->SetHorizontalAlignment(HAlign_Center);
	ConfirmBox->SetVerticalAlignment(VAlign_Center);

	UVerticalBox* ConfirmVBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	ConfirmVBox->AddChildToVerticalBox(CreateStyledText(TEXT("Are you sure you want to apply this change?"), 14, FLinearColor::White, ETextJustify::Center));
	UHorizontalBox* ConfirmBtns = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	if (UVerticalBoxSlot* CBS = ConfirmVBox->AddChildToVerticalBox(ConfirmBtns))
	{
		CBS->SetPadding(FMargin(0.f, 14.f, 0.f, 0.f));
		CBS->SetHorizontalAlignment(HAlign_Center);
	}

	UHuntOrDieMenuButton* YesBtn = CreateTactileButton(TEXT("Yes"), PrimaryPurpleAccent, 12, FVector2D(100.f, 36.f));
	UHuntOrDieMenuButton* NoBtn = CreateTactileButton(TEXT("No"), DangerRedAccent, 12, FVector2D(100.f, 36.f));
	YesBtn->OnClicked.AddDynamic(this, &ULanMenuWidget::OnQualityConfirmYes);
	NoBtn->OnClicked.AddDynamic(this, &ULanMenuWidget::OnQualityConfirmNo);
	if (UHorizontalBoxSlot* YS = ConfirmBtns->AddChildToHorizontalBox(YesBtn)) YS->SetPadding(FMargin(0.f, 0.f, 12.f, 0.f));
	ConfirmBtns->AddChildToHorizontalBox(NoBtn);

	ConfirmBox->SetContent(ConfirmVBox);
	if (UOverlaySlot* CSlot = QualityConfirmOverlay->AddChildToOverlay(ConfirmBox))
	{
		CSlot->SetHorizontalAlignment(HAlign_Fill);
		CSlot->SetVerticalAlignment(VAlign_Fill);
	}
	if (UOverlaySlot* OSlot = RootOverlay->AddChildToOverlay(QualityConfirmOverlay))
	{
		OSlot->SetHorizontalAlignment(HAlign_Fill);
		OSlot->SetVerticalAlignment(VAlign_Fill);
	}

	return WrapperBox;
}

UWidget* ULanMenuWidget::BuildCreditsPanel()
{
	USizeBox* WrapperBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	WrapperBox->SetMaxDesiredWidth(540.f);

	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	WrapperBox->AddChild(Box);

	UTextBlock* Header = CreateStyledText(TEXT("CREDITS"), 22, WarningYellowAccent, ETextJustify::Center);
	if (UVerticalBoxSlot* HS = Box->AddChildToVerticalBox(Header))
	{
		HS->SetPadding(FMargin(0.f, 0.f, 0.f, 16.f));
	}

	UScrollBox* CreditsScroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
	if (UVerticalBoxSlot* SS = Box->AddChildToVerticalBox(CreditsScroll))
	{
		SS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		SS->SetPadding(FMargin(0.f, 0.f, 0.f, 14.f));
	}

	UVerticalBox* ScrollInner = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	CreditsScroll->AddChild(ScrollInner);

	UTextBlock* RoleText = CreateStyledText(TEXT("Game Designer, Game Engineer & Game Programmer"), 13, FLinearColor(0.82f, 0.82f, 0.92f, 1.f), ETextJustify::Center);
	RoleText->SetAutoWrapText(true);
	if (UVerticalBoxSlot* RS = ScrollInner->AddChildToVerticalBox(RoleText))
	{
		RS->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
	}

	UTextBlock* NameText = CreateStyledText(TEXT("Samyar Saeedi"), 18, WarningYellowAccent, ETextJustify::Center);
	if (UVerticalBoxSlot* NS = ScrollInner->AddChildToVerticalBox(NameText))
	{
		NS->SetPadding(FMargin(0.f, 0.f, 0.f, 22.f));
	}

	UTextBlock* AssetsHeader = CreateStyledText(TEXT("Assets"), 17, WarningYellowAccent, ETextJustify::Center);
	if (UVerticalBoxSlot* AH = ScrollInner->AddChildToVerticalBox(AssetsHeader))
	{
		AH->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
	}

	UTextBlock* SurvivalLabel = CreateStyledText(TEXT("Survival Character"), 12, FLinearColor(0.78f, 0.78f, 0.88f, 1.f), ETextJustify::Center);
	if (UVerticalBoxSlot* SL = ScrollInner->AddChildToVerticalBox(SurvivalLabel))
	{
		SL->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
	}

	UHuntOrDieMenuButton* SurvivalLinkBtn = CreateTactileButton(TEXT("https://fab.com/s/1758229cc9b9"), PrimaryPurpleAccent, 11, FVector2D(340.f, 32.f));
	SurvivalLinkBtn->OnClicked.AddUniqueDynamic(this, &ULanMenuWidget::OnOpenSurvivalAssetLink);
	if (UVerticalBoxSlot* SB = ScrollInner->AddChildToVerticalBox(SurvivalLinkBtn))
	{
		SB->SetHorizontalAlignment(HAlign_Center);
		SB->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
	}

	UTextBlock* AnimalLabel = CreateStyledText(TEXT("Animal Package"), 12, FLinearColor(0.78f, 0.78f, 0.88f, 1.f), ETextJustify::Center);
	if (UVerticalBoxSlot* AL = ScrollInner->AddChildToVerticalBox(AnimalLabel))
	{
		AL->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
	}

	UHuntOrDieMenuButton* AnimalLinkBtn = CreateTactileButton(TEXT("https://fab.com/s/a898bbd684b4"), PrimaryPurpleAccent, 11, FVector2D(340.f, 32.f));
	AnimalLinkBtn->OnClicked.AddUniqueDynamic(this, &ULanMenuWidget::OnOpenAnimalAssetLink);
	if (UVerticalBoxSlot* AB = ScrollInner->AddChildToVerticalBox(AnimalLinkBtn))
	{
		AB->SetHorizontalAlignment(HAlign_Center);
		AB->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
	}

	UTextBlock* GrassLabel = CreateStyledText(TEXT("Grass & Landscape Materials"), 12, FLinearColor(0.78f, 0.78f, 0.88f, 1.f), ETextJustify::Center);
	if (UVerticalBoxSlot* GL = ScrollInner->AddChildToVerticalBox(GrassLabel))
	{
		GL->SetPadding(FMargin(0.f, 0.f, 0.f, 2.f));
	}

	UTextBlock* GrassValue = CreateStyledText(TEXT("Free Megascans Assets"), 13, FLinearColor::White, ETextJustify::Center);
	if (UVerticalBoxSlot* GV = ScrollInner->AddChildToVerticalBox(GrassValue))
	{
		GV->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
	}

	UHuntOrDieMenuButton* BackBtn = CreateTactileButton(TEXT("Back"), DangerRedAccent, 12, FVector2D(120.f, 36.f));
	BackBtn->OnClicked.AddDynamic(this, &ULanMenuWidget::OnBackButtonClicked);
	if (UVerticalBoxSlot* BackS = Box->AddChildToVerticalBox(BackBtn)) BackS->SetHorizontalAlignment(HAlign_Left);

	return WrapperBox;
}

void ULanMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetIsFocusable(true);

	if (NavCreateButton) NavCreateButton->OnClicked.AddUniqueDynamic(this, &ULanMenuWidget::OnNavCreateClicked);
	if (NavJoinButton) NavJoinButton->OnClicked.AddUniqueDynamic(this, &ULanMenuWidget::OnNavJoinClicked);
	if (NavSettingsButton) NavSettingsButton->OnClicked.AddUniqueDynamic(this, &ULanMenuWidget::OnNavSettingsClicked);
	if (NavCreditsButton) NavCreditsButton->OnClicked.AddUniqueDynamic(this, &ULanMenuWidget::OnNavCreditsClicked);
	if (NavTutorialButton) NavTutorialButton->OnClicked.AddUniqueDynamic(this, &ULanMenuWidget::OnNavTutorialClicked);

	if (CopyHostIPButton) CopyHostIPButton->OnClicked.AddUniqueDynamic(this, &ULanMenuWidget::OnCopyHostIPClicked);
	if (PasteIPButton) PasteIPButton->OnClicked.AddUniqueDynamic(this, &ULanMenuWidget::OnPasteIPClicked);
	if (CreateTeamNameInput) CreateTeamNameInput->OnTextChanged.AddUniqueDynamic(this, &ULanMenuWidget::OnCreateTeamNameChanged);
	if (JoinTeamNameInput) JoinTeamNameInput->OnTextChanged.AddUniqueDynamic(this, &ULanMenuWidget::OnJoinTeamNameChanged);
	if (MaxPlayersButton) MaxPlayersButton->OnClicked.AddUniqueDynamic(this, &ULanMenuWidget::OnMaxPlayersClicked);
	if (HostStartButton) HostStartButton->OnClicked.AddUniqueDynamic(this, &ULanMenuWidget::OnHostStartClicked);
	if (RefreshJoinButton) RefreshJoinButton->OnClicked.AddUniqueDynamic(this, &ULanMenuWidget::OnRefreshClicked);
	if (DirectConnectButton) DirectConnectButton->OnClicked.AddUniqueDynamic(this, &ULanMenuWidget::OnDirectConnectClicked);
	if (LobbyReadyButton) LobbyReadyButton->OnClicked.AddUniqueDynamic(this, &ULanMenuWidget::OnLobbyReadyClicked);
	if (LobbyCancelButton) LobbyCancelButton->OnClicked.AddUniqueDynamic(this, &ULanMenuWidget::OnLobbyCancelClicked);

	if (VolumeSlider) VolumeSlider->OnValueChanged.AddUniqueDynamic(this, &ULanMenuWidget::OnVolumeChanged);
	if (QualityLowButton) QualityLowButton->OnClicked.AddUniqueDynamic(this, &ULanMenuWidget::OnQualityLowClicked);
	if (QualityMedButton) QualityMedButton->OnClicked.AddUniqueDynamic(this, &ULanMenuWidget::OnQualityMedClicked);
	if (QualityEpicButton) QualityEpicButton->OnClicked.AddUniqueDynamic(this, &ULanMenuWidget::OnQualityEpicClicked);

	if (UHuntOrDieSessionSubsystem* Sub = GetSessionSubsystem())
	{
		Sub->OnLanSessionsFound.AddUniqueDynamic(this, &ULanMenuWidget::HandleSessionsFound);
		Sub->OnLanStatusChanged.AddUniqueDynamic(this, &ULanMenuWidget::HandleStatusChanged);

		if (HostIPValueText != nullptr)
		{
			HostIPValueText->SetText(FText::FromString(Sub->GetLocalIPAddress()));
		}

		const bool bHasLobbyURL = (GetWorld() != nullptr && GetWorld()->URL.HasOption(TEXT("hod_lobby")));
		const bool bAlreadyHosting = Sub->IsHostingLobby() || bHasLobbyURL;
		if (bAlreadyHosting)
		{
			const FString& HostedTeam = Sub->GetLocalPlayerTeamName();
			if (CreateTeamNameInput != nullptr)
			{
				CreateTeamNameInput->SetText(FText::FromString(HostedTeam));
				CreateTeamNameInput->SetIsReadOnly(true);
			}
			if (HostStartButton != nullptr) HostStartButton->SetVisibility(ESlateVisibility::Collapsed);
			if (MaxPlayersButton != nullptr) MaxPlayersButton->SetVisibility(ESlateVisibility::Collapsed);
			if (HostWaitingSpinner != nullptr) HostWaitingSpinner->SetVisibility(ESlateVisibility::Visible);
			if (CreateStatusText != nullptr)
			{
				CreateStatusText->SetColorAndOpacity(FSlateColor(FLinearColor(0.30f, 0.92f, 0.45f, 1.f)));
				CreateStatusText->SetText(FText::FromString(FString::Printf(
					TEXT("Hosting as %s — Waiting for another player to join..."), *HostedTeam)));
			}
			SwitchToTab(EMenuTab::CreateGame);
		}
	}

	UpdateMaxPlayersLabel();
	UpdateNavActiveStates(EMenuTab::None);
	TryBindMenuGameState();
	RefreshLobbyView();

	if (MenuMusicComponent == nullptr)
	{
		if (USoundBase* MenuMusic = LoadObject<USoundBase>(nullptr, TEXT("/Game/Meusick/pink_sound-illusion-drill-hip-hop-background-music-for-video-20-second-580221.pink_sound-illusion-drill-hip-hop-background-music-for-video-20-second-580221")))
		{
			MenuMusicComponent = UGameplayStatics::SpawnSound2D(this, MenuMusic, 0.562f);
		}
	}
}

void ULanMenuWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (!BoundMenuGameState.IsValid())
	{
		TryBindMenuGameState();
		RefreshLobbyView();
	}

	constexpr float FadeSpeed = 8.0f;
	if (bFadingOut)
	{
		PanelFadeAlpha = FMath::Max(0.f, PanelFadeAlpha - InDeltaTime * FadeSpeed);
		if (RightPanelFrame != nullptr)
		{
			RightPanelFrame->SetRenderOpacity(PanelFadeAlpha);
		}
		if (PanelFadeAlpha <= 0.f)
		{
			bFadingOut = false;
			ActiveTab = PendingTab;
			ApplyTabVisibility(ActiveTab);
		}
	}
	else if (ActiveTab != EMenuTab::None && PanelFadeAlpha < 1.f)
	{
		PanelFadeAlpha = FMath::Min(1.f, PanelFadeAlpha + InDeltaTime * FadeSpeed);
		if (RightPanelFrame != nullptr)
		{
			RightPanelFrame->SetRenderOpacity(PanelFadeAlpha);
		}
	}

	if (bShowingJoinLoader)
	{
		JoinLoaderRemaining -= InDeltaTime;
		if (JoinLoaderRemaining <= 0.f)
		{
			bShowingJoinLoader = false;
			if (JoinLoadingOverlay != nullptr)
			{
				JoinLoadingOverlay->SetVisibility(ESlateVisibility::Collapsed);
			}
			ExecutePendingJoinAfterLoader();
		}
	}
}

void ULanMenuWidget::NativeDestruct()
{
	if (AMenuGameState* MGS = BoundMenuGameState.Get())
	{
		MGS->OnLobbyStateUpdated.RemoveDynamic(this, &ULanMenuWidget::HandleLobbyStateUpdated);
	}
	if (UHuntOrDieSessionSubsystem* Sub = GetSessionSubsystem())
	{
		Sub->OnLanSessionsFound.RemoveDynamic(this, &ULanMenuWidget::HandleSessionsFound);
		Sub->OnLanStatusChanged.RemoveDynamic(this, &ULanMenuWidget::HandleStatusChanged);
	}
	if (MenuMusicComponent != nullptr)
	{
		MenuMusicComponent->FadeOut(0.4f, 0.f);
		MenuMusicComponent = nullptr;
	}
	if (TutorialOverlay != nullptr)
	{
		TutorialOverlay->RemoveFromParent();
		TutorialOverlay = nullptr;
	}
	Super::NativeDestruct();
}

void ULanMenuWidget::ApplyTabVisibility(EMenuTab Tab)
{
	if (RightPanelFrame != nullptr)
	{
		RightPanelFrame->SetVisibility(Tab == EMenuTab::None ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	}
	if (CreateGamePanel) CreateGamePanel->SetVisibility(Tab == EMenuTab::CreateGame ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (JoinGamePanel)   JoinGamePanel->SetVisibility(Tab == EMenuTab::JoinGame ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (LobbyPanel)      LobbyPanel->SetVisibility(Tab == EMenuTab::Lobby ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (SettingsPanel)   SettingsPanel->SetVisibility(Tab == EMenuTab::Settings ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (CreditsPanel)    CreditsPanel->SetVisibility(Tab == EMenuTab::Credits ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

void ULanMenuWidget::UpdateNavActiveStates(EMenuTab HighlightTab)
{
	if (NavCreateButton)   NavCreateButton->SetActiveState(HighlightTab == EMenuTab::CreateGame || HighlightTab == EMenuTab::Lobby, PrimaryPurpleAccent);
	if (NavJoinButton)     NavJoinButton->SetActiveState(HighlightTab == EMenuTab::JoinGame, PrimaryPurpleAccent);
	if (NavSettingsButton) NavSettingsButton->SetActiveState(HighlightTab == EMenuTab::Settings, PrimaryPurpleAccent);
	if (NavCreditsButton)  NavCreditsButton->SetActiveState(HighlightTab == EMenuTab::Credits, PrimaryPurpleAccent);
}

void ULanMenuWidget::SwitchToTab(EMenuTab NewTab)
{
	UpdateNavActiveStates(NewTab);

	if (NewTab == PendingTab && (bFadingOut || ActiveTab == NewTab))
	{
		return;
	}

	PendingTab = NewTab;
	if (ActiveTab == EMenuTab::None)
	{
		ActiveTab = NewTab;
		PanelFadeAlpha = 0.f;
		ApplyTabVisibility(ActiveTab);
		if (RightPanelFrame != nullptr)
		{
			RightPanelFrame->SetRenderOpacity(0.f);
		}
		bFadingOut = false;
	}
	else
	{
		bFadingOut = true;
	}
}

void ULanMenuWidget::OnNavCreateClicked()   { SwitchToTab(EMenuTab::CreateGame); }
void ULanMenuWidget::OnNavJoinClicked()     { SwitchToTab(EMenuTab::JoinGame); if (UHuntOrDieSessionSubsystem* Sub = GetSessionSubsystem()) Sub->FindLanSessions(); }
void ULanMenuWidget::OnNavSettingsClicked() { SwitchToTab(EMenuTab::Settings); }
void ULanMenuWidget::OnNavCreditsClicked()  { SwitchToTab(EMenuTab::Credits); }

void ULanMenuWidget::OnOpenSurvivalAssetLink()
{
	FPlatformProcess::LaunchURL(TEXT("https://fab.com/s/1758229cc9b9"), nullptr, nullptr);
}

void ULanMenuWidget::OnOpenAnimalAssetLink()
{
	FPlatformProcess::LaunchURL(TEXT("https://fab.com/s/a898bbd684b4"), nullptr, nullptr);
}

void ULanMenuWidget::OnNavTutorialClicked()
{
	if (TutorialOverlay == nullptr)
	{
		if (APlayerController* PC = GetOwningPlayer())
		{
			TutorialOverlay = CreateWidget<UTutorialWidget>(PC);
			if (MenuMusicComponent != nullptr)
	{
		MenuMusicComponent->FadeOut(0.4f, 0.f);
		MenuMusicComponent = nullptr;
	}
	if (TutorialOverlay != nullptr)
			{
				TutorialOverlay->HoverSound = HoverSound;
				TutorialOverlay->OnBackRequested.AddUniqueDynamic(this, &ULanMenuWidget::OnTutorialBackClicked);
				TutorialOverlay->AddToViewport(20);
			}
		}
	}

	if (MenuMusicComponent != nullptr)
	{
		MenuMusicComponent->FadeOut(0.4f, 0.f);
		MenuMusicComponent = nullptr;
	}
	if (TutorialOverlay != nullptr)
	{
		TutorialOverlay->SetVisibility(ESlateVisibility::Visible);
	}
}

void ULanMenuWidget::OnTutorialBackClicked()
{
	if (MenuMusicComponent != nullptr)
	{
		MenuMusicComponent->FadeOut(0.4f, 0.f);
		MenuMusicComponent = nullptr;
	}
	if (TutorialOverlay != nullptr)
	{
		TutorialOverlay->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void ULanMenuWidget::OnBackButtonClicked()
{
	if (CreateTeamNameInput) CreateTeamNameInput->SetIsReadOnly(false);
	if (HostStartButton) HostStartButton->SetVisibility(ESlateVisibility::Visible);
	if (MaxPlayersButton) MaxPlayersButton->SetVisibility(ESlateVisibility::Visible);
	if (HostWaitingSpinner) HostWaitingSpinner->SetVisibility(ESlateVisibility::Collapsed);

	if (UHuntOrDieSessionSubsystem* Sub = GetSessionSubsystem())
	{
		if (Sub->HasHostActivatedLobby())
		{
			Sub->CancelAndLeaveLobby();
			return;
		}
	}
	SwitchToTab(EMenuTab::None);
}

void ULanMenuWidget::OnCopyHostIPClicked()
{
	if (const UHuntOrDieSessionSubsystem* Sub = GetSessionSubsystem())
	{
		const FString IP = Sub->GetLocalIPAddress().TrimStartAndEnd();
		FPlatformApplicationMisc::ClipboardCopy(*IP);
		if (CreateStatusText)
		{
			CreateStatusText->SetColorAndOpacity(FSlateColor(FLinearColor(0.30f, 0.92f, 0.45f, 1.f)));
			CreateStatusText->SetText(FText::FromString(FString::Printf(TEXT("Host IP copied: %s"), *IP)));
		}
		UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Copied Host IP to clipboard: '%s'"), *IP);
	}
}

void ULanMenuWidget::OnPasteIPClicked()
{
	FString Pasted;
	FPlatformApplicationMisc::ClipboardPaste(Pasted);
	Pasted.ReplaceInline(TEXT("\r"), TEXT(""));
	Pasted.ReplaceInline(TEXT("\n"), TEXT(""));
	Pasted.ReplaceInline(TEXT("\t"), TEXT(""));
	Pasted.ReplaceInline(TEXT(" "), TEXT(""));
	Pasted = Pasted.TrimStartAndEnd();
	if (DirectIPInput != nullptr)
	{
		DirectIPInput->SetText(FText::FromString(Pasted));
	}
	ValidateIPv4WithOptionalPort(Pasted, true);
}

void ULanMenuWidget::OnCreateTeamNameChanged(const FText& NewText)
{
	if (CreateTeamNameInput == nullptr) return;
	const FString Raw = NewText.ToString();
	const FString Sanitized = UHuntOrDieSessionSubsystem::SanitizeAlphanumericTeamName(Raw);
	if (Sanitized != Raw)
	{
		CreateTeamNameInput->SetText(FText::FromString(Sanitized));
	}
}

void ULanMenuWidget::OnJoinTeamNameChanged(const FText& NewText)
{
	if (JoinTeamNameInput == nullptr) return;
	const FString Raw = NewText.ToString();
	const FString Sanitized = UHuntOrDieSessionSubsystem::SanitizeAlphanumericTeamName(Raw);
	if (Sanitized != Raw)
	{
		JoinTeamNameInput->SetText(FText::FromString(Sanitized));
	}
}

void ULanMenuWidget::OnMaxPlayersClicked()
{
	SelectedMaxPlayers = (SelectedMaxPlayers == 2) ? 4 : (SelectedMaxPlayers == 4 ? 6 : 2);
	UpdateMaxPlayersLabel();
}

void ULanMenuWidget::UpdateMaxPlayersLabel()
{
	if (MaxPlayersLabel != nullptr)
	{
		const int32 PerTeam = SelectedMaxPlayers / 2;
		MaxPlayersLabel->SetText(FText::FromString(FString::Printf(TEXT("Max Players: %d (%dv%d)"), SelectedMaxPlayers, PerTeam, PerTeam)));
	}
}

void ULanMenuWidget::OnHostStartClicked()
{
	if (UHuntOrDieSessionSubsystem* Sub = GetSessionSubsystem())
	{
		const FString TeamName = CreateTeamNameInput ? UHuntOrDieSessionSubsystem::SanitizeAlphanumericTeamName(CreateTeamNameInput->GetText().ToString()) : FString();
		if (TeamName.IsEmpty())
		{
			if (CreateStatusText) CreateStatusText->SetText(FText::FromString(TEXT("Enter a Team Name first (English letters and numbers only).")));
			return;
		}
		Sub->SetLocalPlayerTeamName(TeamName);
		if (CreateStatusText) CreateStatusText->SetText(FText::FromString(TEXT("Hosting LAN lobby... waiting for player...")));
		Sub->HostLanSession(TeamName, SelectedMaxPlayers);
	}
}

void ULanMenuWidget::OnRefreshClicked()
{
	if (UHuntOrDieSessionSubsystem* Sub = GetSessionSubsystem())
	{
		Sub->FindLanSessions();
	}
}

void ULanMenuWidget::OnDirectConnectClicked()
{
	FString IP = DirectIPInput ? DirectIPInput->GetText().ToString() : FString();
	IP.ReplaceInline(TEXT("\r"), TEXT(""));
	IP.ReplaceInline(TEXT("\n"), TEXT(""));
	IP.ReplaceInline(TEXT("\t"), TEXT(""));
	IP.ReplaceInline(TEXT(" "), TEXT(""));
	IP = IP.TrimStartAndEnd();
	BeginValidatedJoin(IP, INDEX_NONE);
}

void ULanMenuWidget::HandleJoinSessionRowClicked(int32 SessionIndex)
{
	BeginValidatedJoin(FString(), SessionIndex);
}

bool ULanMenuWidget::ValidateIPv4WithOptionalPort(const FString& RawIP, bool bShowFeedback)
{
	FString Trimmed = RawIP.TrimStartAndEnd();
	FString HostPart = Trimmed;
	FString PortPart = TEXT("7777");
	bool bValid = !Trimmed.IsEmpty();
	if (bValid && Trimmed.Contains(TEXT(":")))
	{
		bValid = Trimmed.Split(TEXT(":"), &HostPart, &PortPart) && !PortPart.IsEmpty() && !PortPart.Contains(TEXT(":"));
		for (TCHAR Ch : PortPart) bValid &= FChar::IsDigit(Ch);
		const int32 PortNum = FCString::Atoi(*PortPart);
		bValid &= (PortNum >= 1 && PortNum <= 65535);
	}
	TArray<FString> Octets;
	HostPart.ParseIntoArray(Octets, TEXT("."), false);
	bValid &= (Octets.Num() == 4);
	for (const FString& Oct : Octets)
	{
		bValid &= (!Oct.IsEmpty() && Oct.Len() <= 3);
		for (TCHAR Ch : Oct) bValid &= FChar::IsDigit(Ch);
		const int32 V = FCString::Atoi(*Oct);
		bValid &= (V >= 0 && V <= 255);
	}

	if (bShowFeedback && DirectIPValidationText != nullptr)
	{
		if (bValid)
		{
			DirectIPValidationText->SetColorAndOpacity(FSlateColor(FLinearColor(0.30f, 0.92f, 0.45f, 1.f)));
			DirectIPValidationText->SetText(FText::FromString(TEXT("Valid IP — connecting...")));
		}
		else
		{
			DirectIPValidationText->SetColorAndOpacity(FSlateColor(DangerRedAccent));
			DirectIPValidationText->SetText(FText::FromString(TEXT("Invalid IP address")));
		}
	}

	return bValid;
}

void ULanMenuWidget::BeginValidatedJoin(const FString& RawIP, int32 SessionIndex)
{
	const FString TeamName = JoinTeamNameInput ? UHuntOrDieSessionSubsystem::SanitizeAlphanumericTeamName(JoinTeamNameInput->GetText().ToString()) : FString();
	if (TeamName.IsEmpty())
	{
		if (DirectIPValidationText)
		{
			DirectIPValidationText->SetColorAndOpacity(FSlateColor(DangerRedAccent));
			DirectIPValidationText->SetText(FText::FromString(TEXT("Enter a Team Name first (English letters & numbers).")));
		}
		return;
	}

	if (UHuntOrDieSessionSubsystem* Sub = GetSessionSubsystem())
	{
		Sub->SetLocalPlayerTeamName(TeamName);
	}

	if (SessionIndex == INDEX_NONE && !ValidateIPv4WithOptionalPort(RawIP, true))
	{
		return;
	}

	PendingDirectJoinIP = RawIP;
	PendingDirectJoinSessionIndex = SessionIndex;
	bShowingJoinLoader = true;
	JoinLoaderRemaining = 2.0f;
	if (JoinLoadingOverlay != nullptr)
	{
		JoinLoadingOverlay->SetVisibility(ESlateVisibility::Visible);
	}
}

void ULanMenuWidget::ExecutePendingJoinAfterLoader()
{
	if (UHuntOrDieSessionSubsystem* Sub = GetSessionSubsystem())
	{
		if (PendingDirectJoinSessionIndex != INDEX_NONE)
		{
			Sub->JoinLanSession(PendingDirectJoinSessionIndex);
		}
		else
		{
			Sub->JoinByDirectIP(PendingDirectJoinIP);
		}
	}
}

void ULanMenuWidget::HandleSessionsFound(const TArray<FHuntOrDieLanSessionInfo>& Sessions)
{
	if (SessionsScrollBox == nullptr) return;
	SessionsScrollBox->ClearChildren();

	for (const FHuntOrDieLanSessionInfo& Info : Sessions)
	{
		ULanSessionJoinButton* RowBtn = NewObject<ULanSessionJoinButton>(this);
		RowBtn->InitSessionButton(Info.SessionIndex);
		RowBtn->OnJoinSessionClicked.BindUObject(this, &ULanMenuWidget::HandleJoinSessionRowClicked);
		RowBtn->AddChild(CreateStyledText(
			FString::Printf(TEXT("%s | %s (%d/%d)"), *Info.RoomName, *Info.HostIP, Info.CurrentPlayers, Info.MaxPlayers),
			12, FLinearColor::White));
		SessionsScrollBox->AddChild(RowBtn);
	}
}

void ULanMenuWidget::HandleStatusChanged(const FString& StatusMessage)
{
	if (CreateStatusText) CreateStatusText->SetText(FText::FromString(StatusMessage));
	const bool bError = StatusMessage.Contains(TEXT("Invalid"))
		|| StatusMessage.Contains(TEXT("failed"), ESearchCase::IgnoreCase)
		|| StatusMessage.Contains(TEXT("not found"), ESearchCase::IgnoreCase);
	if (bError && JoinLoadingOverlay != nullptr)
	{
		bShowingJoinLoader = false;
		JoinLoadingOverlay->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (DirectIPValidationText && ActiveTab == EMenuTab::JoinGame)
	{
		DirectIPValidationText->SetColorAndOpacity(FSlateColor(bError ? DangerRedAccent : FLinearColor(0.30f, 0.92f, 0.45f, 1.f)));
		DirectIPValidationText->SetText(FText::FromString(StatusMessage));
	}
}

void ULanMenuWidget::OnLobbyReadyClicked()
{
	bLocalPlayerReady = !bLocalPlayerReady;
	if (AMenuPlayerController* MPC = Cast<AMenuPlayerController>(GetOwningPlayer()))
	{
		MPC->ServerSetMenuReady(bLocalPlayerReady);
	}
}

void ULanMenuWidget::OnLobbyCancelClicked()
{
	if (AMenuPlayerController* MPC = Cast<AMenuPlayerController>(GetOwningPlayer()))
	{
		MPC->ServerCancelMenuLobby();
	}
}

void ULanMenuWidget::HandleLobbyCanceledByServer()
{
	bLocalPlayerReady = false;
	if (UHuntOrDieSessionSubsystem* Sub = GetSessionSubsystem())
	{
		if (Sub->HasHostActivatedLobby())
		{
			SwitchToTab(EMenuTab::CreateGame);
		}
		else
		{
			Sub->CancelAndLeaveLobby();
		}
	}
}

void ULanMenuWidget::OnVolumeChanged(float NewValue)
{
	const float Vol01 = FMath::Clamp(NewValue / 100.f, 0.f, 1.f);
	if (VolumeValueText) VolumeValueText->SetText(FText::AsNumber(FMath::RoundToInt(NewValue)));

	if (const UWorld* World = GetWorld())
	{
		if (FAudioDeviceHandle AudioDevice = World->GetAudioDevice())
		{
			AudioDevice->SetTransientPrimaryVolume(Vol01);
		}
	}
	UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Settings MasterVolume=%.0f%%"), NewValue);
}

void ULanMenuWidget::OnQualityLowClicked()  { OpenQualityConfirmation(0); }
void ULanMenuWidget::OnQualityMedClicked()  { OpenQualityConfirmation(2); }
void ULanMenuWidget::OnQualityEpicClicked() { OpenQualityConfirmation(3); }

void ULanMenuWidget::OpenQualityConfirmation(int32 QualityLevel)
{
	PendingQualityLevel = QualityLevel;
	if (QualityConfirmOverlay != nullptr)
	{
		QualityConfirmOverlay->SetVisibility(ESlateVisibility::Visible);
	}
}

void ULanMenuWidget::OnQualityConfirmYes()
{
	if (QualityConfirmOverlay != nullptr) QualityConfirmOverlay->SetVisibility(ESlateVisibility::Collapsed);
	if (UGameUserSettings* GUS = UGameUserSettings::GetGameUserSettings())
	{
		GUS->SetOverallScalabilityLevel(PendingQualityLevel);
		GUS->ApplySettings(false);
		UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Settings GraphicsQuality applied: Level=%d"), PendingQualityLevel);
		if (SettingsStatusText) SettingsStatusText->SetText(FText::FromString(TEXT("Graphics quality applied.")));
	}
}

void ULanMenuWidget::OnQualityConfirmNo()
{
	if (QualityConfirmOverlay != nullptr) QualityConfirmOverlay->SetVisibility(ESlateVisibility::Collapsed);
	UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Settings GraphicsQuality change canceled."));
}

UHuntOrDieSessionSubsystem* ULanMenuWidget::GetSessionSubsystem() const
{
	if (const UGameInstance* GI = GetGameInstance()) return GI->GetSubsystem<UHuntOrDieSessionSubsystem>();
	return nullptr;
}

void ULanMenuWidget::TryBindMenuGameState()
{
	if (BoundMenuGameState.IsValid()) return;
	if (const UWorld* World = GetWorld())
	{
		if (AMenuGameState* MGS = World->GetGameState<AMenuGameState>())
		{
			BoundMenuGameState = MGS;
			MGS->OnLobbyStateUpdated.AddUniqueDynamic(this, &ULanMenuWidget::HandleLobbyStateUpdated);
		}
	}
}

void ULanMenuWidget::HandleLobbyStateUpdated()
{
	RefreshLobbyView();
}

void ULanMenuWidget::RefreshLobbyView()
{
	const AMenuGameState* MGS = BoundMenuGameState.Get();
	if (MGS == nullptr || !MGS->bIsLobbyActive)
	{
		return;
	}

	if (MGS->ConnectedPlayerNames.Num() >= 2)
	{
		if (ActiveTab != EMenuTab::Lobby && PendingTab != EMenuTab::Lobby)
		{
			SwitchToTab(EMenuTab::Lobby);
		}
	}
	else if (ActiveTab != EMenuTab::CreateGame && PendingTab != EMenuTab::CreateGame)
	{
		SwitchToTab(EMenuTab::CreateGame);
	}

	const bool bIsHost = (GetOwningPlayer() != nullptr && GetOwningPlayer()->HasAuthority());
	if (CreateStatusText != nullptr && !MGS->LastJoinedAnnouncement.IsEmpty())
	{
		CreateStatusText->SetText(FText::FromString(MGS->LastJoinedAnnouncement));
	}
	if (LobbyJoinedBannerText != nullptr)
	{
		if (bIsHost)
		{
			LobbyJoinedBannerText->SetText(FText::FromString(MGS->LastJoinedAnnouncement));
		}
		else
		{
			const FString HostName = MGS->ConnectedPlayerNames.IsValidIndex(0) ? MGS->ConnectedPlayerNames[0] : TEXT("Host");
			LobbyJoinedBannerText->SetText(FText::FromString(FString::Printf(TEXT("Joined %s's lobby"), *HostName)));
		}
	}

	if (LobbyTeam1Text != nullptr)
	{
		const FString Name1 = MGS->ConnectedPlayerNames.IsValidIndex(0) ? MGS->ConnectedPlayerNames[0] : TEXT("Waiting...");
		const bool bReady1 = MGS->ConnectedPlayerReadyStates.IsValidIndex(0) && MGS->ConnectedPlayerReadyStates[0];
		LobbyTeam1Text->SetText(FText::FromString(FString::Printf(TEXT("HOST\nTeam 1: %s\n[%s]"), *Name1, bReady1 ? TEXT("READY") : TEXT("NOT READY"))));
	}

	if (LobbyTeam2Text != nullptr)
	{
		const FString Name2 = MGS->ConnectedPlayerNames.IsValidIndex(1) ? MGS->ConnectedPlayerNames[1] : TEXT("Waiting...");
		const bool bReady2 = MGS->ConnectedPlayerReadyStates.IsValidIndex(1) && MGS->ConnectedPlayerReadyStates[1];
		LobbyTeam2Text->SetText(FText::FromString(FString::Printf(TEXT("JOINER\nTeam 2: %s\n[%s]"), *Name2, bReady2 ? TEXT("READY") : TEXT("NOT READY"))));
	}

	if (LobbyReadyButtonLabel != nullptr)
	{
		LobbyReadyButtonLabel->SetText(FText::FromString(bLocalPlayerReady ? TEXT("Unready") : TEXT("Ready")));
	}

	if (LobbyCountdownText != nullptr)
	{
		if (MGS->bMatchLaunching)
		{
			if (PersianFont != nullptr)
			{
				FSlateFontInfo F = LobbyCountdownText->GetFont();
				F.FontObject = PersianFont;
				LobbyCountdownText->SetFont(F);
			}
			LobbyCountdownText->SetText(FText::FromString(TEXT("Stay Alive!")));
		}
		else if (MGS->CountdownSeconds >= 0)
		{
			LobbyCountdownText->SetText(FText::FromString(FString::Printf(TEXT("%d"), MGS->CountdownSeconds)));
		}
		else
		{
			LobbyCountdownText->SetText(FText::FromString(TEXT("Waiting for both players to Ready...")));
		}
	}
}
