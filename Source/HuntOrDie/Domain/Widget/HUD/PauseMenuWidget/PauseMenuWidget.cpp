#include "PauseMenuWidget.h"
#include "AudioDevice.h"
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
#include "Components/SizeBox.h"
#include "Components/SizeBoxSlot.h"
#include "Components/Slider.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Domain/Network/HuntOrDieSessionSubsystem.h"
#include "Domain/Widget/Menu/LanMenuWidget.h"
#include "Domain/Widget/Tutorial/TutorialWidget.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "HuntOrDie.h"
#include "Kismet/GameplayStatics.h"
#include "Styling/SlateBrush.h"

namespace
{
	FSlateBrush MakePauseGlassBrush(const FLinearColor& Fill, const FLinearColor& Outline, float Radius, float Width = 1.5f)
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

UTextBlock* UPauseMenuWidget::CreateText(const FString& Text, int32 FontSize, const FLinearColor& Color, ETextJustify::Type Justify)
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

UHuntOrDieMenuButton* UPauseMenuWidget::CreateButton(const FString& Label, const FLinearColor& Accent, int32 FontSize, FVector2D MinSize)
{
	UHuntOrDieMenuButton* Btn = WidgetTree->ConstructWidget<UHuntOrDieMenuButton>(UHuntOrDieMenuButton::StaticClass());
	const FLinearColor Pressed(Accent.R * 0.55f, Accent.G * 0.55f, Accent.B * 0.55f, 0.98f);
	Btn->ConfigureTactileButton(HoverSound, Accent, Pressed);

	USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	if (MinSize.X > 0.f) Box->SetMinDesiredWidth(MinSize.X);
	if (MinSize.Y > 0.f) Box->SetMinDesiredHeight(MinSize.Y);

	UTextBlock* TextWidget = CreateText(Label, FontSize, FLinearColor::White, ETextJustify::Center);
	if (USizeBoxSlot* SSlot = Cast<USizeBoxSlot>(Box->AddChild(TextWidget)))
	{
		SSlot->SetHorizontalAlignment(HAlign_Center);
		SSlot->SetVerticalAlignment(VAlign_Center);
	}

	if (UButtonSlot* BSlot = Cast<UButtonSlot>(Btn->AddChild(Box)))
	{
		BSlot->SetHorizontalAlignment(HAlign_Fill);
		BSlot->SetVerticalAlignment(VAlign_Center);
		BSlot->SetPadding(FMargin(12.f, 4.f));
	}

	return Btn;
}

TSharedRef<SWidget> UPauseMenuWidget::RebuildWidget()
{
	if (WidgetTree != nullptr && WidgetTree->RootWidget == nullptr)
	{
		UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("PauseRootCanvas"));
		WidgetTree->RootWidget = RootCanvas;

		// Subtle dim backdrop
		UBorder* Dimmer = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Dimmer->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.45f));
		if (UCanvasPanelSlot* DimSlot = RootCanvas->AddChildToCanvas(Dimmer))
		{
			DimSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
			DimSlot->SetOffsets(FMargin(0.f));
		}

		// Centered Frosted Card with Drop Shadow
		UOverlay* CardOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
		UBorder* Shadow = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Shadow->SetBrush(MakePauseGlassBrush(FLinearColor(0.f, 0.f, 0.f, 0.50f), FLinearColor::Transparent, 14.f, 0.f));
		Shadow->SetRenderTranslation(FVector2D(5.f, 7.f));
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
		Card->SetBrush(MakePauseGlassBrush(FrostedSurfaceColor, PrimaryPurpleAccent, 14.f, 1.5f));
		Card->SetPadding(FMargin(26.f));
		Blur->SetContent(Card);

		UOverlay* ContentStack = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
		Card->SetContent(ContentStack);

		// Main 3-button Pause View
		MainButtonsBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		UTextBlock* Title = CreateText(TEXT("PAUSED"), 22, FLinearColor(0.95f, 0.92f, 1.f, 1.f), ETextJustify::Center);
		if (UVerticalBoxSlot* TS = MainButtonsBox->AddChildToVerticalBox(Title))
		{
			TS->SetPadding(FMargin(0.f, 0.f, 0.f, 18.f));
		}

		ResumeButton = CreateButton(TEXT("Resume"), PrimaryPurpleAccent, 14, FVector2D(280.f, 44.f));
		SettingsButton = CreateButton(TEXT("Settings"), FLinearColor(0.16f, 0.16f, 0.23f, 0.92f), 14, FVector2D(280.f, 44.f));
		TutorialButton = CreateButton(TEXT("Tutorial"), FLinearColor(0.16f, 0.16f, 0.23f, 0.92f), 14, FVector2D(280.f, 44.f));
		ExitToMenuButton = CreateButton(TEXT("Exit to Menu"), DangerRedAccent, 14, FVector2D(280.f, 44.f));

		if (UVerticalBoxSlot* S1 = MainButtonsBox->AddChildToVerticalBox(ResumeButton))   S1->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
		if (UVerticalBoxSlot* S2 = MainButtonsBox->AddChildToVerticalBox(SettingsButton)) S2->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
		if (UVerticalBoxSlot* S3 = MainButtonsBox->AddChildToVerticalBox(TutorialButton)) S3->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
		MainButtonsBox->AddChildToVerticalBox(ExitToMenuButton);

		if (UOverlaySlot* MainS = ContentStack->AddChildToOverlay(MainButtonsBox))
		{
			MainS->SetHorizontalAlignment(HAlign_Center);
			MainS->SetVerticalAlignment(VAlign_Center);
		}

		// Settings Sub-Panel (Non-Resolution Scalability Only)
		SettingsBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		SettingsBox->SetVisibility(ESlateVisibility::Collapsed);

		UTextBlock* SetTitle = CreateText(TEXT("SETTINGS"), 20, FLinearColor(0.95f, 0.92f, 1.f, 1.f), ETextJustify::Center);
		if (UVerticalBoxSlot* ST = SettingsBox->AddChildToVerticalBox(SetTitle))
		{
			ST->SetPadding(FMargin(0.f, 0.f, 0.f, 14.f));
		}

		UHorizontalBox* VolRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		VolRow->AddChildToHorizontalBox(CreateText(TEXT("Master Volume"), 13));
		USpacer* VolSp = WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass());
		if (UHorizontalBoxSlot* VSp = VolRow->AddChildToHorizontalBox(VolSp)) VSp->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		VolumeValueText = CreateText(TEXT("100"), 13, WarningYellowAccent);
		VolRow->AddChildToHorizontalBox(VolumeValueText);
		SettingsBox->AddChildToVerticalBox(VolRow);

		VolumeSlider = WidgetTree->ConstructWidget<USlider>(USlider::StaticClass());
		VolumeSlider->SetMinValue(0.f);
		VolumeSlider->SetMaxValue(100.f);
		VolumeSlider->SetValue(100.f);
		if (UVerticalBoxSlot* VS = SettingsBox->AddChildToVerticalBox(VolumeSlider))
		{
			VS->SetPadding(FMargin(0.f, 6.f, 0.f, 14.f));
		}

		SettingsBox->AddChildToVerticalBox(CreateText(TEXT("Graphics Quality (No Resolution Change)"), 13));
		UHorizontalBox* QualRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		if (UVerticalBoxSlot* QS = SettingsBox->AddChildToVerticalBox(QualRow))
		{
			QS->SetPadding(FMargin(0.f, 8.f, 0.f, 8.f));
		}
		QualityLowButton = CreateButton(TEXT("Low"), PrimaryPurpleAccent, 12, FVector2D(90.f, 36.f));
		QualityMedButton = CreateButton(TEXT("Medium"), PrimaryPurpleAccent, 12, FVector2D(90.f, 36.f));
		QualityEpicButton = CreateButton(TEXT("Epic"), PrimaryPurpleAccent, 12, FVector2D(90.f, 36.f));
		if (UHorizontalBoxSlot* Q1 = QualRow->AddChildToHorizontalBox(QualityLowButton)) { Q1->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f)); }
		if (UHorizontalBoxSlot* Q2 = QualRow->AddChildToHorizontalBox(QualityMedButton)) { Q2->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f)); }
		QualRow->AddChildToHorizontalBox(QualityEpicButton);

		SettingsStatusText = CreateText(TEXT(""), 12, FLinearColor(0.35f, 0.95f, 0.45f, 1.f), ETextJustify::Center);
		if (UVerticalBoxSlot* SS = SettingsBox->AddChildToVerticalBox(SettingsStatusText))
		{
			SS->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
		}

		UHuntOrDieMenuButton* SettingsBackBtn = CreateButton(TEXT("Back"), DangerRedAccent, 12, FVector2D(120.f, 36.f));
		SettingsBackBtn->OnClicked.AddDynamic(this, &UPauseMenuWidget::OnSettingsBackClicked);
		if (UVerticalBoxSlot* SB = SettingsBox->AddChildToVerticalBox(SettingsBackBtn))
		{
			SB->SetHorizontalAlignment(HAlign_Left);
		}

		if (UOverlaySlot* SetS = ContentStack->AddChildToOverlay(SettingsBox))
		{
			SetS->SetHorizontalAlignment(HAlign_Fill);
			SetS->SetVerticalAlignment(VAlign_Center);
		}

		// Confirmation Modal Overlay (for Graphics Quality & Exit to Menu)
		ConfirmOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
		ConfirmOverlay->SetVisibility(ESlateVisibility::Collapsed);
		UBorder* ConfirmBox = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		ConfirmBox->SetBrush(MakePauseGlassBrush(FLinearColor(0.05f, 0.04f, 0.08f, 0.96f), WarningYellowAccent, 12.f, 2.f));
		ConfirmBox->SetPadding(FMargin(20.f));
		ConfirmBox->SetHorizontalAlignment(HAlign_Center);
		ConfirmBox->SetVerticalAlignment(VAlign_Center);

		UVerticalBox* ConfirmVBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		ConfirmPromptText = CreateText(TEXT("Are you sure?"), 14, FLinearColor::White, ETextJustify::Center);
		ConfirmPromptText->SetAutoWrapText(true);
		ConfirmVBox->AddChildToVerticalBox(ConfirmPromptText);

		UHorizontalBox* ConfirmBtns = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		if (UVerticalBoxSlot* CBS = ConfirmVBox->AddChildToVerticalBox(ConfirmBtns))
		{
			CBS->SetPadding(FMargin(0.f, 16.f, 0.f, 0.f));
			CBS->SetHorizontalAlignment(HAlign_Center);
		}
		ConfirmYesButton = CreateButton(TEXT("Yes"), PrimaryPurpleAccent, 12, FVector2D(100.f, 36.f));
		ConfirmNoButton = CreateButton(TEXT("No"), DangerRedAccent, 12, FVector2D(100.f, 36.f));
		if (UHorizontalBoxSlot* YS = ConfirmBtns->AddChildToHorizontalBox(ConfirmYesButton)) YS->SetPadding(FMargin(0.f, 0.f, 12.f, 0.f));
		ConfirmBtns->AddChildToHorizontalBox(ConfirmNoButton);

		ConfirmBox->SetContent(ConfirmVBox);
		if (UOverlaySlot* CSlot = ConfirmOverlay->AddChildToOverlay(ConfirmBox))
		{
			CSlot->SetHorizontalAlignment(HAlign_Fill);
			CSlot->SetVerticalAlignment(VAlign_Fill);
		}
		if (UOverlaySlot* OSlot = ContentStack->AddChildToOverlay(ConfirmOverlay))
		{
			OSlot->SetHorizontalAlignment(HAlign_Fill);
			OSlot->SetVerticalAlignment(VAlign_Fill);
		}

		if (UCanvasPanelSlot* CardSlot = RootCanvas->AddChildToCanvas(CardOverlay))
		{
			CardSlot->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
			CardSlot->SetAlignment(FVector2D(0.5f, 0.5f));
			CardSlot->SetAutoSize(true);
		}
	}

	return Super::RebuildWidget();
}

void UPauseMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetIsFocusable(true);

	if (ResumeButton) ResumeButton->OnClicked.AddUniqueDynamic(this, &UPauseMenuWidget::OnResumeClicked);
	if (SettingsButton) SettingsButton->OnClicked.AddUniqueDynamic(this, &UPauseMenuWidget::OnSettingsClicked);
	if (TutorialButton) TutorialButton->OnClicked.AddUniqueDynamic(this, &UPauseMenuWidget::OnTutorialClicked);
	if (ExitToMenuButton) ExitToMenuButton->OnClicked.AddUniqueDynamic(this, &UPauseMenuWidget::OnExitToMenuClicked);

	if (VolumeSlider) VolumeSlider->OnValueChanged.AddUniqueDynamic(this, &UPauseMenuWidget::OnVolumeChanged);
	if (QualityLowButton) QualityLowButton->OnClicked.AddUniqueDynamic(this, &UPauseMenuWidget::OnQualityLowClicked);
	if (QualityMedButton) QualityMedButton->OnClicked.AddUniqueDynamic(this, &UPauseMenuWidget::OnQualityMedClicked);
	if (QualityEpicButton) QualityEpicButton->OnClicked.AddUniqueDynamic(this, &UPauseMenuWidget::OnQualityEpicClicked);

	if (ConfirmYesButton) ConfirmYesButton->OnClicked.AddUniqueDynamic(this, &UPauseMenuWidget::OnConfirmYesClicked);
	if (ConfirmNoButton) ConfirmNoButton->OnClicked.AddUniqueDynamic(this, &UPauseMenuWidget::OnConfirmNoClicked);
}

void UPauseMenuWidget::ResetToMainView()
{
	if (MainButtonsBox) MainButtonsBox->SetVisibility(ESlateVisibility::Visible);
	if (SettingsBox) SettingsBox->SetVisibility(ESlateVisibility::Collapsed);
	if (ConfirmOverlay) ConfirmOverlay->SetVisibility(ESlateVisibility::Collapsed);
	if (TutorialOverlay) TutorialOverlay->SetVisibility(ESlateVisibility::Collapsed);
	if (SettingsStatusText) SettingsStatusText->SetText(FText::GetEmpty());
}

void UPauseMenuWidget::OnResumeClicked()
{
	OnResumeRequested.Broadcast();
}

void UPauseMenuWidget::OnSettingsClicked()
{
	if (MainButtonsBox) MainButtonsBox->SetVisibility(ESlateVisibility::Collapsed);
	if (SettingsBox) SettingsBox->SetVisibility(ESlateVisibility::Visible);
}

void UPauseMenuWidget::OnTutorialClicked()
{
	if (MainButtonsBox) MainButtonsBox->SetVisibility(ESlateVisibility::Collapsed);

	if (TutorialOverlay == nullptr)
	{
		if (APlayerController* PC = GetOwningPlayer())
		{
			TutorialOverlay = CreateWidget<UTutorialWidget>(PC);
			if (TutorialOverlay != nullptr)
			{
				TutorialOverlay->HoverSound = HoverSound;
				TutorialOverlay->OnBackRequested.AddUniqueDynamic(this, &UPauseMenuWidget::OnTutorialBackClicked);
				TutorialOverlay->AddToViewport(60);
			}
		}
	}

	if (TutorialOverlay != nullptr)
	{
		TutorialOverlay->SetVisibility(ESlateVisibility::Visible);
	}
}

void UPauseMenuWidget::OnTutorialBackClicked()
{
	ResetToMainView();
}

void UPauseMenuWidget::OnSettingsBackClicked()
{
	ResetToMainView();
}

void UPauseMenuWidget::OnExitToMenuClicked()
{
	OpenConfirmation(true, -1, TEXT("Are you sure you want to exit to the Main Menu?"));
}

void UPauseMenuWidget::OnVolumeChanged(float NewValue)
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
	UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] InGame Settings MasterVolume=%.0f%%"), NewValue);
}

void UPauseMenuWidget::OnQualityLowClicked()  { OpenConfirmation(false, 0, TEXT("Are you sure you want to apply Low quality?")); }
void UPauseMenuWidget::OnQualityMedClicked()  { OpenConfirmation(false, 2, TEXT("Are you sure you want to apply Medium quality?")); }
void UPauseMenuWidget::OnQualityEpicClicked() { OpenConfirmation(false, 3, TEXT("Are you sure you want to apply Epic quality?")); }

void UPauseMenuWidget::OpenConfirmation(bool bIsExitConfirm, int32 QualityLevel, const FString& Prompt)
{
	bConfirmingExit = bIsExitConfirm;
	PendingQualityLevel = QualityLevel;
	if (ConfirmPromptText) ConfirmPromptText->SetText(FText::FromString(Prompt));
	if (ConfirmOverlay) ConfirmOverlay->SetVisibility(ESlateVisibility::Visible);
}

void UPauseMenuWidget::OnConfirmYesClicked()
{
	if (ConfirmOverlay) ConfirmOverlay->SetVisibility(ESlateVisibility::Collapsed);

	if (bConfirmingExit)
	{
		UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] PauseMenu Exit to Menu confirmed -> returning to Menu"));
		if (const UGameInstance* GI = GetGameInstance())
		{
			if (UHuntOrDieSessionSubsystem* Sub = GI->GetSubsystem<UHuntOrDieSessionSubsystem>())
			{
				Sub->CancelAndLeaveLobby();
				return;
			}
		}
		UGameplayStatics::OpenLevel(GetWorld(), FName(TEXT("/Game/FirstPerson/Maps/Menu")), true);
		return;
	}

	if (UGameUserSettings* GUS = UGameUserSettings::GetGameUserSettings())
	{
		GUS->SetOverallScalabilityLevel(PendingQualityLevel);
		GUS->ApplyNonResolutionSettings();
		UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] InGame Settings GraphicsQuality applied (NonResolution): Level=%d"), PendingQualityLevel);
		if (SettingsStatusText) SettingsStatusText->SetText(FText::FromString(TEXT("Graphics quality applied.")));
	}
}

void UPauseMenuWidget::OnConfirmNoClicked()
{
	if (ConfirmOverlay) ConfirmOverlay->SetVisibility(ESlateVisibility::Collapsed);
	UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] InGame Pause confirmation canceled."));
}
