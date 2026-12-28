#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "AnimNotify_ThrowSpear.generated.h"

/**
 * AnimNotify placed in the spear throw animation to trigger the server-authoritative spear release.
 */
UCLASS()
class HUNTORDIE_API UAnimNotify_ThrowSpear : public UAnimNotify
{
	GENERATED_BODY()

public:
	virtual FString GetNotifyName_Implementation() const override;
	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
};
