#include "SausageDeliveryHUDWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Domain/Team/HuntOrDieGameState.h"
#include "Domain/Team/HuntOrDiePlayerState.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

TSharedRef<SWidget> USausageDeliveryHUDWidget::RebuildWidget()
{
	if (WidgetTree != nullptr && WidgetTree->RootWidget == nullptr)
	{
		UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("ScoreHUDRoot"));
		WidgetTree->RootWidget = RootCanvas;

		UBorder* Box = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ScoreBox"));
		Box->SetBrushColor(FLinearColor(0.02f, 0.02f, 0.04f, 0.65f));
		Box->SetPadding(FMargin(12.f, 8.f));
		if (UCanvasPanelSlot* BoxSlot = RootCanvas->AddChildToCanvas(Box))
		{
			BoxSlot->SetAnchors(FAnchors(1.f, 0.f, 1.f, 0.f));
			BoxSlot->SetAlignment(FVector2D(1.f, 0.f));
			BoxSlot->SetPosition(FVector2D(-20.f, 20.f));
			BoxSlot->SetAutoSize(true);
		}

		ScoreSummaryText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ScoreSummaryText"));
		ScoreSummaryText->SetText(FText::FromString(TEXT("Team: -- | You: 0 | Team A: 0 | Team B: 0")));
		Box->SetContent(ScoreSummaryText);
	}

	return Super::RebuildWidget();
}

void USausageDeliveryHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (ScoreSummaryText == nullptr)
	{
		ScoreSummaryText = Cast<UTextBlock>(GetWidgetFromName(TEXT("ScoreSummaryText")));
	}
	if (ScoreSummaryText == nullptr)
	{
		ScoreSummaryText = Cast<UTextBlock>(GetWidgetFromName(TEXT("DeliveredCountText")));
	}

	EnsureAnnouncementWidget();
	TryBindStateSources();
	RefreshScoreDisplay();
}

void USausageDeliveryHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (!BoundPlayerState.IsValid() || !BoundGameState.IsValid())
	{
		TryBindStateSources();
		RefreshScoreDisplay();
	}
}

void USausageDeliveryHUDWidget::NativeDestruct()
{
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
	if (ScoreSummaryText == nullptr)
	{
		return;
	}

	const EHuntOrDieTeam MyTeam = GetMyTeam();
	const FString TeamLabel = (MyTeam == EHuntOrDieTeam::TeamA) ? TEXT("Team A")
		: (MyTeam == EHuntOrDieTeam::TeamB ? TEXT("Team B") : TEXT("None"));

	const int32 RemainingSec = BoundGameState.IsValid() ? BoundGameState->GetRemainingMatchSeconds() : 600;
	const int32 TargetPerPlayer = BoundGameState.IsValid() ? BoundGameState->GetTargetSausagesPerPlayer() : 15;
	const int32 OTCount = BoundGameState.IsValid() ? BoundGameState->GetOvertimeCount() : 0;
	const int32 Mins = RemainingSec / 60;
	const int32 Secs = RemainingSec % 60;
	const FString TimeStr = (OTCount > 0)
		? FString::Printf(TEXT("%02d:%02d (OT #%d)"), Mins, Secs, OTCount)
		: FString::Printf(TEXT("%02d:%02d"), Mins, Secs);

	ScoreSummaryText->SetText(FText::FromString(FString::Printf(
		TEXT("Time: %s | Your Team: %s | Your Sausages: %d / %d | Team A: %d | Team B: %d"),
		*TimeStr,
		*TeamLabel,
		GetMyDeliveredSausages(),
		TargetPerPlayer,
		GetTeamAScore(),
		GetTeamBScore()
	)));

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
