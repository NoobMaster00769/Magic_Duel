#include "MageMannyCharacter.h"
#include "ArcaneWeaving.h"

#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInterface.h"
#include "MageMannyAnimation.h"
#include "MageAnimationData.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AMageMannyCharacter::AMageMannyCharacter()
{
	AutoPossessAI = EAutoPossessAI::Disabled;
	AutoPossessPlayer = EAutoReceiveInput::Disabled;

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> Manny(
		TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
	static ConstructorHelpers::FClassFinder<UMageMannyAnimation> Locomotion(
		TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_MageManny"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Dash(
		TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jump/MM_Dash.MM_Dash"));
	static ConstructorHelpers::FObjectFinderOptional<UMaterialInterface> CelIvory(
		TEXT("/Game/Art/AnimeInk/Characters/Manny/MI_Manny_CelIvory.MI_Manny_CelIvory"));
	static ConstructorHelpers::FObjectFinderOptional<UMaterialInterface> CelCobalt(
		TEXT("/Game/Art/AnimeInk/Characters/Manny/MI_Manny_CelCobalt.MI_Manny_CelCobalt"));
	static ConstructorHelpers::FObjectFinderOptional<UMaterialInterface> InkOutline(
		TEXT("/Game/Art/AnimeInk/Outlines/MI_Outline_Character.MI_Outline_Character"));
	DodgeSequence = Dash.Object;
	static ConstructorHelpers::FObjectFinderOptional<UMageSpellPresentationLibrary> Charge(
		TEXT("/Game/VFX/AnimeInk/Action/Rokoko/DA_HandChargeLibrary.DA_HandChargeLibrary"));
	HandChargeLibrary = Charge.Get();

	if (Manny.Succeeded())
	{
		GetMesh()->SetSkeletalMeshAsset(Manny.Object);
		const int32 HeadLegsSlot = GetMesh()->GetMaterialIndex(TEXT("M_HeadLegs"));
		const int32 TorsoSlot = GetMesh()->GetMaterialIndex(TEXT("M_Torso"));
		if (HeadLegsSlot != INDEX_NONE && CelIvory.Get())
		{
			GetMesh()->SetMaterial(HeadLegsSlot, CelIvory.Get());
		}
		if (TorsoSlot != INDEX_NONE && CelCobalt.Get())
		{
			GetMesh()->SetMaterial(TorsoSlot, CelCobalt.Get());
		}
		if (InkOutline.Get()) { GetMesh()->SetOverlayMaterial(InkOutline.Get()); }
		GetMesh()->SetAnimInstanceClass(Locomotion.Class);
		GetMesh()->SetRelativeLocation(FVector(0.0, 0.0, -GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()));
		GetMesh()->SetRelativeRotation(FRotator(0.0, -90.0, 0.0));
		GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		PlaceholderMesh->SetVisibility(false);
		PlaceholderMesh->SetHiddenInGame(true);
	}
}

void AMageMannyCharacter::PlayDodgePresentation(FVector Direction, float Duration)
{
	ClearHandCharge();
	if (UMageMannyAnimation* Animation = Cast<UMageMannyAnimation>(GetMesh()->GetAnimInstance()))
	{
		const UMageAnimationLibrary& Library = MageAnimation::GetLibrary(*this);
		UAnimSequenceBase* Clip = Library.GetDodgeClip(GetActorTransform().InverseTransformVectorNoScale(Direction));
		Animation->PlayDodgeClip(Clip ? Clip : DodgeSequence.Get(), Duration, Library.DodgeBlendIn, Library.DodgeBlendOut);
	}
}

void AMageMannyCharacter::ApplyCastPose(FGameplayTag SpellId, const FVector& AimDirection)
{
	if (UMageMannyAnimation* Animation = Cast<UMageMannyAnimation>(GetMesh()->GetAnimInstance()))
	{
		Animation->BeginCast(SpellId, AimDirection);
	}
}

void AMageMannyCharacter::ApplyCastPreparation(FGameplayTag SpellId, const FVector& AimDirection, float Duration)
{
	ClearHandCharge();
	if (UMageMannyAnimation* Animation = Cast<UMageMannyAnimation>(GetMesh()->GetAnimInstance()))
	{
		if (const FMageSpellAnimation* Entry = MageAnimation::GetLibrary(*this).Find(SpellId))
		{
			Animation->PlayPreparation(*Entry, AimDirection, Duration);
		}
	}
	if (!bShowHandCharge || !HandChargeLibrary || Duration <= 0 || GetNetMode() == NM_DedicatedServer) { return; }
	const UMageSpellVfx* Charge = HandChargeLibrary->Find(SpellId);
 const auto* Art=Weaving?Weaving->Art(Weaving->Current):nullptr;
	const UMageSpellVfx* Style = MageVfx::GetLibrary(*this).Find(SpellId);
	if (!Style || !Charge || !Charge->Cast.System) { return; }

	// Only the buildup follows the bones. The release and projectile leave from the same sockets.
	auto Attach = [&](FName Socket, float Scale)
	{
		if (Socket.IsNone() || !GetMesh()->DoesSocketExist(Socket) || Scale <= 0) { return; }
		const FVector Offset = Socket == TEXT("hand_r") ? RightPalmOffset :
			(Socket == TEXT("hand_l") ? LeftPalmOffset : FVector::ZeroVector);
		UNiagaraComponent* FX = UNiagaraFunctionLibrary::SpawnSystemAttached(
			Art && Art->Charge ? Art->Charge.Get() : Charge->Cast.System.Get(), GetMesh(), Socket, Offset, FRotator::ZeroRotator,
			EAttachLocation::KeepRelativeOffset, false, false, ENCPoolMethod::None, false);
		if (!FX) { return; }
		FX->ComponentTags.AddUnique(TEXT("MageHandCharge"));
		FX->SetRelativeScale3D(FVector(Scale));
		// One second of authored sprite life, played over the actual windup.
		FX->SetForceSolo(true);
		FX->SetCustomTimeDilation(0.94f / FMath::Clamp(Duration, 0.05f, 3.0f));
		FX->Activate(true);
		HandCharges.Add(FX);
	};
	Attach(Style->CastingHand, Charge->Cast.Scale);
	if (Style->SupportingHand != Style->CastingHand)
	{
		Attach(Style->SupportingHand, Charge->Cast.Scale * SupportChargeScale);
	}
	ChargingSpell = SpellId;
	GetWorldTimerManager().SetTimer(ChargeExpiry, this, &AMageMannyCharacter::ClearHandCharge, Duration + 0.12f, false);
}

void AMageMannyCharacter::ClearHandCharge()
{
	GetWorldTimerManager().ClearTimer(ChargeExpiry);
	for (const auto& Weak : HandCharges)
	{
		if (UNiagaraComponent* FX = Weak.Get()) { FX->DestroyComponent(); }
	}
	HandCharges.Reset();
	ChargingSpell = FGameplayTag();
}

bool AMageMannyCharacter::ApplyCastRelease(FGameplayTag SpellId, const FVector& AimDirection, float Recovery)
{
	ClearHandCharge();
	UMageMannyAnimation* Animation = Cast<UMageMannyAnimation>(GetMesh()->GetAnimInstance());
	const FMageSpellAnimation* Entry = MageAnimation::GetLibrary(*this).Find(SpellId);
	return Animation && Entry && Animation->PlayRelease(*Entry, AimDirection, Recovery);
}

void AMageMannyCharacter::ApplyCastCancellation(FGameplayTag SpellId)
{
	if (!SpellId.IsValid() || ChargingSpell == SpellId) { ClearHandCharge(); }
	if (UMageMannyAnimation* Animation = Cast<UMageMannyAnimation>(GetMesh()->GetAnimInstance()))
	{
		Animation->CancelPresentation(SpellId);
	}
}
