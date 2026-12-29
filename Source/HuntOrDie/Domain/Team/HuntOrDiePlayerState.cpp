#include "HuntOrDiePlayerState.h"
#include "Net/UnrealNetwork.h"

AHuntOrDiePlayerState::AHuntOrDiePlayerState()
{
	bReplicates = true;
}

void AHuntOrDiePlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AHuntOrDiePlayerState, Team);
	DOREPLIFETIME(AHuntOrDiePlayerState, DeliveredSausages);
	DOREPLIFETIME(AHuntOrDiePlayerState, ChosenDisplayName);
}

void AHuntOrDiePlayerState::CopyProperties(APlayerState* PlayerState)
{
	Super::CopyProperties(PlayerState);

	if (AHuntOrDiePlayerState* TargetPS = Cast<AHuntOrDiePlayerState>(PlayerState))
	{
		TargetPS->Team = Team;
		TargetPS->DeliveredSausages = DeliveredSausages;
		TargetPS->ChosenDisplayName = ChosenDisplayName;
		TargetPS->SavedWeaponsForRespawn = SavedWeaponsForRespawn;
	}
}

void AHuntOrDiePlayerState::SetTeamServer(EHuntOrDieTeam NewTeam)
{
	if (!HasAuthority() || Team == NewTeam)
	{
		return;
	}

	Team = NewTeam;
	OnRep_Team();
	ForceNetUpdate();
}

void AHuntOrDiePlayerState::SetChosenDisplayNameServer(const FString& NewDisplayName)
{
	if (!HasAuthority())
	{
		return;
	}

	const FString CleanName = NewDisplayName.TrimStartAndEnd();
	if (!CleanName.IsEmpty())
	{
		ChosenDisplayName = CleanName;
		SetPlayerName(CleanName);
		ForceNetUpdate();
	}
}

void AHuntOrDiePlayerState::AddDeliveredSausagesServer(int32 Amount)
{
	if (!HasAuthority() || Amount <= 0)
	{
		return;
	}

	DeliveredSausages += Amount;
	OnRep_DeliveredSausages();
	ForceNetUpdate();
}

void AHuntOrDiePlayerState::OnRep_Team()
{
	OnTeamChanged.Broadcast(Team);
}

void AHuntOrDiePlayerState::OnRep_DeliveredSausages()
{
	OnDeliveredSausagesChanged.Broadcast(DeliveredSausages);
}

void AHuntOrDiePlayerState::SaveWeaponsForRespawn(const TArray<FInventorySlot>& WeaponSlots)
{
	if (HasAuthority())
	{
		SavedWeaponsForRespawn = WeaponSlots;
	}
}

void AHuntOrDiePlayerState::ConsumeSavedWeaponsForRespawn(TArray<FInventorySlot>& OutWeaponSlots)
{
	if (HasAuthority())
	{
		OutWeaponSlots = MoveTemp(SavedWeaponsForRespawn);
		SavedWeaponsForRespawn.Reset();
	}
}
