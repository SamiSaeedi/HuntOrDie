#include "HuntOrDieAnimInstance.h"
#include "Animation/AnimNodeBase.h"
#include "BonePose.h"
#include "HuntOrDieCharacter.h"

bool FHuntOrDieAnimInstanceProxy::Evaluate_WithRoot(FPoseContext& Output, FAnimNode_Base* InRootNode)
{
	if (InRootNode == nullptr)
	{
		return false;
	}

	// Evaluate the full AnimGraph (Locomotion + ControlRig + Arms Slot Montages)
	InRootNode->Evaluate_AnyThread(Output);

	if (FMath::Abs(SpearAimPitchDeg) > 0.05f)
	{
		const FBoneContainer& BoneContainer = Output.Pose.GetBoneContainer();
		const int32 Spine02MeshIdx = BoneContainer.GetPoseBoneIndexForBoneName(FName(TEXT("spine_02")));
		const int32 Spine03MeshIdx = BoneContainer.GetPoseBoneIndexForBoneName(FName(TEXT("spine_03")));

		if (Spine02MeshIdx != INDEX_NONE && Spine03MeshIdx != INDEX_NONE)
		{
			const FCompactPoseBoneIndex Spine02Idx = BoneContainer.MakeCompactPoseIndex(FMeshPoseBoneIndex(Spine02MeshIdx));
			const FCompactPoseBoneIndex Spine03Idx = BoneContainer.MakeCompactPoseIndex(FMeshPoseBoneIndex(Spine03MeshIdx));

			if (Spine02Idx.IsValid() && Spine03Idx.IsValid())
			{
				FCSPose<FCompactPose> CSPose;
				CSPose.InitPose(Output.Pose);

				// SKM_Manny_Simple has RelativeRotation.Yaw = -90, so mesh +Y is forward; negate SpearAimPitchDeg so looking up tilts up and looking down tilts down.
				const FQuat HalfPitchQuat(FVector(-1.f, 0.f, 0.f), FMath::DegreesToRadians(-SpearAimPitchDeg * 0.5f));

				auto ApplyCSRotation = [&CSPose, &HalfPitchQuat](const FCompactPoseBoneIndex& BoneIdx)
				{
					FTransform BoneCSTransform = CSPose.GetComponentSpaceTransform(BoneIdx);
					BoneCSTransform.SetRotation(HalfPitchQuat * BoneCSTransform.GetRotation());
					CSPose.SetComponentSpaceTransform(BoneIdx, BoneCSTransform);
				};

				ApplyCSRotation(Spine02Idx);
				ApplyCSRotation(Spine03Idx);

				FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(CSPose), Output.Pose);
			}
		}
	}

	return true;
}

void UHuntOrDieAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	float TargetPitch = 0.f;
	if (const AHuntOrDieCharacter* Character = Cast<AHuntOrDieCharacter>(TryGetPawnOwner()))
	{
		if (Character->IsAimingSpear() || Character->IsThrowingSpear())
		{
			TargetPitch = FMath::Clamp(FRotator::NormalizeAxis(Character->GetBaseAimRotation().Pitch), -40.f, 40.f);
		}
	}

	CurrentSpearAimPitch = FMath::FInterpTo(CurrentSpearAimPitch, TargetPitch, DeltaSeconds, 18.f);

	FHuntOrDieAnimInstanceProxy& Proxy = GetProxyOnGameThread<FHuntOrDieAnimInstanceProxy>();
	Proxy.SpearAimPitchDeg = CurrentSpearAimPitch;
}

FAnimInstanceProxy* UHuntOrDieAnimInstance::CreateAnimInstanceProxy()
{
	return new FHuntOrDieAnimInstanceProxy(this);
}

void UHuntOrDieAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy)
{
	delete InProxy;
}
