#include "RadialWheelWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/BackgroundBlur.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Domain/Character/PlayerComponent/InventoryComponent/InventoryComponent.h"
#include "Domain/ItemManage/ItemData/Data/ItemDataAsset.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HuntOrDie.h"
#include "HuntOrDieCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "Styling/SlateBrush.h"

namespace
{
	FSlateBrush MakeWheelBrush(const FLinearColor& Fill, const FLinearColor& Outline, float Radius, float Width = 1.5f)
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

URadialWheelWidget::URadialWheelWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	EnsureDefaultSlotConfigs();
	if (USoundBase* InvSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Meusick/tommasomotteran-inventory-open-sound-effect-fantasy-game-ui-amp-book-pages-640957.tommasomotteran-inventory-open-sound-effect-fantasy-game-ui-amp-book-pages-640957")))
	{
		WheelOpenSound = InvSound;
		WheelSelectSound = InvSound;
	}
}

void URadialWheelWidget::EnsureDefaultSlotConfigs()
{
	if (SlotConfigs.Num() == NumWheelSlots)
	{
		return;
	}

	SlotConfigs.SetNum(NumWheelSlots);
	SlotConfigs[0].DefaultLabel = FText::FromString(TEXT("Axe"));
	SlotConfigs[0].MaxCapacity = 1;

	SlotConfigs[1].DefaultLabel = FText::FromString(TEXT("Spear"));
	SlotConfigs[1].MaxCapacity = 3;

	SlotConfigs[2].DefaultLabel = FText::FromString(TEXT("Meat"));
	SlotConfigs[2].MaxCapacity = 3;

	SlotConfigs[3].DefaultLabel = FText::FromString(TEXT("Sausage"));
	SlotConfigs[3].MaxCapacity = 3;

	SlotConfigs[4].DefaultLabel = FText::FromString(TEXT("Bluecow"));
	SlotConfigs[4].MaxCapacity = 3;

	SlotConfigs[5].DefaultLabel = FText::FromString(TEXT("Wodja"));
	SlotConfigs[5].MaxCapacity = 3;

	SlotConfigs[6].DefaultLabel = FText::FromString(TEXT("Slime"));
	SlotConfigs[6].MaxCapacity = 3;
}

TSharedRef<SWidget> URadialWheelWidget::RebuildWidget()
{
	EnsureDefaultSlotConfigs();

	if (WidgetTree != nullptr && WidgetTree->RootWidget == nullptr)
	{
		UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("WheelRootCanvas"));
		WidgetTree->RootWidget = RootCanvas;

		// Full-screen frosted background blur (only visible while Radial Wheel itself is Visible)
		UBackgroundBlur* FullscreenBlur = WidgetTree->ConstructWidget<UBackgroundBlur>(UBackgroundBlur::StaticClass(), TEXT("WheelFullscreenBlur"));
		FullscreenBlur->SetBlurStrength(10.f);
		UBorder* BlurTint = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		BlurTint->SetBrushColor(FLinearColor(0.02f, 0.02f, 0.04f, 0.35f));
		FullscreenBlur->SetContent(BlurTint);
		if (UCanvasPanelSlot* FullBlurSlot = RootCanvas->AddChildToCanvas(FullscreenBlur))
		{
			FullBlurSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
			FullBlurSlot->SetOffsets(FMargin(0.f));
		}

		constexpr float WheelSize = 1040.f;
		constexpr float HalfWheel = WheelSize * 0.5f;

		UCanvasPanel* WheelCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("WheelLocalCanvas"));
		if (UCanvasPanelSlot* WSlot = RootCanvas->AddChildToCanvas(WheelCanvas))
		{
			WSlot->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
			WSlot->SetAlignment(FVector2D(0.5f, 0.5f));
			WSlot->SetSize(FVector2D(WheelSize, WheelSize));
		}

		// Outer Frosted Ring
		UOverlay* RingOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
		UBorder* RingShadow = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		RingShadow->SetBrush(MakeWheelBrush(FLinearColor(0.f, 0.f, 0.f, 0.45f), FLinearColor::Transparent, HalfWheel, 0.f));
		RingShadow->SetRenderTranslation(FVector2D(4.f, 6.f));
		RingOverlay->AddChildToOverlay(RingShadow);

		UBackgroundBlur* RingBlur = WidgetTree->ConstructWidget<UBackgroundBlur>(UBackgroundBlur::StaticClass());
		RingBlur->SetBlurStrength(10.f);
		UBorder* RingBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		RingBorder->SetBrush(MakeWheelBrush(FrostedRingColor, FLinearColor(0.35f, 0.25f, 0.55f, 0.70f), HalfWheel, 2.0f));
		RingBlur->SetContent(RingBorder);
		if (UOverlaySlot* BlurSlot = RingOverlay->AddChildToOverlay(RingBlur))
		{
			BlurSlot->SetHorizontalAlignment(HAlign_Fill);
			BlurSlot->SetVerticalAlignment(VAlign_Fill);
		}
		if (UCanvasPanelSlot* RSlot = WheelCanvas->AddChildToCanvas(RingOverlay))
		{
			RSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
			RSlot->SetOffsets(FMargin(0.f));
		}

		// Center Circle (2x)
		UBorder* CenterCircle = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		CenterCircle->SetBrush(MakeWheelBrush(FLinearColor(0.04f, 0.04f, 0.07f, 0.92f), HighlightPurpleAccent, 190.f, 2.5f));
		CenterCircle->SetPadding(FMargin(24.f));
		CenterCircle->SetHorizontalAlignment(HAlign_Center);
		CenterCircle->SetVerticalAlignment(VAlign_Center);

		UVerticalBox* CenterVBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());

		CenterItemNameText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		CenterItemNameText->SetText(FText::FromString(TEXT("Select Item")));
		CenterItemNameText->SetJustification(ETextJustify::Center);
		CenterItemNameText->SetAutoWrapText(true);
		{
			FSlateFontInfo F = CenterItemNameText->GetFont();
			F.Size = 28;
			CenterItemNameText->SetFont(F);
		}
		CenterItemNameText->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		CenterVBox->AddChildToVerticalBox(CenterItemNameText);

		CenterCountText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		CenterCountText->SetText(FText::FromString(TEXT("0 / 0")));
		CenterCountText->SetJustification(ETextJustify::Center);
		{
			FSlateFontInfo F = CenterCountText->GetFont();
			F.Size = 26;
			CenterCountText->SetFont(F);
		}
		CenterCountText->SetColorAndOpacity(FSlateColor(FLinearColor(0.85f, 0.85f, 0.92f, 1.f)));
		if (UVerticalBoxSlot* CS = CenterVBox->AddChildToVerticalBox(CenterCountText))
		{
			CS->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
		}

		CenterHintText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		CenterHintText->SetText(FText::FromString(TEXT("Release Tab")));
		CenterHintText->SetJustification(ETextJustify::Center);
		{
			FSlateFontInfo F = CenterHintText->GetFont();
			F.Size = 18;
			CenterHintText->SetFont(F);
		}
		CenterHintText->SetColorAndOpacity(FSlateColor(FLinearColor(0.75f, 0.75f, 0.85f, 0.85f)));
		if (UVerticalBoxSlot* HS = CenterVBox->AddChildToVerticalBox(CenterHintText))
		{
			HS->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));
		}

		CenterCircle->SetContent(CenterVBox);
		if (UCanvasPanelSlot* CSlot = WheelCanvas->AddChildToCanvas(CenterCircle))
		{
			CSlot->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
			CSlot->SetAlignment(FVector2D(0.5f, 0.5f));
			CSlot->SetSize(FVector2D(380.f, 380.f));
		}

		// 7 Dedicated Clockwise Wedges (2x) starting at 12 o'clock (-90 deg)
		WedgeBorders.Reset();
		WedgeIcons.Reset();
		WedgeCounts.Reset();

		constexpr float WedgeRadius = 350.f;
		constexpr float WedgeSize = 172.f;

		for (int32 i = 0; i < NumWheelSlots; ++i)
		{
			const float AngleDeg = -90.f + (i * (360.f / static_cast<float>(NumWheelSlots)));
			const float AngleRad = FMath::DegreesToRadians(AngleDeg);
			const float PosX = HalfWheel + FMath::Cos(AngleRad) * WedgeRadius;
			const float PosY = HalfWheel + FMath::Sin(AngleRad) * WedgeRadius;

			UBorder* WedgeBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			WedgeBorder->SetBrush(MakeWheelBrush(FLinearColor(0.10f, 0.10f, 0.15f, 0.86f), FLinearColor(0.32f, 0.30f, 0.42f, 0.75f), 24.f, 2.0f));
			WedgeBorder->SetPadding(FMargin(12.f));

			UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			WedgeBorder->SetHorizontalAlignment(HAlign_Center);
			WedgeBorder->SetVerticalAlignment(VAlign_Center);
			WedgeBorder->SetContent(Row);

			USizeBox* IconBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			IconBox->SetWidthOverride(96.f);
			IconBox->SetHeightOverride(96.f);
			UImage* IconImg = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
			IconImg->SetVisibility(ESlateVisibility::Collapsed);
			IconBox->AddChild(IconImg);
			if (UHorizontalBoxSlot* IS = Row->AddChildToHorizontalBox(IconBox))
			{
				IS->SetHorizontalAlignment(HAlign_Center);
				IS->SetVerticalAlignment(VAlign_Center);
			}

			UTextBlock* CountText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			CountText->SetText(FText::GetEmpty());
			CountText->SetVisibility(ESlateVisibility::Collapsed);
			CountText->SetColorAndOpacity(FSlateColor(HighlightYellowAccent));
			{
				FSlateFontInfo CF = CountText->GetFont();
				CF.Size = 13;
				CountText->SetFont(CF);
			}
			if (UHorizontalBoxSlot* CS = Row->AddChildToHorizontalBox(CountText))
			{
				CS->SetHorizontalAlignment(HAlign_Center);
				CS->SetVerticalAlignment(VAlign_Center);
				CS->SetPadding(FMargin(4.f, 0.f, 0.f, 0.f));
			}

			if (UCanvasPanelSlot* WedgeSlot = WheelCanvas->AddChildToCanvas(WedgeBorder))
			{
				WedgeSlot->SetPosition(FVector2D(PosX, PosY));
				WedgeSlot->SetAlignment(FVector2D(0.5f, 0.5f));
				WedgeSlot->SetSize(FVector2D(WedgeSize, WedgeSize));
			}

			WedgeBorders.Add(WedgeBorder);
			WedgeIcons.Add(IconImg);
			WedgeCounts.Add(CountText);
		}
	}

	return Super::RebuildWidget();
}

void URadialWheelWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::Collapsed);
	if (APlayerController* PC = GetOwningPlayer())
	{
		if (PC->IsLocalPlayerController())
		{
			BindToPawn(PC->GetPawn());
		}
	}
}

void URadialWheelWidget::NativeDestruct()
{
	if (UInventoryComponent* Inv = BoundInventory.Get())
	{
		Inv->OnInventoryUpdated.RemoveDynamic(this, &URadialWheelWidget::HandleInventoryUpdated);
	}
	Super::NativeDestruct();
}

void URadialWheelWidget::BindToPawn(APawn* NewPawn)
{
	if (UInventoryComponent* OldInv = BoundInventory.Get())
	{
		OldInv->OnInventoryUpdated.RemoveDynamic(this, &URadialWheelWidget::HandleInventoryUpdated);
	}
	BoundInventory.Reset();

	const APlayerController* OwningPC = GetOwningPlayer();
	if (NewPawn != nullptr && NewPawn->IsLocallyControlled() && OwningPC != nullptr && OwningPC->GetPawn() == NewPawn)
	{
		if (UInventoryComponent* NewInv = NewPawn->FindComponentByClass<UInventoryComponent>())
		{
			BoundInventory = NewInv;
			NewInv->OnInventoryUpdated.AddUniqueDynamic(this, &URadialWheelWidget::HandleInventoryUpdated);
			UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] RadialWheel BoundToLocalPawn: Pawn='%s', Inv='%s'"),
				*GetNameSafe(NewPawn), *GetNameSafe(NewInv));
		}
	}

	RefreshWheelSlots();
}

void URadialWheelWidget::HandleInventoryUpdated()
{
	RefreshWheelSlots();
}

void URadialWheelWidget::OpenWheel()
{
	if (APlayerController* PC = GetOwningPlayer())
	{
		if (!BoundInventory.IsValid() && PC->GetPawn() != nullptr && PC->GetPawn()->IsLocallyControlled())
		{
			BindToPawn(PC->GetPawn());
		}

		int32 VPX = 0, VPY = 0;
		PC->GetViewportSize(VPX, VPY);
		if (VPX > 0 && VPY > 0)
		{
			PC->SetMouseLocation(VPX / 2, VPY / 2);
		}
	}

	RefreshWheelSlots();
	HoveredSlotIndex = INDEX_NONE;
	UpdateWedgeHighlights();
	SetVisibility(ESlateVisibility::Visible);
	if (WheelOpenSound != nullptr)
	{
		UGameplayStatics::PlaySound2D(this, WheelOpenSound, 0.85f);
	}
}

void URadialWheelWidget::CloseWheel(bool bActivateHovered)
{
	SetVisibility(ESlateVisibility::Collapsed);
	if (bActivateHovered)
	{
		ConfirmHoveredSlot();
	}
}

void URadialWheelWidget::ConfirmHoveredSlot()
{
	if (HoveredSlotIndex < 0 || HoveredSlotIndex >= NumWheelSlots)
	{
		return;
	}

	if (APlayerController* PC = GetOwningPlayer())
	{
		if (AHuntOrDieCharacter* Char = Cast<AHuntOrDieCharacter>(PC->GetPawn()))
		{
			if (Char->IsLocallyControlled())
			{
				if (WheelSelectSound != nullptr)
				{
					UGameplayStatics::PlaySound2D(this, WheelSelectSound, 0.85f);
				}
				UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] RadialWheel Release-Select: Slot=%d"), HoveredSlotIndex);
				Char->ActivateWheelSlot(HoveredSlotIndex);
			}
		}
	}
}

void URadialWheelWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (GetVisibility() != ESlateVisibility::Visible)
	{
		return;
	}

	APlayerController* PC = GetOwningPlayer();
	if (PC == nullptr)
	{
		return;
	}

	float MouseX = 0.f, MouseY = 0.f;
	int32 VPX = 0, VPY = 0;
	if (!PC->GetMousePosition(MouseX, MouseY))
	{
		return;
	}
	PC->GetViewportSize(VPX, VPY);
	if (VPX <= 0 || VPY <= 0)
	{
		return;
	}

	const float DX = MouseX - (VPX * 0.5f);
	const float DY = MouseY - (VPY * 0.5f);
	if (DX * DX + DY * DY < 28.f * 28.f)
	{
		return;
	}

	// NumWheelSlots wedges clockwise from 12 o'clock, shifted by half a sector
	float AngleRad = FMath::Atan2(DX, -DY);
	if (AngleRad < 0.f)
	{
		AngleRad += 2.f * PI;
	}
	const float SectorAngle = (2.f * PI) / static_cast<float>(NumWheelSlots);
	float Shifted = AngleRad + (SectorAngle * 0.5f);
	if (Shifted >= 2.f * PI)
	{
		Shifted -= 2.f * PI;
	}
	const int32 NewIndex = FMath::Clamp(FMath::FloorToInt(Shifted / SectorAngle), 0, NumWheelSlots - 1);

	if (NewIndex != HoveredSlotIndex)
	{
		HoveredSlotIndex = NewIndex;
		if (HoverSound != nullptr)
		{
			UGameplayStatics::PlaySound2D(this, HoverSound, 0.65f);
		}
		UpdateWedgeHighlights();
	}
}

void URadialWheelWidget::RefreshWheelSlots()
{
	EnsureDefaultSlotConfigs();
	const UInventoryComponent* Inv = BoundInventory.Get();
	const TArray<FInventorySlot>* Slots = Inv ? &Inv->GetSlots() : nullptr;

	int32 OccupiedCount = 0;
	for (int32 i = 0; i < NumWheelSlots; ++i)
	{
		const bool bHasItem = (Slots != nullptr && Slots->IsValidIndex(i) && !(*Slots)[i].IsEmpty());
		if (bHasItem)
		{
			++OccupiedCount;
		}

		UTexture2D* IconToShow = (bHasItem && (*Slots)[i].ItemData->Icon != nullptr)
			? (*Slots)[i].ItemData->Icon.Get()
			: (SlotConfigs.IsValidIndex(i) ? SlotConfigs[i].DefaultIcon.Get() : nullptr);

		if (WedgeIcons.IsValidIndex(i) && WedgeIcons[i] != nullptr)
		{
			if (IconToShow != nullptr)
			{
				WedgeIcons[i]->SetBrushFromTexture(IconToShow);
				WedgeIcons[i]->SetVisibility(ESlateVisibility::Visible);
				WedgeIcons[i]->SetOpacity(bHasItem ? 1.0f : 0.4f);
			}
			else
			{
				WedgeIcons[i]->SetVisibility(ESlateVisibility::Collapsed);
			}
		}

		if (WedgeCounts.IsValidIndex(i) && WedgeCounts[i] != nullptr)
		{
			WedgeCounts[i]->SetText(FText::GetEmpty());
			WedgeCounts[i]->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] RadialWheel Refresh: Inv='%s', OccupiedSlots=%d"),
		*GetNameSafe(Inv), OccupiedCount);

	UpdateWedgeHighlights();
}

void URadialWheelWidget::UpdateWedgeHighlights()
{
	EnsureDefaultSlotConfigs();
	const UInventoryComponent* Inv = BoundInventory.Get();
	const TArray<FInventorySlot>* Slots = Inv ? &Inv->GetSlots() : nullptr;

	for (int32 i = 0; i < NumWheelSlots; ++i)
	{
		if (!WedgeBorders.IsValidIndex(i) || WedgeBorders[i] == nullptr)
		{
			continue;
		}

		const bool bHovered = (i == HoveredSlotIndex);
		if (bHovered)
		{
			WedgeBorders[i]->SetBrush(MakeWheelBrush(
				FLinearColor(0.24f, 0.16f, 0.36f, 0.94f),
				HighlightYellowAccent,
				14.f,
				2.5f));
			WedgeBorders[i]->SetRenderScale(FVector2D(1.12f, 1.12f));
		}
		else
		{
			WedgeBorders[i]->SetBrush(MakeWheelBrush(
				FLinearColor(0.10f, 0.10f, 0.15f, 0.86f),
				FLinearColor(0.32f, 0.30f, 0.42f, 0.75f),
				14.f,
				1.5f));
			WedgeBorders[i]->SetRenderScale(FVector2D(1.0f, 1.0f));
		}
	}

	if (CenterItemNameText != nullptr && CenterCountText != nullptr)
	{
		if (HoveredSlotIndex >= 0 && HoveredSlotIndex < NumWheelSlots)
		{
			const bool bHasItem = (Slots != nullptr && Slots->IsValidIndex(HoveredSlotIndex) && !(*Slots)[HoveredSlotIndex].IsEmpty());
			const int32 CurQty = bHasItem ? (*Slots)[HoveredSlotIndex].Quantity : 0;
			const int32 MaxQty = bHasItem
				? (*Slots)[HoveredSlotIndex].MaxStackSize
				: (SlotConfigs.IsValidIndex(HoveredSlotIndex) ? SlotConfigs[HoveredSlotIndex].MaxCapacity : 3);

			FText DisplayNameText = SlotConfigs.IsValidIndex(HoveredSlotIndex) ? SlotConfigs[HoveredSlotIndex].DefaultLabel : FText::FromString(TEXT("Empty"));
			if (bHasItem)
			{
				const UItemDataAsset* Item = (*Slots)[HoveredSlotIndex].ItemData;
				if (!Item->DisplayName.IsEmpty())
				{
					DisplayNameText = Item->DisplayName;
				}
			}

			CenterItemNameText->SetText(DisplayNameText);
			CenterItemNameText->SetColorAndOpacity(FSlateColor(bHasItem ? HighlightYellowAccent : FLinearColor(0.75f, 0.75f, 0.85f, 1.f)));
			CenterCountText->SetText(FText::FromString(FString::Printf(TEXT("%d / %d"), CurQty, MaxQty)));
			CenterCountText->SetColorAndOpacity(FSlateColor(bHasItem ? FLinearColor(0.35f, 0.92f, 0.55f, 1.f) : FLinearColor(0.70f, 0.70f, 0.82f, 1.f)));
		}
		else
		{
			CenterItemNameText->SetText(FText::FromString(TEXT("Select Item")));
			CenterItemNameText->SetColorAndOpacity(FSlateColor(FLinearColor(0.82f, 0.82f, 0.90f, 1.f)));
			CenterCountText->SetText(FText::FromString(TEXT("0 / 0")));
			CenterCountText->SetColorAndOpacity(FSlateColor(FLinearColor(0.70f, 0.70f, 0.82f, 1.f)));
		}
	}
}
