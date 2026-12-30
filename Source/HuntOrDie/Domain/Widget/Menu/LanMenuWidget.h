#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "Domain/Network/HuntOrDieSessionSubsystem.h"
#include "LanMenuWidget.generated.h"

class AMenuGameState;
class UAudioComponent;
class UBackgroundBlur;
class UBorder;
class UCanvasPanel;
class UCircularThrobber;
class UEditableTextBox;
class UFont;
class UHorizontalBox;
class UOverlay;
class UScrollBox;
class USlider;
class USoundBase;
class UTextBlock;
class UTexture2D;
class UTutorialWidget;
class UVerticalBox;
class UWidget;

UENUM(BlueprintType)
enum class EMenuTab : uint8
{
	None,
	CreateGame,
	JoinGame,
	Lobby,
	Settings,
	Credits
};

/** Button subclass carrying the discovered LAN session index for click-to-join. */
UCLASS()
class HUNTORDIE_API ULanSessionJoinButton : public UButton
{
	GENERATED_BODY()

public:
	int32 SessionIndex = INDEX_NONE;

	DECLARE_DELEGATE_OneParam(FOnJoinSessionClicked, int32);
	FOnJoinSessionClicked OnJoinSessionClicked;

	void InitSessionButton(int32 InSessionIndex);

protected:
	UFUNCTION()
	void HandleClicked();
};

/** Tactile 3D matte glass button with hover sound, downward nudge, press tint, and active-tab highlight. */
UCLASS()
class HUNTORDIE_API UHuntOrDieMenuButton : public UButton
{
	GENERATED_BODY()

public:
	void ConfigureTactileButton(USoundBase* InHoverSound, const FLinearColor& InBaseTint, const FLinearColor& InPressedTint);
	void SetActiveState(bool bIsActive, const FLinearColor& ActiveHighlightTint);

protected:
	UPROPERTY(Transient)
	TObjectPtr<USoundBase> HoverSoundAsset = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> ClickSoundAsset = nullptr;

	FLinearColor NormalTint = FLinearColor(0.14f, 0.12f, 0.22f, 0.92f);
	FLinearColor BaseTint = FLinearColor(0.14f, 0.12f, 0.22f, 0.92f);
	FLinearColor PressedTint = FLinearColor(0.08f, 0.06f, 0.14f, 0.98f);

	UFUNCTION()
	void OnButtonHovered();

	UFUNCTION()
	void OnButtonUnhovered();

	UFUNCTION()
	void OnButtonPressed();

	UFUNCTION()
	void OnButtonReleased();

	UFUNCTION()
	void OnButtonClicked();
};

/**
 * Redesigned single-screen, animated frosted-glass LAN Menu widget.
 * Transparent background for live 3D map/camera behind it.
 */
UCLASS()
class HUNTORDIE_API ULanMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	ULanMenuWidget(const FObjectInitializer& ObjectInitializer);

	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual void NativeDestruct() override;

	/** Called by AMenuPlayerController when either player cancels out of the lobby. */
	void HandleLobbyCanceledByServer();

	/** Exposed hover sound slot so designers can assign any USoundBase asset in WBP_Menu. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Menu|Style")
	TObjectPtr<USoundBase> HoverSound = nullptr;

	/** Full-screen background image rendered behind the frosted-glass Main Menu panels. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Menu|Style")
	TObjectPtr<UTexture2D> MenuBackgroundTexture = nullptr;

	/** Exposed Persian font slot for localized messages (e.g., Stay Alive! / death screen). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Menu|Style")
	TObjectPtr<UFont> PersianFont = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Menu|Style")
	FLinearColor FrostedSurfaceColor = FLinearColor(0.05f, 0.05f, 0.08f, 0.78f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Menu|Style")
	FLinearColor PrimaryPurpleAccent = FLinearColor(0.36f, 0.20f, 0.58f, 0.92f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Menu|Style")
	FLinearColor WarningYellowAccent = FLinearColor(0.76f, 0.62f, 0.18f, 0.95f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Menu|Style")
	FLinearColor DangerRedAccent = FLinearColor(0.65f, 0.17f, 0.20f, 0.95f);

protected:
	// Left Navigation Buttons
	UPROPERTY(Transient) TObjectPtr<UHuntOrDieMenuButton> NavCreateButton;
	UPROPERTY(Transient) TObjectPtr<UHuntOrDieMenuButton> NavJoinButton;
	UPROPERTY(Transient) TObjectPtr<UHuntOrDieMenuButton> NavSettingsButton;
	UPROPERTY(Transient) TObjectPtr<UHuntOrDieMenuButton> NavCreditsButton;
	UPROPERTY(Transient) TObjectPtr<UHuntOrDieMenuButton> NavTutorialButton;
	UPROPERTY(Transient) TObjectPtr<UHuntOrDieMenuButton> NavExitButton;

	// Right-Side Animated Sub-Panel Host
	UPROPERTY(Transient) TObjectPtr<UBorder> RightPanelFrame;
	UPROPERTY(Transient) TObjectPtr<UOverlay> RightPanelContentOverlay;
	UPROPERTY(Transient) TObjectPtr<UWidget> CreateGamePanel;
	UPROPERTY(Transient) TObjectPtr<UWidget> JoinGamePanel;
	UPROPERTY(Transient) TObjectPtr<UWidget> LobbyPanel;
	UPROPERTY(Transient) TObjectPtr<UWidget> SettingsPanel;
	UPROPERTY(Transient) TObjectPtr<UWidget> CreditsPanel;
	UPROPERTY(Transient) TObjectPtr<UTutorialWidget> TutorialOverlay;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> MenuMusicComponent;

	// Create Game Panel Widgets
	UPROPERTY(Transient) TObjectPtr<UTextBlock> HostIPNoteText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> HostIPValueText;
	UPROPERTY(Transient) TObjectPtr<UHuntOrDieMenuButton> CopyHostIPButton;
	UPROPERTY(Transient) TObjectPtr<UEditableTextBox> CreateTeamNameInput;
	UPROPERTY(Transient) TObjectPtr<UHuntOrDieMenuButton> MaxPlayersButton;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> MaxPlayersLabel;
	UPROPERTY(Transient) TObjectPtr<UHuntOrDieMenuButton> HostStartButton;
	UPROPERTY(Transient) TObjectPtr<UCircularThrobber> HostWaitingSpinner;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> CreateStatusText;

	// Join Game Panel Widgets
	UPROPERTY(Transient) TObjectPtr<UEditableTextBox> JoinTeamNameInput;
	UPROPERTY(Transient) TObjectPtr<UEditableTextBox> DirectIPInput;
	UPROPERTY(Transient) TObjectPtr<UHuntOrDieMenuButton> PasteIPButton;
	UPROPERTY(Transient) TObjectPtr<UHuntOrDieMenuButton> DirectConnectButton;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> DirectIPValidationText;
	UPROPERTY(Transient) TObjectPtr<UHuntOrDieMenuButton> RefreshJoinButton;
	UPROPERTY(Transient) TObjectPtr<UScrollBox> SessionsScrollBox;
	UPROPERTY(Transient) TObjectPtr<UOverlay> JoinLoadingOverlay;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> JoinLoadingText;

	// Lobby Panel Widgets
	UPROPERTY(Transient) TObjectPtr<UTextBlock> LobbyTeam1Text;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> LobbyTeam2Text;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> LobbyJoinedBannerText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> LobbyCountdownText;
	UPROPERTY(Transient) TObjectPtr<UHuntOrDieMenuButton> LobbyReadyButton;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> LobbyReadyButtonLabel;
	UPROPERTY(Transient) TObjectPtr<UHuntOrDieMenuButton> LobbyCancelButton;

	// Settings Panel Widgets
	UPROPERTY(Transient) TObjectPtr<USlider> VolumeSlider;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> VolumeValueText;
	UPROPERTY(Transient) TObjectPtr<UHuntOrDieMenuButton> QualityLowButton;
	UPROPERTY(Transient) TObjectPtr<UHuntOrDieMenuButton> QualityMedButton;
	UPROPERTY(Transient) TObjectPtr<UHuntOrDieMenuButton> QualityEpicButton;
	UPROPERTY(Transient) TObjectPtr<UOverlay> QualityConfirmOverlay;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SettingsStatusText;

	TWeakObjectPtr<AMenuGameState> BoundMenuGameState;

	EMenuTab ActiveTab = EMenuTab::None;
	EMenuTab PendingTab = EMenuTab::None;
	float PanelFadeAlpha = 0.f;
	bool bFadingOut = false;

	int32 SelectedMaxPlayers = 2;
	int32 PendingQualityLevel = 2;
	bool bLocalPlayerReady = false;
	bool bShowingJoinLoader = false;
	float JoinLoaderRemaining = 0.f;
	FString PendingDirectJoinIP;
	int32 PendingDirectJoinSessionIndex = INDEX_NONE;

	// Helpers to build consistent frosted cards, inputs & tactile buttons
	UWidget* WrapWithFrostedCard(UWidget* InnerContent, const FLinearColor& BorderColor, float CornerRadius = 10.f, FMargin InPadding = FMargin(16.f));
	UHuntOrDieMenuButton* CreateTactileButton(const FString& LabelText, const FLinearColor& AccentColor, int32 FontSize = 13, FVector2D MinSize = FVector2D(0.f, 42.f));
	UTextBlock* CreateStyledText(const FString& Text, int32 FontSize, const FLinearColor& Color = FLinearColor::White, ETextJustify::Type Justify = ETextJustify::Left);
	UEditableTextBox* CreateStyledInputBox(int32 FontSize = 13);

	void BuildLeftNavigation(UCanvasPanel* RootCanvas);
	void BuildRightPanelHost(UCanvasPanel* RootCanvas);
	UWidget* BuildCreateGamePanel();
	UWidget* BuildJoinGamePanel();
	UWidget* BuildLobbyPanel();
	UWidget* BuildSettingsPanel();
	UWidget* BuildCreditsPanel();

	void SwitchToTab(EMenuTab NewTab);
	void ApplyTabVisibility(EMenuTab Tab);
	void UpdateNavActiveStates(EMenuTab HighlightTab);

	UFUNCTION() void OnNavCreateClicked();
	UFUNCTION() void OnNavJoinClicked();
	UFUNCTION() void OnNavSettingsClicked();
	UFUNCTION() void OnNavCreditsClicked();
	UFUNCTION() void OnNavTutorialClicked();
	UFUNCTION() void OnTutorialBackClicked();
	UFUNCTION() void OnBackButtonClicked();
	UFUNCTION() void OnOpenSurvivalAssetLink();
	UFUNCTION() void OnOpenAnimalAssetLink();

	UFUNCTION() void OnCopyHostIPClicked();
	UFUNCTION() void OnPasteIPClicked();
	UFUNCTION() void OnCreateTeamNameChanged(const FText& NewText);
	UFUNCTION() void OnJoinTeamNameChanged(const FText& NewText);
	UFUNCTION() void OnMaxPlayersClicked();
	UFUNCTION() void OnHostStartClicked();
	UFUNCTION() void OnRefreshClicked();
	UFUNCTION() void OnDirectConnectClicked();

	UFUNCTION() void OnLobbyReadyClicked();
	UFUNCTION() void OnLobbyCancelClicked();

	UFUNCTION() void OnVolumeChanged(float NewValue);
	UFUNCTION() void OnQualityLowClicked();
	UFUNCTION() void OnQualityMedClicked();
	UFUNCTION() void OnQualityEpicClicked();
	UFUNCTION() void OnQualityConfirmYes();
	UFUNCTION() void OnQualityConfirmNo();

	UFUNCTION() void HandleSessionsFound(const TArray<FHuntOrDieLanSessionInfo>& Sessions);
	UFUNCTION() void HandleStatusChanged(const FString& StatusMessage);
	UFUNCTION() void HandleLobbyStateUpdated();

	void TryBindMenuGameState();
	void RefreshLobbyView();
	void HandleJoinSessionRowClicked(int32 SessionIndex);
	bool ValidateIPv4WithOptionalPort(const FString& RawIP, bool bShowFeedback);
	void BeginValidatedJoin(const FString& RawIP, int32 SessionIndex);
	void ExecutePendingJoinAfterLoader();
	void OpenQualityConfirmation(int32 QualityLevel);
	UHuntOrDieSessionSubsystem* GetSessionSubsystem() const;
	void UpdateMaxPlayersLabel();
};
