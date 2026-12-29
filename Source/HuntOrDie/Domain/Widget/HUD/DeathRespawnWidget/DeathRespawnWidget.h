#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DeathRespawnWidget.generated.h"

class UTextBlock;

/**
 * Centered death & respawn countdown overlay widget.
 * Displays "تو مردی!" with a 3..0 countdown, then briefly "زنده شدی، ادامه بده!".
 */
UCLASS()
class HUNTORDIE_API UDeathRespawnWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;

	UFUNCTION(BlueprintCallable, Category = "DeathUI")
	void ShowDeathCountdown(int32 SecondsRemaining);

	UFUNCTION(BlueprintCallable, Category = "DeathUI")
	void ShowRespawnedMessage();

	UFUNCTION(BlueprintCallable, Category = "DeathUI")
	void HideDeathScreen();

protected:
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CountdownText;
};
