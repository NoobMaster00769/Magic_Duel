#include "SpellWorld.h"
#include "ArcBoltLightning.h"
#include "MageCharacter.h"
#include "SteamVeilVfx.h"
#include "EngineUtils.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "TimerManager.h"

namespace
{
using Bolt = AWeaveForm;

// Both spheres advance over the same time interval. Solve in B's reference frame.
double ContactTime(const Bolt& A, const Bolt& B, double Dt, double Padding)
{
    const FVector D = A.GetActorLocation()-B.GetActorLocation();
    const FVector V = (A.Velocity-B.Velocity)*Dt;
    const double C = D.SizeSquared()-FMath::Square(A.Radius+B.Radius+Padding);
    if (C<=0) return 0;
    const double Dot = FVector::DotProduct(D,V);
    const double Speed2 = V.SizeSquared();
    const double Disc = Dot*Dot-Speed2*C;
    if (Dot>=0 || Speed2<UE_SMALL_NUMBER || Disc<0) return 2;
    return C/(-Dot+FMath::Sqrt(Disc));
}

bool Reaches(const Bolt& Shot, FVector End)
{
    return !Shot.GetWorld()->SweepTestByChannel(Shot.GetActorLocation(),End,FQuat::Identity,
        ECC_Visibility,FCollisionShape::MakeSphere(FMath::Max(1.f,Shot.Radius)),
        FCollisionQueryParams(SCENE_QUERY_STAT(ShotCover),false,Shot.GetOwner()));
}
}

void FSpellWorld::Redirect(UArcaneWeaving& W, AWeaveForm& Shot)
{
    if (Shot.Reflected || !IsValid(Shot.Source) || !IsValid(Shot.Source->Mage()) ||
        !Shot.Source->Def(Shot.Id).Deflectable || Shot.Velocity.IsNearlyZero()) return;
    const auto& V = Rules(W);
    const FVector At = Shot.GetActorLocation();
    const FVector Reverse = -Shot.Velocity.GetSafeNormal();
    const FVector Back = (Shot.Source->Mage()->GetActorLocation()-At).GetSafeNormal();
    const FVector Aim = FMath::Lerp(Reverse,Back,double(V.ReturnAim)).GetSafeNormal(UE_SMALL_NUMBER,Reverse);
    Shot.Velocity = Aim*Shot.Velocity.Size()*V.ReturnSpeed;
    Shot.Reflected = true;
    Shot.Source = &W;
    Shot.SetOwner(W.Mage());
    Shot.SetActorRotation(Aim.Rotation());
    Shot.ForceNetUpdate();
    W.Cue(ETechnique::Repulse,At);
}

void FSpellWorld::CheckFlights(AWeaveForm& First, float Dt)
{
    if (First.FlightFrame==GFrameCounter || !First.HasAuthority()) return;
    // Resolve once before this world's bolts move. A later spawn must not advance
    // earlier shots twice. Resolve opposing pairs in time order.
    TArray<Bolt*,TInlineAllocator<12>> Shots;
    for (TActorIterator<Bolt> It(First.GetWorld()); It; ++It)
    {
        if (It->Kind!=EFormKind::Bolt || It->FlightFrame==GFrameCounter || !IsValid(It->Source)) continue;
        It->FlightFrame = GFrameCounter;
        const float Time = It->Source->Now();
        if (It->Expires<=Time) continue;
        if (auto* Defender = It->Source->Other(); IsValid(Defender) && !It->Reflected && Defender->ReturnUntil>Time)
        {
            const FVector From = Defender->Mage()->GetActorLocation();
            const FVector Offset = It->GetActorLocation()-From;
            if (Offset.Size()<=Defender->Def(ETechnique::Repulse).Radius &&
                FVector::DotProduct(Offset,It->Velocity)<0 && Clear(*Defender,From,It->GetActorLocation()))
                Redirect(*Defender,**It);
        }
        if (It->Source->Rules.OpposedShotsCancel && ((It->Source->Def(It->Id).Schools&12) || It->Id==ETechnique::ArcBolt))
            Shots.Add(*It);
    }
    struct FContact { Bolt* Hot; Bolt* Cold; double Time; };
    TArray<FContact,TInlineAllocator<8>> Hits;
    for (Bolt* A : Shots)
    {
        const bool Arc = A->Id==ETechnique::ArcBolt;
        if (Arc ? !Rules(*A->Source).ArcInterception : !(A->Source->Def(A->Id).Schools&4)) continue;
        for (Bolt* B : Shots)
        {
            if (A->Source->Rival!=B->Source->Mage()) continue;
            if (!Arc && !(B->Source->Def(B->Id).Schools&8)) continue;
            if (Arc && B->Id==ETechnique::ArcBolt && A->GetUniqueID()>=B->GetUniqueID()) continue;
            const double T = ContactTime(*A,*B,Dt,Rules(*A->Source).ClashPadding);
            if (T<=1) Hits.Add({A,B,T});
        }
    }
    Hits.Sort([](const FContact& A,const FContact& B){return A.Time<B.Time;});
    for (const FContact& Hit : Hits)
    {
        auto* A = Hit.Hot;
        auto* B = Hit.Cold;
        if (!IsValid(A) || !IsValid(B)) continue;
        const FVector Hot = A->GetActorLocation()+A->Velocity*(Dt*Hit.Time);
        const FVector Cold = B->GetActorLocation()+B->Velocity*(Dt*Hit.Time);
        auto& W = *A->Source;
        if (!Reaches(*A,Hot) || !Reaches(*B,Cold) || !Clear(W,Hot,Cold)) continue;
        const FVector At = (Hot+Cold)*.5;
        const FVector Axis = (A->Velocity-B->Velocity).GetSafeNormal(UE_SMALL_NUMBER,FVector::ForwardVector);
        if (A->Id==ETechnique::ArcBolt)
        {
            W.ArcClash(At,Axis,B->Id);
            if (B->Source->Def(B->Id).Schools&8)
            {
                Fragments(W,B->Id,At,true,Rules(W).ClashChips);
                // The shattered ice can feed a live circuit, without paying a direct hit.
                Relay(W,A->Id,At,nullptr);
            }
        }
        else
        {
            W.Vaporize(At,Axis);
            if ((W.Def(A->Id).Schools | B->Source->Def(B->Id).Schools)&1)
                W.Conduct(At-FVector(0,0,55),At+FVector(0,0,100));
            Fragments(W,B->Id,At,true,Rules(W).ClashChips);
        }
        A->Destroy();
        B->Destroy();
    }
}

void UArcaneWeaving::Vaporize_Implementation(FVector_NetQuantize At, FVector_NetQuantizeNormal ClashAxis)
{
    if (GetNetMode()==NM_DedicatedServer) return;
    const auto& V = FSpellWorld::Rules(*this);
    auto* Cloud = V.VaporCloud ? V.VaporCloud.Get() : Def(ETechnique::SteamVeil).Travel.Get();
    auto* Flash = V.VaporFlash ? V.VaporFlash.Get() : VeilStyle ? VeilStyle->Flash.Get() : nullptr;
    const FVector Side = FVector::CrossProduct(FVector::UpVector,ClashAxis).GetSafeNormal(UE_SMALL_NUMBER,FVector::RightVector);
    auto Puff = [this,&V](UNiagaraSystem* System,FVector Where,float Size,float Seconds)
    {
        if (!System || V.VaporScale<=0) return;
        auto* FX = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this,System,Where,FRotator::ZeroRotator,
            FVector(Size*V.VaporScale),true,true,ENCPoolMethod::None,false);
        if (!FX) return;
        FX->ComponentTags.Add(TEXT("ProjectileSteam"));
        FX->AdvanceSimulation(3,1.f/60.f);
        FTimerHandle Timer;
        GetWorld()->GetTimerManager().SetTimer(Timer,FTimerDelegate::CreateWeakLambda(FX,[FX]{
            FX->Deactivate();
        }),Seconds,false);
    };
    Puff(Flash,At,1.2f,.12f);
    Puff(Cloud,At,1.f,V.VaporSeconds);
    Puff(Cloud,At+Side*48+FVector(0,0,21),.68f,V.VaporSeconds*.6f);
    Puff(Cloud,At-Side*52,.78f,V.VaporSeconds*.75f);
}

void UArcaneWeaving::ArcClash_Implementation(FVector_NetQuantize At,FVector_NetQuantizeNormal Axis,ETechnique OtherSpell)
{
    if (GetNetMode()==NM_DedicatedServer || !IsValid(Mage())) return;
    const auto& V = FSpellWorld::Rules(*this);
    const auto* Look = Def(ETechnique::ArcBolt).Look.Get();
    if (!Look || !Look->Flight.System) return;
    const bool Fire = (Def(OtherSpell).Schools&4)!=0;
    if (Fire && V.PlasmaFlashScale>0)
        PyreLayer(ETechnique::PlasmaLance,At,nullptr,V.PlasmaFlashScale,.19f);
    const FVector Side = FVector::CrossProduct(Axis,FVector::UpVector).GetSafeNormal(UE_SMALL_NUMBER,FVector::RightVector);
    const FVector High = FVector::CrossProduct(Side,Axis);
    const FVector Tips[] = {Axis*.98+High*.23, -Axis*.74-High*.14, High*.83+Side*.36,
                            Side*-.57-High*.38, High*.33-Axis*.37-Side*.32};
    int32 I = 0;
    for (const FVector& Tip : Tips)
    {
        auto* FX = ArcBoltLightning::Strike(*Mage(),Look->Flight.System,At,At+Tip*V.ForkLength,
            Look->Flight.Scale*V.LinkWidth*(I<2 ? 1.f : .58f));
        FX->ComponentTags.Add(TEXT("ArcIntercept"));
        FX->AdvanceSimulation(2,1.f/60.f);
        FTimerHandle Timer;
        GetWorld()->GetTimerManager().SetTimer(Timer,FTimerDelegate::CreateWeakLambda(FX,[FX]{
            FX->DestroyComponent();
        }),V.LinkSeconds*(1.24f-.14f*I++),false);
    }
}
