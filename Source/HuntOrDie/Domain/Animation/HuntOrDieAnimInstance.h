#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "HuntOrDieAnimInstance.generated.h"

/**
 * AnimInstanceProxy that evaluates the AnimGraph (including Arms slot montages)
 * and then applies a ±40° procedural spine pitch tilt while aiming or throwing the spear.
 */
USTRUCT()
struct HUNTORDIE_API FHuntOrDieAnimInstanceProxy : public FAnimInstanceProxy
{
	GENERATED_BODY()

public:
	FHuntOrDieAnimInstanceProxy() = default;
	explicit FHuntOrDieAnimInstanceProxy(UAnimInstance* InAnimInstance) : FAnimInstanceProxy(InAnimInstance) {}

	virtual bool Evaluate_WithRoot(FPoseContext& Output, FAnimNode_Base* InRootNode) override;

	float SpearAimPitchDeg = 0.f;
};

/**
 * Base AnimInstance for ABP_HuntOrDie_Character.
 * Keeps normal unarmed locomotion when holding the spear and applies ±40° upper-body pitch only when aiming/throwing.
 */
UCLASS()
class HUNTORDIE_API UHuntOrDieAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;

protected:
	/** Smoothed upper-body pitch in degrees (clamped strictly to [-40, +40], 0 when not aiming/throwing). */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Combat|Spear")
	float CurrentSpearAimPitch = 0.f;
};
