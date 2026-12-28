#include "AnimNotify_ThrowSpear.h"
#include "Components/SkeletalMeshComponent.h"
#include "HuntOrDieCharacter.h"

FString UAnimNotify_ThrowSpear::GetNotifyName_Implementation() const
{
	return TEXT("Throw Spear Release");
}

void UAnimNotify_ThrowSpear::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);

	if (MeshComp == nullptr)
	{
		return;
	}

	if (AHuntOrDieCharacter* Character = Cast<AHuntOrDieCharacter>(MeshComp->GetOwner()))
	{
		if (Character->HasAuthority())
		{
			Character->ExecuteSpearThrowRelease();
		}
	}
}
