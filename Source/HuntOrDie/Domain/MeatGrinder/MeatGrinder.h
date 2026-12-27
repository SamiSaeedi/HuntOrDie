#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MeatGrinder.generated.h"

class UArrowComponent;
class UBoxComponent;
class UItemDataAsset;
class UPrimitiveComponent;
class USceneComponent;
class UStaticMeshComponent;
class APickupable;

/**
 * Replicated, collision-driven meat grinder that converts dropped/thrown RawMeat
 * pickups into Sausage pickups on the server.
 */
UCLASS()
class HUNTORDIE_API AMeatGrinder : public AActor
{
	GENERATED_BODY()

public:
	AMeatGrinder();

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> GrinderMesh;

	/** Top/intake trigger box that catches dropped or thrown raw meat pickups. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> InputHopperCollision;

	/** Exit chute transform where processed sausages are spawned. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UArrowComponent> OutputSpawnPoint;

	/** Expected raw meat ItemDataAsset (e.g., DA_Meat). If null, accepts ARawMeat actors. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grinder")
	TObjectPtr<UItemDataAsset> RawMeatItemData = nullptr;

	/** Number of raw meat units required per grind batch. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grinder", meta = (ClampMin = "1"))
	int32 RequiredMeatCount = 1;

	/** Pickup class spawned at OutputSpawnPoint when a batch completes (e.g., BP_Sausage). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grinder")
	TSubclassOf<APickupable> SausagePickupClass = nullptr;

	/** Number of sausage pickups spawned per completed batch. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grinder", meta = (ClampMin = "1"))
	int32 OutputSausageCount = 1;

	/** Accumulated raw meat units waiting to be processed. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Replicated, Category = "Grinder")
	int32 BufferedMeatCount = 0;

	UFUNCTION()
	void OnHopperBeginOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult
	);

private:
	bool IsAcceptedRawMeat(const APickupable* Pickup) const;
	void ProcessBufferedMeatServer();
};
