#pragma once

#include "CoreMinimal.h"
#include "Domain/Character/PlayerComponent/InventoryComponent/InventoryComponent.h"
#include "GameFramework/PlayerState.h"
#include "TeamTypes.h"
#include "HuntOrDiePlayerState.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPlayerTeamChanged, EHuntOrDieTeam, NewTeam);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPlayerDeliveredSausagesChanged, int32, NewDeliveredCount);

/**
 * Replicated player state tracking team assignment and individual sausage delivery score.
 */
UCLASS()
class HUNTORDIE_API AHuntOrDiePlayerState : public APlayerState
{
	GENERATED_BODY()

public:
	AHuntOrDiePlayerState();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void CopyProperties(APlayerState* PlayerState) override;

	UFUNCTION(BlueprintPure, Category = "Team")
	EHuntOrDieTeam GetTeam() const { return Team; }

	UFUNCTION(BlueprintPure, Category = "Score")
	int32 GetDeliveredSausages() const { return DeliveredSausages; }

	UFUNCTION(BlueprintPure, Category = "Player")
	const FString& GetChosenDisplayName() const { return ChosenDisplayName; }

	/** Server-authoritative team assignment. */
	void SetTeamServer(EHuntOrDieTeam NewTeam);

	/** Server-authoritative chosen display name (entered in Menu). */
	void SetChosenDisplayNameServer(const FString& NewDisplayName);

	/** Server-authoritative increment of this player's delivered sausage count. */
	void AddDeliveredSausagesServer(int32 Amount);

	/** Saves weapon slots on the server before pawn destruction so respawn restores them. */
	void SaveWeaponsForRespawn(const TArray<FInventorySlot>& WeaponSlots);

	/** Consumes saved weapon slots on the server when the new pawn is possessed. */
	void ConsumeSavedWeaponsForRespawn(TArray<FInventorySlot>& OutWeaponSlots);

	UPROPERTY(BlueprintAssignable, Category = "Team|Events")
	FOnPlayerTeamChanged OnTeamChanged;

	UPROPERTY(BlueprintAssignable, Category = "Score|Events")
	FOnPlayerDeliveredSausagesChanged OnDeliveredSausagesChanged;

protected:
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_Team, Category = "Team")
	EHuntOrDieTeam Team = EHuntOrDieTeam::None;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_DeliveredSausages, Category = "Score")
	int32 DeliveredSausages = 0;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Replicated, Category = "Player")
	FString ChosenDisplayName;

	/** Server-only cache of weapon slots preserved across death/respawn. */
	TArray<FInventorySlot> SavedWeaponsForRespawn;

	UFUNCTION()
	void OnRep_Team();

	UFUNCTION()
	void OnRep_DeliveredSausages();
};
