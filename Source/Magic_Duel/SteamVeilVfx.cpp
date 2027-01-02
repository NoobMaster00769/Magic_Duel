#include "SteamVeilVfx.h"
#include "ArcaneWeaving.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "TimerManager.h"

void AWeaveForm::StartVeil(UNiagaraSystem* Cloud)
{
    const auto& V = *Source->VeilStyle;
    const int32 Count = FMath::Clamp(V.Clusters,1,10);
    const float TravelScale = Source->Art(Id) ? Source->Art(Id)->TravelScale : 1.f;
    FRandomStream Rng(FMath::RoundToInt(Birth*1000.f));

    // Prepare field-owned components before scheduling. A Repulse destroys the field
    // and all remaining layers together, including any that have yet to ignite.
    auto Layer = [this](UNiagaraSystem* System, FVector Offset, float Yaw, float Size, FName Tag)
    {
        if (!System || Size <= 0)
            return static_cast<UNiagaraComponent*>(nullptr);
        auto* FX = NewObject<UNiagaraComponent>(this);
        FX->SetAutoActivate(false);
        FX->SetupAttachment(RootComponent);
        FX->SetAsset(System);
        FX->SetRelativeTransform(FTransform(FRotator(0,Yaw,0),Offset,FVector(Size)));
        FX->ComponentTags.Add(Tag);
        FX->RegisterComponent();
        return FX;
    };
    auto Delay = [this](float Seconds, auto Action)
    {
        FTimerHandle Timer;
        GetWorldTimerManager().SetTimer(Timer,FTimerDelegate::CreateWeakLambda(this,Action),
                                        FMath::Max(.001f,Seconds),false);
    };
    auto Light = [Delay](UNiagaraComponent* FX,float When)
    {
        if (FX)
            Delay(When,[FX]{ FX->Activate(); });
    };

    // Each steam column rises from the same fracture as its fire and ice.
    for (int32 i=0; i<Count; ++i)
    {
        const float Yaw = i*137.508f + Rng.FRandRange(-14.f,14.f);
        const float Reach = Radius*V.Spread*FMath::Sqrt(i/float(FMath::Max(1,Count-1)));
        const FVector Site = FRotator(0,Yaw,0).Vector()*Reach;
        const float Size = V.IceScale*Rng.FRandRange(.82f,1.21f);
        // Nearest vents ignite first. Distant ice remains visible beyond the advancing heat.
        const float Rise = V.Stagger*i;
        const float Burn = Rise+V.HeatDelay+Rise*.42f;
        const float Boil = Burn+V.BoilDelay;
        if (auto* Ice = Layer(V.Ice,Site,Yaw,Size,TEXT("VeilIce")))
        {
            Light(Ice,Rise);
            // Compress vertically while fire travels up through the collapsing crystal.
            for (int32 Step=1; Step<=16; ++Step)
            {
                const float T = Step/16.f;
                Delay(Burn+V.MeltTime*T,[Ice,Size,T] {
                    if (T >= 1.f)
                        Ice->DeactivateImmediate();
                    else
                        Ice->SetRelativeScale3D(FVector(Size*(1.f-.52f*T),Size*(1.f-.52f*T),Size*(1.f-T*T*(3.f-2.f*T))));
                });
            }
        }
        Delay(Burn,[this,Site,Power=V.FireScale,Life=V.MeltTime] {
            if (IsValid(Source))
                Source->PyreLayer(Id,Site+FVector(0,0,36),RootComponent,Power,Life);
        });
        Light(Layer(V.Flare,Site+FVector(0,0,43),Yaw,V.FireScale,TEXT("VeilFire")),Burn);
        Light(Layer(V.Flash,Site+FVector(0,0,72),Yaw,V.FlashScale,TEXT("VeilFlash")),Boil);
        const FVector Height(0,0,V.CloudHeight*Rng.FRandRange(.56f,1.34f));
        if (auto* Bank = Layer(Cloud,Site+Height,Yaw,V.CloudScale*TravelScale,TEXT("VeilCloud")))
        {
            Light(Bank,Boil);
            // Roll each puff off its melting shard into the common steam bank.
            const FVector Origin = Site + Height;
            const FVector Drift = -Site*.42f + FVector(0,0,V.CloudHeight*.96f);
            for (int32 Step=0; Step<=12; ++Step)
            {
                const float F = Step/12.f;
                Delay(Boil+F*FMath::Max(.1f,V.MeltTime)+.001f,[Bank,Origin,Drift,F] {
                    Bank->SetRelativeLocation(Origin+Drift*(F*(2.f-F)));
                });
            }
            Delay(FMath::Max(Boil+.05f,Expires-Source->Now()-V.FadeLead),[Bank]{ Bank->Deactivate(); });
        }
    }
}
