#pragma once

#include "CoreMinimal.h"
#include "Domain/Team/TeamTypes.h"
#include "GameFramework/Actor.h"
#include "SausageDeliveryBasket.generated.h"

class AHuntOrDieCharacter;
class UBoxComponent;
class UItemDataAsset;
class UPrimitiveComponent;
class USceneComponent;
class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnDeliveredCountChanged, int32, NewDeliveredCount);

/**
 * Replicated delivery basket that accepts sausages from overlapping players
 * when they have a sausage selected and press Interact (E).
 */
UCLASS()
class HUNTORDIE_API ASausageDeliveryBasket : public AActor
{
	GENERATED_BODY()

public:
	ASausageDeliveryBasket();

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Returns true if ItemData represents a deliverable sausage. */
	UFUNCTION(BlueprintPure, Category = "Delivery")
	bool IsSausageItemData(const UItemDataAsset* ItemData) const;

	/** Returns true if Character is currently overlapping InteractionTrigger. */
	UFUNCTION(BlueprintPure, Category = "Delivery")
	bool IsCharacterInRange(const AHuntOrDieCharacter* Character) const;

	/** Attempts to deliver 1 sausage from Character on the server. Returns amount delivered. */
	UFUNCTION(BlueprintCallable, Category = "Delivery")
	int32 TryDeliverSausageServer(AHuntOrDieCharacter* Character);

	UFUNCTION(BlueprintPure, Category = "Delivery")
	int32 GetDeliveredSausageCount() const { return DeliveredSausageCount; }

	UFUNCTION(BlueprintPure, Category = "Delivery|Team")
	EHuntOrDieTeam GetBasketTeam() const { return BasketTeam; }

	UFUNCTION(BlueprintPure, Category = "Delivery|Feedback")
	const FText& GetWrongTeamMessage() const { return WrongTeamMessage; }

	/** Returns true if Character belongs to this basket's team (or BasketTeam is None). */
	UFUNCTION(BlueprintPure, Category = "Delivery|Team")
	bool IsSameTeam(const AHuntOrDieCharacter* Character) const;

	UPROPERTY(BlueprintAssignable, Category = "Delivery|Events")
	FOnDeliveredCountChanged OnDeliveredCountChanged;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> BasketMesh;

	/** Trigger box detecting when players enter or leave delivery range. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> InteractionTrigger;

	/** Team that owns this basket (editable per-instance in the level Details panel). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Delivery|Team")
	EHuntOrDieTeam BasketTeam = EHuntOrDieTeam::TeamA;

	/** Feedback message shown to players who approach or try to deliver at an opposing team's basket. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Delivery|Feedback")
	FText WrongTeamMessage = NSLOCTEXT("SausageDelivery", "WrongTeamBasket", "Not your team's basket!");

	/** Optional explicit sausage ItemDataAsset (e.g., DA_Sausage). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Delivery")
	TObjectPtr<UItemDataAsset> SausageItemData = nullptr;

	/** Fallback ItemID matched when SausageItemData is not explicitly assigned. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Delivery")
	FName SausageItemID = FName(TEXT("Sausage"));

	/** Total number of sausages delivered to this basket (replicated). */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_DeliveredSausageCount, Category = "Delivery")
	int32 DeliveredSausageCount = 0;

	UFUNCTION()
	void OnRep_DeliveredSausageCount();

	UFUNCTION()
	void OnTriggerBeginOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult
	);

	UFUNCTION()
	void OnTriggerEndOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex
	);
};
