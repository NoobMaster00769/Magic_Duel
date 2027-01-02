#pragma once

#include "Components/PointLightComponent.h"
#include "HAL/IConsoleManager.h"
#include "TimerManager.h"

namespace PyreLight
{
inline void Glow(AActor& Owner, USceneComponent* Parent, FVector Position, float Power, float Reach, float Duration = 0.f)
{
    static TAutoConsoleVariable<float> Scale(TEXT("Mage.Pyre.LightScale"), 1.f,
        TEXT("Brightness of new native Pyre lights. Zero disables them."));
    Power *= FMath::Clamp(Scale.GetValueOnGameThread(), 0.f, 4.f);
    if (Power <= 0 || Owner.GetNetMode() == NM_DedicatedServer)
        return;

    auto* Light = NewObject<UPointLightComponent>(&Owner);
    Light->SetMobility(EComponentMobility::Movable);
    Light->SetCastShadows(false);
    Light->SetIntensityUnits(ELightUnits::Candelas);
    Light->SetIntensity(Power);
    Light->SetAttenuationRadius(Reach);
    Light->SetSourceRadius(48.f);
    Light->SetLightColor(FLinearColor(1.f, .195f, .028f));
    if (Parent)
    {
        Light->SetupAttachment(Parent);
        Light->SetRelativeLocation(Position);
    }
    else
        Light->SetWorldLocation(Position);
    Light->RegisterComponent();

    // Attached lights die with the form. Impact light fades independently of the caster.
    if (Duration > 0.f)
    {
        constexpr int32 Steps = 12;
        for (int32 i = 1; i <= Steps; ++i)
        {
            FTimerHandle Handle;
            const float T = float(i) / Steps;
            Owner.GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(Light, [Light, Power, T] {
                if (T >= 1.f)
                    Light->DestroyComponent();
                else
                    Light->SetIntensity(Power * FMath::Square(1.f - T));
            }), Duration * T, false);
        }
    }
}
}
