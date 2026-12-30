#include "SausageDeliveryHUDWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/BackgroundBlur.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Domain/Character/PlayerComponent/PlayerAttributeComponent/PlayerAttribute.h"
#include "Domain/Team/HuntOrDieGameState.h"
#include "Domain/Team/HuntOrDiePlayerState.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Styling/SlateBrush.h"
#include "TimerManager.h"

namespace
{
	FSlateBrush MakeHudGlassBrush(const FLinearColor& FillColor, const FLinearColor& OutlineColor, float CornerRadius, float OutlineWidth = 1.5f)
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

TSharedRef<SWidget> USausageDeliveryHUDWidget::RebuildWidget()
{
	if (WidgetTree != nullptr && WidgetTree->RootWidget == nullptr)
	{
		UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
		WidgetTree->RootWidget = RootCanvas;
	}

	return Super::RebuildWidget();
}

void USausageDeliveryHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (UTextBlock* LegacyText = Cast<UTextBlock>(GetWidgetFromName(TEXT("DeliveredCountText"))))
	{
		LegacyText->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (UTextBlock* LegacySummary = Cast<UTextBlock>(GetWidgetFromName(TEXT("ScoreSummaryText"))))
	{
		LegacySummary->SetVisibility(ESlateVisibility::Collapsed);
	}

	EnsureFrostedMatchHUD();
	EnsureAnnouncementWidget();
	TryBindStateSources();
	TryBindLocalAttribute();
	RefreshScoreDisplay();
}

void USausageDeliveryHUDWidget::EnsureFrostedMatchHUD()
{
	if (WidgetTree == nullptr || (MatchTimerText != nullptr && OwnTeamScoreText != nullptr))
	{
		return;
	}

	UCanvasPanel* RootCanvas = Cast<UCanvasPanel>(WidgetTree->RootWidget);
	if (RootCanvas == nullptr)
	{
		return;
	}

	const FLinearColor GlassFill(0.05f, 0.05f, 0.08f, 0.78f);
	const FLinearColor PurpleOutline(0.45f, 0.25f, 0.72f, 0.85f);
	const FLinearColor YellowAccent(0.84f, 0.68f, 0.20f, 1.0f);
	const FLinearColor ShadowColor(0.0f, 0.0f, 0.0f, 0.45f);

	auto MakeGlassPanel = [&](const FName& Name, UWidget* Content) -> UOverlay*
	{
		UOverlay* Overlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), Name);

		UBorder* Shadow = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Shadow->SetBrush(MakeHudGlassBrush(ShadowColor, FLinearColor::Transparent, 12.f, 0.f));
		Shadow->SetRenderTranslation(FVector2D(3.f, 5.f));
		if (UOverlaySlot* SS = Overlay->AddChildToOverlay(Shadow))
		{
			SS->SetHorizontalAlignment(HAlign_Fill);
			SS->SetVerticalAlignment(VAlign_Fill);
		}

		UBackgroundBlur* Blur = WidgetTree->ConstructWidget<UBackgroundBlur>(UBackgroundBlur::StaticClass());
		Blur->SetBlurStrength(10.f);

		UBorder* Border = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Border->SetBrush(MakeHudGlassBrush(GlassFill, PurpleOutline, 12.f, 1.5f));
		Border->SetPadding(FMargin(16.f, 10.f));
		Border->SetContent(Content);
		Blur->SetContent(Border);

		if (UOverlaySlot* BS = Overlay->AddChildToOverlay(Blur))
		{
			BS->SetHorizontalAlignment(HAlign_Fill);
			BS->SetVerticalAlignment(VAlign_Fill);
		}
		return Overlay;
	};

	// Top-Left: Match Countdown Timer
	if (MatchTimerText == nullptr)
	{
		MatchTimerText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("MatchTimerText"));
		MatchTimerText->SetText(FText::FromString(TEXT("10:00")));
		MatchTimerText->SetJustification(ETextJustify::Center);
		MatchTimerText->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		{
			FSlateFontInfo Font = MatchTimerText->GetFont();
			Font.Size = 22;
			MatchTimerText->SetFont(Font);
		}

		UOverlay* TimerPanel = MakeGlassPanel(TEXT("MatchTimerPanel"), MatchTimerText);
		if (UCanvasPanelSlot* TimerSlot = RootCanvas->AddChildToCanvas(TimerPanel))
		{
			TimerSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
			TimerSlot->SetAlignment(FVector2D(0.f, 0.f));
			TimerSlot->SetPosition(FVector2D(24.f, 24.f));
			TimerSlot->SetAutoSize(true);
		}
	}

	// Top-Right: Team Scoreboard (Own Team on top, Enemy Team below)
	if (OwnTeamNameText == nullptr)
	{
		UVerticalBox* ScoreVBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("TeamScoreVBox"));

		auto MakeText = [&](const FName& Name, int32 Size, const FLinearColor& Color, float BottomPad) -> UTextBlock*
		{
			UTextBlock* TB = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
			TB->SetJustification(ETextJustify::Right);
			TB->SetColorAndOpacity(FSlateColor(Color));
			FSlateFontInfo Font = TB->GetFont();
			Font.Size = Size;
			TB->SetFont(Font);
			if (UVerticalBoxSlot* VS = ScoreVBox->AddChildToVerticalBox(TB))
			{
				VS->SetHorizontalAlignment(HAlign_Right);
				VS->SetPadding(FMargin(0.f, 0.f, 0.f, BottomPad));
			}
			return TB;
		};

		OwnTeamNameText = MakeText(TEXT("OwnTeamNameText"), 13, YellowAccent, 2.f);
		OwnTeamScoreText = MakeText(TEXT("OwnTeamScoreText"), 20, FLinearColor::White, 8.f);
		EnemyTeamNameText = MakeText(TEXT("EnemyTeamNameText"), 13, FLinearColor(0.75f, 0.75f, 0.85f, 1.f), 2.f);
		EnemyTeamScoreText = MakeText(TEXT("EnemyTeamScoreText"), 18, FLinearColor(0.85f, 0.85f, 0.92f, 1.f), 0.f);

		UOverlay* ScorePanel = MakeGlassPanel(TEXT("TeamScorePanel"), ScoreVBox);
		if (UCanvasPanelSlot* ScoreSlot = RootCanvas->AddChildToCanvas(ScorePanel))
		{
			ScoreSlot->SetAnchors(FAnchors(1.f, 0.f, 1.f, 0.f));
			ScoreSlot->SetAlignment(FVector2D(1.f, 0.f));
			ScoreSlot->SetPosition(FVector2D(-24.f, 24.f));
			ScoreSlot->SetAutoSize(true);
		}
	}

	// Full-screen non-interactive Red Damage Wash
	if (DamageFlashBorder == nullptr)
	{
		DamageFlashBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("DamageFlashBorder"));
		DamageFlashBorder->SetBrushColor(FLinearColor(0.85f, 0.04f, 0.04f, 1.0f));
		DamageFlashBorder->SetVisibility(ESlateVisibility::Collapsed);
		DamageFlashBorder->SetRenderOpacity(0.f);

		if (UCanvasPanelSlot* FlashSlot = RootCanvas->AddChildToCanvas(DamageFlashBorder))
		{
			FlashSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
			FlashSlot->SetOffsets(FMargin(0.f));
			FlashSlot->SetZOrder(-1);
		}
	}

	// Full-screen non-interactive Lime-Green Heal Wash
	if (HealFlashBorder == nullptr)
	{
		HealFlashBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("HealFlashBorder"));
		HealFlashBorder->SetBrushColor(FLinearColor(0.45f, 1.0f, 0.15f, 1.0f));
		HealFlashBorder->SetVisibility(ESlateVisibility::Collapsed);
		HealFlashBorder->SetRenderOpacity(0.f);

		if (UCanvasPanelSlot* HealSlot = RootCanvas->AddChildToCanvas(HealFlashBorder))
		{
			HealSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
			HealSlot->SetOffsets(FMargin(0.f));
			HealSlot->SetZOrder(-1);
		}
	}

	// Bottom-Right Animated Drink Toast
	if (DrinkToastText == nullptr)
	{
		DrinkToastText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("DrinkToastText"));
		DrinkToastText->SetJustification(ETextJustify::Right);
		DrinkToastText->SetVisibility(ESlateVisibility::Collapsed);
		FSlateFontInfo Font = DrinkToastText->GetFont();
		Font.Size = 20;
		DrinkToastText->SetFont(Font);

		if (UCanvasPanelSlot* ToastSlot = RootCanvas->AddChildToCanvas(DrinkToastText))
		{
			ToastSlot->SetAnchors(FAnchors(1.f, 1.f, 1.f, 1.f));
			ToastSlot->SetAlignment(FVector2D(1.f, 1.f));
			ToastSlot->SetPosition(FVector2D(-28.f, -36.f));
			ToastSlot->SetAutoSize(true);
		}
	}
}

void USausageDeliveryHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (!BoundPlayerState.IsValid() || !BoundGameState.IsValid())
	{
		TryBindStateSources();
		RefreshScoreDisplay();
	}

	const APlayerController* PC = GetOwningPlayer();
	if (PC != nullptr && PC->IsLocalPlayerController() && (!BoundAttribute.IsValid() || BoundPawn.Get() != PC->GetPawn()))
	{
		TryBindLocalAttribute();
	}

	if (DamageFlashAlpha > 0.f && DamageFlashBorder != nullptr)
	{
		const float FadeRate = MaxDamageFlashOpacity / FMath::Max(0.05f, DamageFlashFadeDuration);
		DamageFlashAlpha = FMath::Max(0.f, DamageFlashAlpha - InDeltaTime * FadeRate);
		DamageFlashBorder->SetRenderOpacity(DamageFlashAlpha);
		if (DamageFlashAlpha <= 0.f)
		{
			DamageFlashBorder->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	if (HealFlashAlpha > 0.f && HealFlashBorder != nullptr)
	{
		const float HealFadeRate = MaxHealFlashOpacity / FMath::Max(0.05f, HealFlashFadeDuration);
		HealFlashAlpha = FMath::Max(0.f, HealFlashAlpha - InDeltaTime * HealFadeRate);
		HealFlashBorder->SetRenderOpacity(HealFlashAlpha);
		if (HealFlashAlpha <= 0.f)
		{
			HealFlashBorder->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	if (DrinkToastElapsed >= 0.f && DrinkToastText != nullptr)
	{
		DrinkToastElapsed += InDeltaTime;
		const float Alpha = FMath::Clamp(DrinkToastElapsed / FMath::Max(0.2f, DrinkToastDuration), 0.f, 1.f);
		const float SlideY = FMath::Lerp(24.f, -28.f, Alpha);
		DrinkToastText->SetRenderTranslation(FVector2D(0.f, SlideY));
		DrinkToastText->SetRenderOpacity(1.f - Alpha);
		if (Alpha >= 1.f)
		{
			DrinkToastElapsed = -1.f;
			DrinkToastText->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
}

void USausageDeliveryHUDWidget::NativeDestruct()
{
	if (UPlayerAttribute* Attr = BoundAttribute.Get())
	{
		Attr->OnDamageTaken.RemoveDynamic(this, &USausageDeliveryHUDWidget::HandleLocalDamageTaken);
	}
	if (AHuntOrDieCharacter* Char = BoundCharacter.Get())
	{
		Char->OnLocalDrinkFeedback.RemoveDynamic(this, &USausageDeliveryHUDWidget::HandleLocalDrinkFeedback);
	}
	if (AHuntOrDiePlayerState* PS = BoundPlayerState.Get())
	{
		PS->OnTeamChanged.RemoveDynamic(this, &USausageDeliveryHUDWidget::HandleTeamChanged);
		PS->OnDeliveredSausagesChanged.RemoveDynamic(this, &USausageDeliveryHUDWidget::HandlePlayerScoreChanged);
	}
	if (AHuntOrDieGameState* GS = BoundGameState.Get())
	{
		GS->OnTeamScoreChanged.RemoveDynamic(this, &USausageDeliveryHUDWidget::HandleTeamScoreChanged);
		GS->OnMatchStateChanged.RemoveDynamic(this, &USausageDeliveryHUDWidget::HandleMatchStateChanged);
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(AnnouncementHideTimerHandle);
	}

	Super::NativeDestruct();
}

void USausageDeliveryHUDWidget::TryBindStateSources()
{
	if (!BoundPlayerState.IsValid())
	{
		if (const APlayerController* PC = GetOwningPlayer())
		{
			if (AHuntOrDiePlayerState* PS = PC->GetPlayerState<AHuntOrDiePlayerState>())
			{
				BoundPlayerState = PS;
				PS->OnTeamChanged.AddUniqueDynamic(this, &USausageDeliveryHUDWidget::HandleTeamChanged);
				PS->OnDeliveredSausagesChanged.AddUniqueDynamic(this, &USausageDeliveryHUDWidget::HandlePlayerScoreChanged);
			}
		}
	}

	if (!BoundGameState.IsValid())
	{
		if (const UWorld* World = GetWorld())
		{
			if (AHuntOrDieGameState* GS = World->GetGameState<AHuntOrDieGameState>())
			{
				BoundGameState = GS;
				GS->OnTeamScoreChanged.AddUniqueDynamic(this, &USausageDeliveryHUDWidget::HandleTeamScoreChanged);
				GS->OnMatchStateChanged.AddUniqueDynamic(this, &USausageDeliveryHUDWidget::HandleMatchStateChanged);
			}
		}
	}
}

void USausageDeliveryHUDWidget::HandleTeamChanged(EHuntOrDieTeam NewTeam)
{
	RefreshScoreDisplay();
}

void USausageDeliveryHUDWidget::HandlePlayerScoreChanged(int32 NewDeliveredCount)
{
	RefreshScoreDisplay();
}

void USausageDeliveryHUDWidget::HandleTeamScoreChanged(EHuntOrDieTeam Team, int32 NewScore)
{
	RefreshScoreDisplay();
}

void USausageDeliveryHUDWidget::HandleMatchStateChanged()
{
	RefreshScoreDisplay();
}

void USausageDeliveryHUDWidget::TryBindLocalAttribute()
{
	if (UPlayerAttribute* OldAttr = BoundAttribute.Get())
	{
		OldAttr->OnDamageTaken.RemoveDynamic(this, &USausageDeliveryHUDWidget::HandleLocalDamageTaken);
	}
	if (AHuntOrDieCharacter* OldChar = BoundCharacter.Get())
	{
		OldChar->OnLocalDrinkFeedback.RemoveDynamic(this, &USausageDeliveryHUDWidget::HandleLocalDrinkFeedback);
	}
	BoundAttribute.Reset();
	BoundCharacter.Reset();
	BoundPawn.Reset();

	const APlayerController* PC = GetOwningPlayer();
	if (PC == nullptr || !PC->IsLocalPlayerController())
	{
		return;
	}

	if (APawn* Pawn = PC->GetPawn())
	{
		if (Pawn->IsLocallyControlled())
		{
			if (UPlayerAttribute* Attr = Pawn->FindComponentByClass<UPlayerAttribute>())
			{
				BoundAttribute = Attr;
				BoundPawn = Pawn;
				Attr->OnDamageTaken.AddUniqueDynamic(this, &USausageDeliveryHUDWidget::HandleLocalDamageTaken);
			}
			if (AHuntOrDieCharacter* Char = Cast<AHuntOrDieCharacter>(Pawn))
			{
				BoundCharacter = Char;
				Char->OnLocalDrinkFeedback.AddUniqueDynamic(this, &USausageDeliveryHUDWidget::HandleLocalDrinkFeedback);
			}
		}
	}
}

void USausageDeliveryHUDWidget::HandleLocalDamageTaken(float DamageAmount)
{
	if (DamageFlashBorder == nullptr || DamageAmount <= 0.f)
	{
		return;
	}

	const float ScaledOpacity = FMath::Clamp(0.25f + (DamageAmount / 50.f) * 0.13f, 0.25f, MaxDamageFlashOpacity);
	DamageFlashAlpha = FMath::Max(DamageFlashAlpha, ScaledOpacity);
	DamageFlashBorder->SetRenderOpacity(DamageFlashAlpha);
	DamageFlashBorder->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void USausageDeliveryHUDWidget::HandleLocalDrinkFeedback(EDrinkFeedbackType DrinkType, float Amount)
{
	if (DrinkType == EDrinkFeedbackType::Bluecow)
	{
		if (DrinkToastText != nullptr)
		{
			DrinkToastText->SetText(FText::FromString(FString::Printf(TEXT("+%d Stamina"), FMath::RoundToInt(Amount))));
			DrinkToastText->SetColorAndOpacity(FSlateColor(FLinearColor(0.25f, 0.85f, 1.0f, 1.f)));
			DrinkToastText->SetRenderTranslation(FVector2D(0.f, 24.f));
			DrinkToastText->SetRenderOpacity(1.f);
			DrinkToastText->SetVisibility(ESlateVisibility::HitTestInvisible);
			DrinkToastElapsed = 0.f;
		}
	}
	else if (DrinkType == EDrinkFeedbackType::Slime)
	{
		if (DrinkToastText != nullptr)
		{
			DrinkToastText->SetText(FText::FromString(FString::Printf(TEXT("+%d Health"), FMath::RoundToInt(Amount))));
			DrinkToastText->SetColorAndOpacity(FSlateColor(FLinearColor(0.45f, 1.0f, 0.15f, 1.f)));
			DrinkToastText->SetRenderTranslation(FVector2D(0.f, 24.f));
			DrinkToastText->SetRenderOpacity(1.f);
			DrinkToastText->SetVisibility(ESlateVisibility::HitTestInvisible);
			DrinkToastElapsed = 0.f;
		}
		if (HealFlashBorder != nullptr)
		{
			HealFlashAlpha = MaxHealFlashOpacity;
			HealFlashBorder->SetRenderOpacity(HealFlashAlpha);
			HealFlashBorder->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
	}
}

void USausageDeliveryHUDWidget::EnsureAnnouncementWidget()
{
	if (MatchAnnouncementText != nullptr || WidgetTree == nullptr)
	{
		return;
	}

	MatchAnnouncementText = Cast<UTextBlock>(GetWidgetFromName(TEXT("MatchAnnouncementText")));
	if (MatchAnnouncementText != nullptr)
	{
		return;
	}

	if (UCanvasPanel* RootCanvas = Cast<UCanvasPanel>(WidgetTree->RootWidget))
	{
		MatchAnnouncementText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("MatchAnnouncementText"));
		MatchAnnouncementText->SetJustification(ETextJustify::Center);
		MatchAnnouncementText->SetVisibility(ESlateVisibility::Collapsed);
		FSlateFontInfo BannerFont = MatchAnnouncementText->GetFont();
		BannerFont.Size = 36;
		MatchAnnouncementText->SetFont(BannerFont);
		MatchAnnouncementText->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.85f, 0.2f, 1.f)));

		if (UCanvasPanelSlot* BannerSlot = RootCanvas->AddChildToCanvas(MatchAnnouncementText))
		{
			BannerSlot->SetAnchors(FAnchors(0.5f, 0.18f, 0.5f, 0.18f));
			BannerSlot->SetAlignment(FVector2D(0.5f, 0.5f));
			BannerSlot->SetAutoSize(true);
		}
	}
}

void USausageDeliveryHUDWidget::HideOvertimeAnnouncement()
{
	if (MatchAnnouncementText != nullptr && (!BoundGameState.IsValid() || !BoundGameState->IsMatchOver()))
	{
		MatchAnnouncementText->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void USausageDeliveryHUDWidget::RefreshScoreDisplay()
{
	const EHuntOrDieTeam MyTeam = GetMyTeam();
	const int32 RemainingSec = BoundGameState.IsValid() ? BoundGameState->GetRemainingMatchSeconds() : 600;
	const int32 TargetScore = BoundGameState.IsValid() ? BoundGameState->GetTargetSausagesPerPlayer() : 5;
	const int32 OTCount = BoundGameState.IsValid() ? BoundGameState->GetOvertimeCount() : 0;
	const int32 Mins = RemainingSec / 60;
	const int32 Secs = RemainingSec % 60;
	const FString TimeStr = (OTCount > 0)
		? FString::Printf(TEXT("%02d:%02d (OT #%d)"), Mins, Secs, OTCount)
		: FString::Printf(TEXT("%02d:%02d"), Mins, Secs);

	if (MatchTimerText != nullptr)
	{
		MatchTimerText->SetText(FText::FromString(TimeStr));
		MatchTimerText->SetColorAndOpacity(FSlateColor(
			OTCount > 0 ? FLinearColor(0.84f, 0.68f, 0.20f, 1.f) : FLinearColor::White));
	}

	const bool bIsTeamB = (MyTeam == EHuntOrDieTeam::TeamB);
	const FString OwnTeamStr = bIsTeamB ? TEXT("Team B (You)") : TEXT("Team A (You)");
	const FString EnemyTeamStr = bIsTeamB ? TEXT("Team A") : TEXT("Team B");
	const int32 OwnScore = bIsTeamB ? GetTeamBScore() : GetTeamAScore();
	const int32 EnemyScore = bIsTeamB ? GetTeamAScore() : GetTeamBScore();

	if (OwnTeamNameText != nullptr)
	{
		OwnTeamNameText->SetText(FText::FromString(OwnTeamStr));
	}
	if (OwnTeamScoreText != nullptr)
	{
		OwnTeamScoreText->SetText(FText::FromString(FString::Printf(TEXT("%d / %d"), OwnScore, TargetScore)));
	}
	if (EnemyTeamNameText != nullptr)
	{
		EnemyTeamNameText->SetText(FText::FromString(EnemyTeamStr));
	}
	if (EnemyTeamScoreText != nullptr)
	{
		EnemyTeamScoreText->SetText(FText::FromString(FString::Printf(TEXT("%d / %d"), EnemyScore, TargetScore)));
	}

	if (MatchAnnouncementText != nullptr && BoundGameState.IsValid())
	{
		const FString& Announcement = BoundGameState->GetMatchAnnouncement();
		if (!Announcement.IsEmpty() && Announcement != LastAnnouncementDisplayed)
		{
			LastAnnouncementDisplayed = Announcement;
			MatchAnnouncementText->SetText(FText::FromString(Announcement));
			MatchAnnouncementText->SetVisibility(ESlateVisibility::Visible);

			if (BoundGameState->IsMatchOver())
			{
				MatchAnnouncementText->SetColorAndOpacity(FSlateColor(FLinearColor(0.25f, 0.95f, 0.35f, 1.f)));
				if (UWorld* World = GetWorld())
				{
					World->GetTimerManager().ClearTimer(AnnouncementHideTimerHandle);
				}
			}
			else
			{
				MatchAnnouncementText->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.8f, 0.15f, 1.f)));
				if (UWorld* World = GetWorld())
				{
					World->GetTimerManager().ClearTimer(AnnouncementHideTimerHandle);
					World->GetTimerManager().SetTimer(
						AnnouncementHideTimerHandle,
						this,
						&USausageDeliveryHUDWidget::HideOvertimeAnnouncement,
						5.0f,
						false
					);
				}
			}
		}
	}
}

EHuntOrDieTeam USausageDeliveryHUDWidget::GetMyTeam() const
{
	return BoundPlayerState.IsValid() ? BoundPlayerState->GetTeam() : EHuntOrDieTeam::None;
}

int32 USausageDeliveryHUDWidget::GetMyDeliveredSausages() const
{
	return BoundPlayerState.IsValid() ? BoundPlayerState->GetDeliveredSausages() : 0;
}

int32 USausageDeliveryHUDWidget::GetTeamAScore() const
{
	return BoundGameState.IsValid() ? BoundGameState->GetTeamScore(EHuntOrDieTeam::TeamA) : 0;
}

int32 USausageDeliveryHUDWidget::GetTeamBScore() const
{
	return BoundGameState.IsValid() ? BoundGameState->GetTeamScore(EHuntOrDieTeam::TeamB) : 0;
}
