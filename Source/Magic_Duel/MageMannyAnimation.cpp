#include "MageMannyAnimation.h"

#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimNodeBase.h"
#include "Animation/AnimMontage.h"
#include "BonePose.h"
#include "MageSpellData.h"
#include "TwoBoneIK.h"
#include "TimerManager.h"

namespace
{
	const FName LeftHand(TEXT("hand_l"));
	const FName RightHand(TEXT("hand_r"));

	FCompactPoseBoneIndex FindBone(const FCompactPose& Pose, FName BoneName)
	{
		const FBoneContainer& Bones = Pose.GetBoneContainer();
		return Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Bones.GetPoseBoneIndexForBoneName(BoneName)));
	}

	void AimArm(FCSPose<FCompactPose>& Pose, FCompactPoseBoneIndex Hand, const FVector& Target,
		const FVector& ElbowPole, float Weight)
	{
		const FCompactPoseBoneIndex Elbow = Pose.GetPose().GetParentBoneIndex(Hand);
		const FCompactPoseBoneIndex Shoulder = Pose.GetPose().GetParentBoneIndex(Elbow);
		const FTransform StartShoulder = Pose.GetComponentSpaceTransform(Shoulder);
		const FTransform StartElbow = Pose.GetComponentSpaceTransform(Elbow);
		const FTransform StartHand = Pose.GetComponentSpaceTransform(Hand);
		FTransform SolvedShoulder = StartShoulder;
		FTransform SolvedElbow = StartElbow;
		FTransform SolvedHand = StartHand;
		AnimationCore::SolveTwoBoneIK(SolvedShoulder, SolvedElbow, SolvedHand, ElbowPole, Target, false, 1.0, 1.0);
		const FVector Before = (StartHand.GetLocation() - StartElbow.GetLocation()).GetSafeNormal();
		const FVector After = (SolvedHand.GetLocation() - SolvedElbow.GetLocation()).GetSafeNormal();
		SolvedHand.SetRotation(FQuat::FindBetweenNormals(Before, After) * StartHand.GetRotation());

		// Blend joint rotations in local space so partial IK never changes limb length.
		const FCompactPoseBoneIndex ShoulderParent = Pose.GetPose().GetParentBoneIndex(Shoulder);
		const FTransform Parent = Pose.GetComponentSpaceTransform(ShoulderParent);
		FTransform ShoulderLocal;
		FTransform ElbowLocal;
		FTransform HandLocal;
		ShoulderLocal.Blend(StartShoulder.GetRelativeTransform(Parent), SolvedShoulder.GetRelativeTransform(Parent), Weight);
		ElbowLocal.Blend(StartElbow.GetRelativeTransform(StartShoulder), SolvedElbow.GetRelativeTransform(SolvedShoulder), Weight);
		HandLocal.Blend(StartHand.GetRelativeTransform(StartElbow), SolvedHand.GetRelativeTransform(SolvedElbow), Weight);
		const FTransform BlendedShoulder = ShoulderLocal * Parent;
		const FTransform BlendedElbow = ElbowLocal * BlendedShoulder;
		Pose.SetComponentSpaceTransform(Shoulder, BlendedShoulder);
		Pose.SetComponentSpaceTransform(Elbow, BlendedElbow);
		Pose.SetComponentSpaceTransform(Hand, HandLocal * BlendedElbow);
	}
}

struct FMageMannyAnimProxy : FAnimInstanceProxy
{
	explicit FMageMannyAnimProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	virtual void PreUpdate(UAnimInstance* Instance, float DeltaSeconds) override
	{
		FAnimInstanceProxy::PreUpdate(Instance, DeltaSeconds);
		const UMageMannyAnimation& Animation = *CastChecked<UMageMannyAnimation>(Instance);
		Weight = 0.0f;
		AuthoredWeight = 0.0f;
		if (Animation.bAuthoredAim && Instance->GetWorld())
		{
			const double Now = Instance->GetWorld()->GetTimeSeconds();
			if (Now < Animation.AuthoredAimUntil)
			{
				AuthoredWeight = Animation.AuthoredAimStrength * FMath::SmoothStep(0.0, 0.05, Now - Animation.AuthoredAimStart)
					* (1.0 - FMath::SmoothStep(Animation.AuthoredAimUntil - 0.09, Animation.AuthoredAimUntil, Now));
				Aim = GetComponentTransform().InverseTransformVectorNoScale(Animation.CastDirection).GetSafeNormal();
			}
			return;
		}
		if (!Animation.bCasting || !Instance->GetWorld())
		{
			return;
		}
		bTwoHanded = Animation.bTwoHanded;
		const double Elapsed = Instance->GetWorld()->GetTimeSeconds() - Animation.CastStart;
		Tuning = bTwoHanded ? Animation.SeedPose : Animation.ArcBoltPose;
		if (!Tuning.bEnabled) { return; }
		const double Duration = FMath::Max(0.05f, Tuning.Duration);
		const double In = FMath::Clamp(static_cast<double>(Tuning.BlendIn), 0.01, Duration);
		const double Out = FMath::Clamp(static_cast<double>(Tuning.BlendOut), 0.01, Duration);
		Weight = FMath::SmoothStep(0.0, In, Elapsed) * (1.0 - FMath::SmoothStep(Duration - Out, Duration, Elapsed));
		Aim = GetComponentTransform().InverseTransformVectorNoScale(Animation.CastDirection).GetSafeNormal();
		const FVector WorldSide = FVector::CrossProduct(FVector::UpVector, Animation.CastDirection).GetSafeNormal();
		Side = GetComponentTransform().InverseTransformVectorNoScale(WorldSide);
	}

	virtual bool Evaluate_WithRoot(FPoseContext& Output, FAnimNode_Base* InRootNode) override
	{
		if (InRootNode != GetRootNode() || (Weight <= UE_SMALL_NUMBER && AuthoredWeight <= UE_SMALL_NUMBER))
		{
			return false;
		}
		EvaluateAnimationNode_WithRoot(Output, InRootNode);
		if (AuthoredWeight > UE_SMALL_NUMBER)
		{
			const FCompactPoseBoneIndex Spine = FindBone(Output.Pose, TEXT("spine_04"));
			if (Spine.GetInt() != INDEX_NONE)
			{
				FCSPose<FCompactPose> Pose;
				Pose.InitPose(Output.Pose);
				FTransform Upper = Pose.GetComponentSpaceTransform(Spine);
				const double Yaw = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(-Aim.X, Aim.Y)), -42.0, 42.0) * AuthoredWeight;
				const double Pitch = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(Aim.Z, Aim.Size2D())), -28.0, 28.0) * AuthoredWeight;
				Upper.SetRotation(FQuat(FVector::UpVector, FMath::DegreesToRadians(Yaw)) *
					FQuat(FVector::ForwardVector, FMath::DegreesToRadians(Pitch)) * Upper.GetRotation());
				Pose.SetComponentSpaceTransform(Spine, Upper);
				FCSPose<FCompactPose>::ConvertComponentPosesToLocalPosesSafe(Pose, Output.Pose);
			}
			return true;
		}
		const FCompactPoseBoneIndex Right = FindBone(Output.Pose, RightHand);
		const FCompactPoseBoneIndex Left = FindBone(Output.Pose, LeftHand);
		if (Right.GetInt() == INDEX_NONE || Left.GetInt() == INDEX_NONE)
		{
			return true;
		}

		FCSPose<FCompactPose> Pose;
		Pose.InitPose(Output.Pose);
		const FCompactPoseBoneIndex RightShoulder = Output.Pose.GetParentBoneIndex(Output.Pose.GetParentBoneIndex(Right));
		const FCompactPoseBoneIndex LeftShoulder = Output.Pose.GetParentBoneIndex(Output.Pose.GetParentBoneIndex(Left));
		const FVector RightOrigin = Pose.GetComponentSpaceTransform(RightShoulder).GetLocation();
		const FVector LeftOrigin = Pose.GetComponentSpaceTransform(LeftShoulder).GetLocation();
		const FVector BodySide = (RightOrigin - LeftOrigin).GetSafeNormal();
		if (bTwoHanded)
		{
			const FVector Cup = (RightOrigin + LeftOrigin) * 0.5 + Aim * Tuning.Reach + FVector::UpVector * Tuning.HeightOffset;
			const FVector HandSpacing = (Side.IsNearlyZero() || FVector::DotProduct(Side, BodySide) < 0.0 ? BodySide : Side) * Tuning.HandSeparation;
			AimArm(Pose, Right, Cup + HandSpacing, RightOrigin + BodySide * Tuning.ElbowOut - FVector::UpVector * Tuning.ElbowDown, Weight);
			AimArm(Pose, Left, Cup - HandSpacing, LeftOrigin - BodySide * Tuning.ElbowOut - FVector::UpVector * Tuning.ElbowDown, Weight);
		}
		else
		{
			AimArm(Pose, Right, RightOrigin + Aim * Tuning.Reach + FVector::UpVector * Tuning.HeightOffset,
				RightOrigin + BodySide * Tuning.ElbowOut - FVector::UpVector * Tuning.ElbowDown, Weight);
		}
		FCSPose<FCompactPose>::ConvertComponentPosesToLocalPosesSafe(Pose, Output.Pose);
		return true;
	}

	FVector Aim = FVector::ForwardVector;
	FVector Side = FVector::RightVector;
	float Weight = 0.0f;
	float AuthoredWeight = 0.0f;
	FMageHandPoseTuning Tuning;
	bool bTwoHanded = false;
};

UMageMannyAnimation::UMageMannyAnimation()
{
	SetRootMotionMode(ERootMotionMode::IgnoreRootMotion);
	SeedPose.Duration = 0.32f;
	SeedPose.BlendIn = 0.09f;
	SeedPose.Reach = 36.0f;
	SeedPose.HeightOffset = -9.0f;
	SeedPose.ElbowOut = 42.0f;
	SeedPose.ElbowDown = 36.0f;
}

void UMageMannyAnimation::BeginCast(FGameplayTag SpellId, const FVector& AimDirection)
{
	bAuthoredAim = false;
	if (SpellId == MageTags::ArcBolt || SpellId == MageTags::SingularitySeed)
	{
		bCasting = true;
		bTwoHanded = SpellId == MageTags::SingularitySeed;
		CastDirection = AimDirection;
		CastStart = GetWorld()->GetTimeSeconds();
	}
}

void UMageMannyAnimation::EndCast()
{
	bCasting = false;
	bAuthoredAim = false;
}

bool UMageMannyAnimation::PlayPhase(UAnimSequenceBase* Clip, float Seconds, float BlendIn, float BlendOut)
{
	if (!Clip || Seconds <= 0.0f) { return false; }
	if (ActiveMontage) { Montage_Stop(FMath::Min(BlendIn, 0.035f), ActiveMontage); }
	const float Rate = FMath::Clamp(Clip->GetPlayLength() / Seconds, 0.3f, 8.0f);
	if (UAnimMontage* Montage = Cast<UAnimMontage>(Clip))
	{
		if (Montage_Play(Montage, Rate) <= 0.0f) { return false; }
		ActiveMontage = Montage;
	}
	else
	{
		ActiveMontage = PlaySlotAnimationAsDynamicMontage(Clip, TEXT("DefaultSlot"), BlendIn, BlendOut, Rate, 1, 0.0f);
	}
	return ActiveMontage != nullptr;
}

void UMageMannyAnimation::SetAuthoredAim(const FVector& Direction, float Strength, float Seconds)
{
	bCasting = false;
	bAuthoredAim = Strength > 0.0f;
	CastDirection = Direction;
	AuthoredAimStrength = FMath::Clamp(Strength, 0.0f, 1.0f);
	AuthoredAimStart = GetWorld()->GetTimeSeconds();
	AuthoredAimUntil = AuthoredAimStart + Seconds;
}

bool UMageMannyAnimation::PlayPreparation(const FMageSpellAnimation& Entry, const FVector& Direction, float Seconds)
{
	CancelPresentation();
	if (!Entry.Anticipation || !PlayPhase(Entry.Anticipation, Seconds, Entry.BlendIn, 0.01f)) { return false; }
	ActiveSpell = Entry.SpellId;
	SetAuthoredAim(Direction, Entry.AimCorrection, Seconds + 0.10f);
	return true;
}

bool UMageMannyAnimation::PlayRelease(const FMageSpellAnimation& Entry, const FVector& Direction, float Seconds)
{
	if (!Entry.Release || !Entry.Recovery || !GetWorld()) { return false; }
	GetWorld()->GetTimerManager().ClearTimer(RecoveryTimer);
	const float ReleaseSeconds = FMath::Max(0.035f, Seconds * FMath::Clamp(Entry.ReleaseFraction, 0.1f, 0.9f));
	RecoverySeconds = FMath::Max(0.035f, Seconds - ReleaseSeconds);
	RecoveryClip = Entry.Recovery;
	RecoveryBlendOut = Entry.BlendOut;
	if (!PlayPhase(Entry.Release, ReleaseSeconds, 0.018f, 0.01f)) { return false; }
	ActiveSpell = Entry.SpellId;
	SetAuthoredAim(Direction, Entry.AimCorrection, Seconds);
	GetWorld()->GetTimerManager().SetTimer(RecoveryTimer, this, &UMageMannyAnimation::BeginRecovery, ReleaseSeconds, false);
	return true;
}

void UMageMannyAnimation::BeginRecovery()
{
	PlayPhase(RecoveryClip, RecoverySeconds, 0.025f, RecoveryBlendOut);
	RecoveryClip = nullptr;
}

void UMageMannyAnimation::CancelPresentation(FGameplayTag SpellId)
{
	if (SpellId.IsValid() && ActiveSpell.IsValid() && ActiveSpell != SpellId) { return; }
	if (GetWorld()) { GetWorld()->GetTimerManager().ClearTimer(RecoveryTimer); }
	if (ActiveMontage) { Montage_Stop(0.07f, ActiveMontage); }
	ActiveMontage = nullptr;
	RecoveryClip = nullptr;
	ActiveSpell = FGameplayTag();
	EndCast();
}

void UMageMannyAnimation::PlayDodgeClip(UAnimSequenceBase* Clip, float Seconds, float BlendIn, float BlendOut)
{
	CancelPresentation();
	PlayPhase(Clip, Seconds, BlendIn, BlendOut);
}

void UMageMannyAnimation::NativeUninitializeAnimation()
{
	CancelPresentation();
	Super::NativeUninitializeAnimation();
}

FAnimInstanceProxy* UMageMannyAnimation::CreateAnimInstanceProxy()
{
	return new FMageMannyAnimProxy(this);
}

void UMageMannyAnimation::DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy)
{
	delete static_cast<FMageMannyAnimProxy*>(Proxy);
}
