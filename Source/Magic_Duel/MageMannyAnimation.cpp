#include "MageMannyAnimation.h"

#include "ArcaneWeaving.h"
#include "MageCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"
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

// Game-thread state is copied here before the animation worker reads the pose.
struct FMageMovementLayer
{
	FMageMovementPose Style;
	float Kick = 0, KickForward = 0, KickSide = 0, Brace = 0;
	float Air = 0, Launch = 0, AirTime = 0, Drive = 0, Dive = 0, Load = 0, Brake = 0;
	float Landing = 0, ContactAge = 1, ArmFreedom = 1, Forward = 0, Lateral = 0;
	float DriveX = 1, DriveY = 0, Handedness = 1, EndDrive = 0, Extension = 0;
	bool bTravelling = false, bAwaitGround = false, bVisible = false;

	void Sample(APawn* Pawn, float Dt)
	{
		const AMageCharacter* Mage = Cast<AMageCharacter>(Pawn);
		const UArcaneWeaving* W = Mage ? Mage->Weaving.Get() : nullptr;
		if (!W || !W->Rules.Techniques.IsValidIndex(int32(W->Current)) ||
			W->Phase == EWeavePhase::Countdown || W->Phase == EWeavePhase::Finished)
		{
			*this = {};
			return;
		}
		Style = MageAnimation::GetLibrary(*Mage).MovementPose;
		const float U = FMath::Clamp((W->Now() - W->ReactionStart) / W->ReactionDuration, 0.f, 1.f);
		// Fast catch, then settle past the resting pose once. Sample only on the game thread.
		const float Catch = FMath::SmoothStep(0.f, .16f, U) * (1.f - FMath::SmoothStep(.16f, .78f, U));
		const float Spring = FMath::SmoothStep(.60f, .78f, U) * (1.f - FMath::SmoothStep(.78f, 1.f, U));
		Kick = W->ReactionAngle * (Catch - .14f * Spring);
		KickForward = Kick * W->ReactionAxis.X;
		KickSide = Kick * W->ReactionAxis.Y;
		Brace = W->bReceiving ? W->ReactionAngle * Catch : 0.f;
		const auto& T = W->Active();
		const float Time = W->Now();
		const float Elapsed = FMath::Max(0.f, Time - W->Started);
		const float Window = W->Until - W->Started;
		const bool bCast = W->Phase == EWeavePhase::Casting;
		const bool bRecover = W->Phase == EWeavePhase::Recovery;
		const bool bDodge = W->Phase == EWeavePhase::Dodging;
		const bool bDash = T.Form == EWeaveForm::Dash;
		const bool bDive = W->Current == ETechnique::ThunderDive;
		const bool bLift = W->Current == ETechnique::Stormflight || W->Current == ETechnique::Ascension;
		// The release phase includes travel. On collision Simulate starts a shorter recovery.
		const bool bMove = bRecover && (bDash || bDive) && Window > T.Recovery + .01f && Elapsed < T.Duration;
		const bool bFloat = W->Floating();
		const bool bGround = Mage->GetCharacterMovement()->IsMovingOnGround();
		const FVector Local = Mage->GetActorTransform().InverseTransformVectorNoScale(Mage->GetVelocity());
		const float Response = FMath::Max(.01f, Style.Response);
		auto Ease = [Dt](float& Value, float Target, float Seconds)
		{
			Value = FMath::Lerp(Value, Target, 1.f - FMath::Exp(-Dt / Seconds));
		};
		if (bFloat || (bMove && bDive))
			bAwaitGround = true;
		ContactAge += Dt;
		if (bAwaitGround && bGround && !bFloat && !bMove)
		{
			bAwaitGround = false;
			ContactAge = 0;
		}
		const float Settle = FMath::Max(.08f, Style.SettleSeconds);
		Landing = FMath::SmoothStep(0.f, .055f, ContactAge) * (1.f - FMath::SmoothStep(.055f, Settle, ContactAge));
		AirTime = bFloat ? AirTime + Dt : 0;
		Ease(Air, bFloat ? 1.f : bAwaitGround && !bMove ? .42f : 0.f, Response);
		Ease(Launch, bFloat ? 1.f - FMath::SmoothStep(.08f, W->Rules.StormLiftSeconds + .12f, AirTime) : 0.f, Response);
		Ease(Forward, FMath::Clamp(float(Local.X / 850.), -1.f, 1.f), Response * 1.6f);
		Ease(Lateral, FMath::Clamp(float(Local.Y / 700.), -1.f, 1.f), Response * 1.6f);
		Ease(ArmFreedom, (bCast || (bRecover && !bDash && !bLift && !bDive)) ? Style.ArmsWhileCasting : 1.f, Response);
		const float Wind = bCast && (bDash || bLift || bDive) ?
			FMath::SmoothStep(0.f, .85f, Elapsed / FMath::Max(Window, .01f)) : 0.f;
		Ease(Load, Wind, bCast ? Response : .033f);
		const float Progress = FMath::Clamp(Elapsed / FMath::Max(.01f, bDodge ? Window : T.Duration), 0.f, 1.f);
		const bool bPush = (bMove && bDash) || bDodge;
		if (bPush)
		{
			if (!bTravelling)
			{
				DriveX = 1; DriveY = 0;
				Handedness = bDodge ? 1.f : -1.f;
			}
			if (bDodge && Local.Size2D() > 100)
			{
				DriveX = Local.X / Local.Size2D();
				DriveY = Local.Y / Local.Size2D();
			}
			// Reach after the initial push, then bring the trailing leg under the hips.
			Extension = FMath::Sin(PI * Progress);
			EndDrive = 0;
			const float Power = bDodge ? Style.DodgeWeight :
				W->Current == ETechnique::ImpactDrive ? Style.ImpactWeight :
				W->Current == ETechnique::CometRush ? Style.CometWeight : Style.FlashWeight;
			Ease(Drive, Power * (1.f - .55f * FMath::SmoothStep(.65f, 1.f, Progress)), Response * .55f);
		}
		else
		{
			if (bTravelling) EndDrive = Drive;
			Ease(Drive, 0.f, Response * .75f);
		}
		bTravelling = bPush;
		Ease(Brake, EndDrive, Response);
		Ease(EndDrive, 0.f, Settle * .36f);
		Ease(Dive, bMove && bDive ? FMath::SmoothStep(.12f, .68f, Progress) : 0.f, Response);
		bVisible = Style.Strength > 0 && Air + Launch + Drive + Brake + Dive + Load + Landing + FMath::Abs(Kick) > .005f;
	}

	void Apply(FCompactPose& Bones) const
	{
		// Manny faces mesh +Y. Convert component-axis deltas through each original parent
		// before changing local rotation, so the child keeps the authored motion.
		FCSPose<FCompactPose> Original;
		Original.InitPose(Bones);
		auto Bend = [&](FName Name, double X, double Y, double Z, double Height = 0.)
		{
			const auto B = FindBone(Bones, Name);
			if (B.GetInt() == INDEX_NONE) return;
			const auto Parent = Bones.GetParentBoneIndex(B);
			if (Parent.GetInt() == INDEX_NONE) return;
			const FQuat Q = Original.GetComponentSpaceTransform(Parent).GetRotation();
			const FQuat Delta = FQuat::MakeFromRotationVector(FVector(X,Y,Z) * (PI / 180. * Style.Strength));
			Bones[B].SetRotation((Q.Inverse() * Delta * Q * Bones[B].GetRotation()).GetNormalized());
			if (Height != 0)
				Bones[B].AddToTranslation(Q.UnrotateVector(FVector(0,0,Height * Style.Strength)));
		};
		const float Wave = FMath::Sin(AirTime * Style.HoverHz * 2.f * PI);
		const float Lift = Air * (1.f - .55f * FMath::Abs(Forward));
		const float Pitch = Air * Forward * Style.ForwardLean + Launch * Style.LaunchLean + Dive * Style.DiveLean
			+ DriveX * (Drive * Style.DriveLean - Brake * Style.BrakeLean) - Load * Style.Windup + Landing * 18.f + KickForward;
		const float Roll = KickSide + Air * Lateral * Style.Bank + DriveY * Drive * Style.DriveLean;
		const float Twist = .32f * Brace + Handedness * (Drive * 17.f - Load * 11.f - Brake * 16.f);
		const float Drop = .19f * Brace + Style.HipDrop * (.45f * Load + Drive * (.55f + .16f * Extension) + .35f * Brake) + Landing * Style.LandingDrop;
		Bend(TEXT("pelvis"), 0, 0, 0, Wave * Lift * Style.HoverHeight - Drop);
		Bend(TEXT("spine_01"), -.62 * Pitch, -.58 * Roll, .55 * Twist);
		Bend(TEXT("spine_04"), -.38 * Pitch, -.42 * Roll, .45 * Twist);
		Bend(TEXT("neck_01"), .68 * Pitch, .74 * Roll, -.63 * Twist);
		for (int Side : {-1,1})
		{
			const bool Left = Side < 0;
			const float Lead = Side * Handedness;
			const float Knee = Lift * (Left ? Style.KneeLift + 5 * Wave : 6 - 4 * Wave);
			const float Stride = Style.Stride * Drive * (DriveX * Lead) * (.60f + .36f * Extension);
			const float Fold = 1.15f * Drop + 12.f * Load + 11.f * Landing;
			Bend(Left ? TEXT("thigh_l") : TEXT("thigh_r"),
				Knee + Stride + Fold - Style.LegTrail * (Air * Forward + .52f * Launch + Dive),
				Side * (5 * Air + 6 * Drive) - DriveY * 18 * Drive, 0);
			Bend(Left ? TEXT("calf_l") : TEXT("calf_r"),
				-1.85 * Fold - .85 * Knee - 15 * Air - 12 * Dive - FMath::Max(0.f, Stride) * .6, 0, 0);
			Bend(Left ? TEXT("foot_l") : TEXT("foot_r"), .85 * Fold - 16 * Air - 9 * Dive, 0, 0);
			const float Spread = .52f * Brace + Air * (Style.ArmSpread + Side * 5 * Wave) + 10 * Dive + 9 * Brake;
			Bend(Left ? TEXT("upperarm_l") : TEXT("upperarm_r"),
				ArmFreedom * (Air * (-15 - 17 * Forward + Side * 6 * Wave) - Dive * 23
				- Style.ArmSweep * Drive * (.50 + .50 * Lead + .20 * Extension) + Brake * 18),
				ArmFreedom * (Side * Spread + Roll * .35), 0);
			Bend(Left ? TEXT("lowerarm_l") : TEXT("lowerarm_r"), ArmFreedom * (9 * Air + 14 * Drive * (1 - Lead)), 0, 0);
		}
	}
};

struct FMageMannyAnimProxy : FAnimInstanceProxy
{
	explicit FMageMannyAnimProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	virtual void PreUpdate(UAnimInstance* Instance, float DeltaSeconds) override
	{
		FAnimInstanceProxy::PreUpdate(Instance, DeltaSeconds);
		const UMageMannyAnimation& Animation = *CastChecked<UMageMannyAnimation>(Instance);
		Movement.Sample(Instance->TryGetPawnOwner(), DeltaSeconds);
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
		if (InRootNode != GetRootNode() || (!Movement.bVisible && Weight <= UE_SMALL_NUMBER && AuthoredWeight <= UE_SMALL_NUMBER))
		{
			return false;
		}
		EvaluateAnimationNode_WithRoot(Output, InRootNode);
		if (Movement.bVisible) Movement.Apply(Output.Pose);
		if (Weight <= UE_SMALL_NUMBER && AuthoredWeight <= UE_SMALL_NUMBER) return true;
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
	FMageMovementLayer Movement;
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
