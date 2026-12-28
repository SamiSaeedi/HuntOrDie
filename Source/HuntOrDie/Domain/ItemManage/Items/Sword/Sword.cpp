#include "Sword.h"
#include "Components/StaticMeshComponent.h"
#include "NiagaraComponent.h"

ASword::ASword()
{
	bIdleMotionEnabled = false;

	SlashTrailVFX = CreateDefaultSubobject<UNiagaraComponent>(TEXT("SlashTrailVFX"));
	SlashTrailVFX->SetupAttachment(ItemMesh);
	SlashTrailVFX->bAutoActivate = false;

	BlockImpactVFX = CreateDefaultSubobject<UNiagaraComponent>(TEXT("BlockImpactVFX"));
	BlockImpactVFX->SetupAttachment(ItemMesh);
	BlockImpactVFX->bAutoActivate = false;
}

void ASword::MulticastSetSlashTrailActive_Implementation(bool bActive)
{
	if (SlashTrailVFX == nullptr || SlashTrailVFX->GetAsset() == nullptr)
	{
		return;
	}

	if (bActive)
	{
		SlashTrailVFX->Activate(true);
	}
	else
	{
		SlashTrailVFX->Deactivate();
	}
}

void ASword::MulticastPlayBlockImpactVFX_Implementation()
{
	if (BlockImpactVFX != nullptr && BlockImpactVFX->GetAsset() != nullptr)
	{
		BlockImpactVFX->Activate(true);
	}
}
