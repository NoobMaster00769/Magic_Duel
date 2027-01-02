#include "ArcaneWeaving.h"
#include "SpellWorld.h"
#include "Components/CapsuleComponent.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "DrawDebugHelpers.h"
#include "EngineUtils.h"
#include "Engine/StaticMesh.h"
#include "Camera/CameraComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "ChainDischargeVfx.h"
#include "StormflightVfx.h"
#include "ThunderDiveVfx.h"
#include "PlasmaLanceVfx.h"
#include "SupernovaVfx.h"
#include "CryoDischargeVfx.h"
#include "FrozenCircuitVfx.h"
#include "MeteorForgeVfx.h"
#include "CometRushVfx.h"
#include "OrbitArsenalVfx.h"
#include "GlacialPrisonVfx.h"
#include "SteamVeilVfx.h"
#include "PyreStyles.h"
#include "Materials/MaterialInterface.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "MageAnimationData.h"
#include "MageCharacter.h"
#include "MageCombatAttributes.h"
#include "MageCombatEffect.h"
#include "MagePlayerState.h"
#include "MageSandbox.h"
#include "MageSpellData.h"
#include "MageSpellVfx.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Sound/SoundBase.h"

using Tech = ETechnique;
using PhaseType = EWeavePhase;
using Cmd = EWeaveCommand;

UArcaneWeaving::UArcaneWeaving()
{
    static ConstructorHelpers::FObjectFinderOptional<USpellImpactLibrary> ImpactAsset(
        TEXT("/Game/Spells/DA_SpellImpacts.DA_SpellImpacts"));
    Impacts = ImpactAsset.Get();
    static ConstructorHelpers::FObjectFinderOptional<USpellWorldRules> ArenaRules(
        TEXT("/Game/Spells/DA_SpellWorld.DA_SpellWorld"));
    WorldRules = ArenaRules.Get();
    auto Asset = [](const FString& Name) {
        return FSoftObjectPath(TEXT("/Game/MyVFX/Fusion/Body/") + Name + TEXT(".") + Name);
    };
    auto Layer = [&](const FString& Name) {
        FFusionLayer L;
        L.System = TSoftObjectPtr<UNiagaraSystem>(Asset(TEXT("NS_") + Name));
        L.Material = TSoftObjectPtr<UMaterialInterface>(Asset(TEXT("MI_") + Name));
        return L;
    };
    auto Pair = [&](int Mask, FString A, FString B) {
        auto& Look = FusionLooks.Add(Mask);
        Look.Skin = TSoftObjectPtr<UMaterialInterface>(Asset(TEXT("MI_") + A + B));
        if (Mask & 2)
            Look.WindSheets = TSoftObjectPtr<UMaterialInterface>(Asset(TEXT("MI_Gust_") + A + B));
        Look.First = Layer(A);
        Look.Second = Layer(B);
        Look.Contact = Layer(TEXT("Contact"));
        Look.Contact.Material = TSoftObjectPtr<UMaterialInterface>(Asset(TEXT("MI_Contact_") + A + B));
        if (Mask == 6 || Mask == 10)
            Look.Contact.System = Layer(TEXT("Drift")).System;
        else if (!(Mask & 2))
            Look.Contact.System = Layer(TEXT("Reaction_") + A + B).System;
    };
    Pair(3, TEXT("Tempest"), TEXT("Air"));
    Pair(5, TEXT("Tempest"), TEXT("Pyre"));
    Pair(6, TEXT("Air"), TEXT("Pyre"));
    Pair(9, TEXT("Tempest"), TEXT("Frost"));
    Pair(10, TEXT("Air"), TEXT("Frost"));
    Pair(12, TEXT("Pyre"), TEXT("Frost"));
    static ConstructorHelpers::FObjectFinderOptional<UNiagaraSystem> Body(
        TEXT("/Game/MyVFX/Tempest/NS_BodyLightning.NS_BodyLightning"));
    static ConstructorHelpers::FObjectFinderOptional<UNiagaraSystem> StrikeFX(
        TEXT("/Game/MyVFX/Tempest/NS_StylizedLightning.NS_StylizedLightning"));
    BodyLightning = Body.Get();
    GroundLightning = StrikeFX.Get();
    static ConstructorHelpers::FObjectFinderOptional<UChainDischargeVfx> ChainStyle(
        TEXT("/Game/VFX/Chosen/02_ChainDischarge/DA_ChainLightning.DA_ChainLightning"));
    if (FPackageName::DoesPackageExist(TEXT("/Game/VFX/Chosen/02_ChainDischarge/DA_ChainLightning")))
        ChainPresentation = ChainStyle.Get();
    static ConstructorHelpers::FObjectFinderOptional<UStormflightVfx> FlightStyle(
        TEXT("/Game/VFX/Chosen/17_Stormflight/DA_StormflightLightning.DA_StormflightLightning"));
    if (FPackageName::DoesPackageExist(TEXT("/Game/VFX/Chosen/17_Stormflight/DA_StormflightLightning")))
        StormStyle = FlightStyle.Get();
    static ConstructorHelpers::FObjectFinderOptional<UThunderDiveVfx> SlamStyle(
        TEXT("/Game/VFX/Chosen/18_ThunderDive/DA_DiveLightning.DA_DiveLightning"));
    if (FPackageName::DoesPackageExist(TEXT("/Game/VFX/Chosen/18_ThunderDive/DA_DiveLightning")))
        DiveStyle = SlamStyle.Get();
    static ConstructorHelpers::FObjectFinderOptional<UPlasmaLanceVfx> LanceStyle(
        TEXT("/Game/VFX/Chosen/19_PlasmaLance/DA_PlasmaLightning.DA_PlasmaLightning"));
    if (FPackageName::DoesPackageExist(TEXT("/Game/VFX/Chosen/19_PlasmaLance/DA_PlasmaLightning")))
        PlasmaStyle = LanceStyle.Get();
    static ConstructorHelpers::FObjectFinderOptional<USupernovaVfx> NovaSettings(
        TEXT("/Game/VFX/Chosen/20_Supernova/DA_Supernova.DA_Supernova"));
    if (FPackageName::DoesPackageExist(TEXT("/Game/VFX/Chosen/20_Supernova/DA_Supernova")))
        NovaStyle = NovaSettings.Get();
    static ConstructorHelpers::FObjectFinderOptional<UCryoDischargeVfx> CryoSettings(
        TEXT("/Game/VFX/Chosen/21_CryoDischarge/DA_CryoLightning.DA_CryoLightning"));
    if (FPackageName::DoesPackageExist(TEXT("/Game/VFX/Chosen/21_CryoDischarge/DA_CryoLightning")))
        CryoStyle = CryoSettings.Get();
    static ConstructorHelpers::FObjectFinderOptional<UFrozenCircuitVfx> CircuitSettings(
        TEXT("/Game/VFX/Chosen/22_FrozenCircuit/DA_FrozenCircuit.DA_FrozenCircuit"));
    if (FPackageName::DoesPackageExist(TEXT("/Game/VFX/Chosen/22_FrozenCircuit/DA_FrozenCircuit")))
        CircuitStyle = CircuitSettings.Get();
    static ConstructorHelpers::FObjectFinderOptional<UMeteorForgeVfx> ForgeSettings(
        TEXT("/Game/VFX/Chosen/23_MeteorForge/DA_ForgeRain.DA_ForgeRain"));
    if (FPackageName::DoesPackageExist(TEXT("/Game/VFX/Chosen/23_MeteorForge/DA_ForgeRain")))
        ForgeStyle = ForgeSettings.Get();
    static ConstructorHelpers::FObjectFinderOptional<UCometRushVfx> RushSettings(
        TEXT("/Game/VFX/Chosen/24_CometRush/DA_CometRush.DA_CometRush"));
    if (FPackageName::DoesPackageExist(TEXT("/Game/VFX/Chosen/24_CometRush/DA_CometRush")))
        RushStyle = RushSettings.Get();
    static ConstructorHelpers::FObjectFinderOptional<UOrbitArsenalVfx> ArsenalSettings(
        TEXT("/Game/VFX/Chosen/25_OrbitArsenal/DA_OrbitArsenal.DA_OrbitArsenal"));
    if (FPackageName::DoesPackageExist(TEXT("/Game/VFX/Chosen/25_OrbitArsenal/DA_OrbitArsenal")))
        ArsenalStyle = ArsenalSettings.Get();
    static ConstructorHelpers::FObjectFinderOptional<UGlacialPrisonVfx> BlizzardSettings(
        TEXT("/Game/VFX/Chosen/26_GlacialPrison/DA_Blizzard.DA_Blizzard"));
    if (FPackageName::DoesPackageExist(TEXT("/Game/VFX/Chosen/26_GlacialPrison/DA_Blizzard")))
        BlizzardStyle = BlizzardSettings.Get();
    static ConstructorHelpers::FObjectFinderOptional<USteamVeilVfx> VeilSettings(
        TEXT("/Game/VFX/Chosen/28_SteamVeil/DA_SteamVeil.DA_SteamVeil"));
    if (FPackageName::DoesPackageExist(TEXT("/Game/VFX/Chosen/28_SteamVeil/DA_SteamVeil")))
        VeilStyle = VeilSettings.Get();
    static ConstructorHelpers::FObjectFinderOptional<UPyreStyles> Flames(
        TEXT("/Game/MyVFX/Flame/Spells/DA_PyreStyles.DA_PyreStyles"));
    if (FPackageName::DoesPackageExist(TEXT("/Game/MyVFX/Flame/Spells/DA_PyreStyles")))
        PyreStyles = Flames.Get();
    static ConstructorHelpers::FObjectFinderOptional<UNiagaraSystem> Fire(TEXT("/Game/MyVFX/Flame/NS_FlameBody.NS_FlameBody"));
    static ConstructorHelpers::FObjectFinderOptional<UMaterialInterface> Ember(TEXT("/Game/MyVFX/Materials/M_OverlayFlames_Inst.M_OverlayFlames_Inst"));
    static ConstructorHelpers::FObjectFinderOptional<UNiagaraSystem> Ice(TEXT("/Game/MyVFX/Frost/NS_FrostBody.NS_FrostBody"));
    static ConstructorHelpers::FObjectFinderOptional<UMaterialInterface> Rime(TEXT("/Game/MyVFX/Frost/MI_OverlayFrost.MI_OverlayFrost"));
    static ConstructorHelpers::FObjectFinderOptional<UNiagaraSystem> Wind(TEXT("/Game/MyVFX/Air/NS_AirCharge.NS_AirCharge"));
    static ConstructorHelpers::FObjectFinderOptional<UMaterialInterface> Breeze(TEXT("/Game/MyVFX/Air/MI_AirChargeOverlay.MI_AirChargeOverlay"));
    static ConstructorHelpers::FObjectFinderOptional<UMaterialInterface> Lightning(TEXT("/Game/MyVFX/Tempest/MI_LightningOverlay.MI_LightningOverlay"));
    AirBody = Wind.Get();
    AirOverlay = Breeze.Get();
    LightningOverlay = Lightning.Get();
    FlameBody = Fire.Get();
    FlameOverlay = Ember.Get();
    FrostBody = Ice.Get();
    FrostOverlay = Rime.Get();
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
    InkPlane = Plane.Object;
    // Subdivided open strip for the wind material to bend and taper.
    static ConstructorHelpers::FObjectFinder<UStaticMesh> WindGrid(TEXT("/Game/MyVFX/Air/SM_GustSheet.SM_GustSheet"));
    FunnelMesh = WindGrid.Object;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Basalt(
        TEXT("/Game/CobaltVFXStarter/Meshes/SM_CVX_Rock.SM_CVX_Rock"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Lava(
        TEXT("/Game/MyVFX/Spells/Elemental/Instances/MI_Meteor.MI_Meteor"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Warning(
        TEXT("/Game/VFX/Chosen/23_MeteorForge/MI_ForgeWarning.MI_ForgeWarning"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> TailInk(
        TEXT("/Game/MyVFX/Spells/Elemental/Instances/MI_MeteorWake.MI_MeteorWake"));
    Rules.MeteorTail = TailInk.Object;
    Rules.MeteorMesh = Basalt.Object;
    Rules.MeteorSurface = Lava.Object;
    Rules.WarningMaterial = Warning.Object;
    PrimaryComponentTick.bCanEverTick = true;
    SetIsReplicatedByDefault(true);

    Ends.Init(0, Rules.Techniques.Num());
}
FWeaveRules::FWeaveRules()
{
    QuillMaterial =
        TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/VFX/Inscription/MI_Quill.MI_Quill")));
    auto CastingSystem = [](const TCHAR* Name) {
        return TSoftObjectPtr<UNiagaraSystem>(FSoftObjectPath(FString::Printf(
            TEXT("/Game/MyVFX/Magic_Circles/Systems/NS_%s.NS_%s"), Name, Name)));
    };
    const TCHAR *Seals[] = {TEXT("Tempest"), TEXT("Air"), TEXT("Pyre"), TEXT("Frost")};
    const TCHAR *Effects[] = {TEXT("Lightning"), TEXT("Soul"), TEXT("Fire"), TEXT("Mana")};
    FLinearColor Colors[] = {FLinearColor(.05f, .5f, 1), FLinearColor(.58f, .04f, 1), FLinearColor(1, .16f, .01f),
                             FLinearColor(.24f, 1, 1)};
    for (int j = 0; j < 4; j++)
    {
        auto &S = Styles.Add(1 << j);
        S.Ink = Colors[j];
        S.SealSystem = CastingSystem(Seals[j]);
        S.SealMaterial = TSoftObjectPtr<UMaterialInterface>(
            FSoftObjectPath(FString::Printf(TEXT("/Game/MyVFX/Magic_Circles/Disciplines/MI_%s.MI_%s"), Seals[j], Seals[j])));
        S.Aura = TSoftObjectPtr<UNiagaraSystem>(FSoftObjectPath(
            FString::Printf(TEXT("/Game/Free_Spells/VFX_Niagara/NS_Free_Spells_Aura_%s.NS_Free_Spells_Aura_%s"),
                            Effects[j], Effects[j])));
    }
    const TCHAR *Pairs[] = {TEXT("TempestAir"),  TEXT("TempestPyre"),    TEXT("TempestFrost"),
                            TEXT("AirPyre"), TEXT("AirFrost"), TEXT("PyreFrost")};
    const float Degrees[] = {132, -24, 12, -56, 72, -96};
    const float Durations[] = {.54f, .42f, .57f, .49f, .62f, .58f};
    int PairIndex = 0;
    for (int j = 0; j < 4; j++)
        for (int k = j + 1; k < 4; k++)
        {
            auto &S = Styles.Add((1 << j) | (1 << k));
            S.Ink = (Colors[j] + Colors[k]) * .5f;
            S.EntryDegrees = Degrees[PairIndex];
            S.MergeSeconds = Durations[PairIndex];
            auto Name = Pairs[PairIndex++];
            S.SealSystem = CastingSystem(Name);
            S.SealMaterial = TSoftObjectPtr<UMaterialInterface>(
                FSoftObjectPath(FString::Printf(TEXT("/Game/MyVFX/Magic_Circles/Fusions/MI_%s.MI_%s"), Name, Name)));
        }
    auto Add = [this](Tech Id, const TCHAR *Label, int32 Schools, EWeaveForm Form, const TCHAR *Tag, float Cost,
                      float CD, float Build, float CastTime, float Recovery, float Damage, float Radius, float Range,
                      float Duration, float Force) {
        FTechnique &T = Techniques.AddDefaulted_GetRef();
        T.Id = Id;
        T.Finish = (int)Id < 16 ? EFinish(int(Id) % 4) : int(Id) % 2 ? EFinish::Right : EFinish::Left;
        T.Targeting = Form == EWeaveForm::Ground ? ESpellAim::Ground
                      : Form == EWeaveForm::Self ? ESpellAim::Self
                      : Form == EWeaveForm::Dash ? ESpellAim::Movement
                      : Form == EWeaveForm::Wave ? ESpellAim::Direction
                                                 : ESpellAim::Assisted;
        T.Deflectable = Form == EWeaveForm::Shot || Id == Tech::OrbitArsenal;
        T.Amplifiable =
            Id == Tech::ArcBolt || Id == Tech::ChainDischarge || Id == Tech::PlasmaLance || Id == Tech::CryoDischarge;
        T.ConvertsChill = Id == Tech::Shatter || Id == Tech::ThermalShock;
        if (Id == Tech::FrostNova || Id == Tech::Encroach || Id == Tech::IceLance || Id == Tech::CryoDischarge ||
            Id == Tech::OrbitArsenal)
            T.ChillSeconds = 2;
        if (Id == Tech::Encroach)
            T.InitialDamage = 25;
        if (Id == Tech::FrozenCircuit)
        {
            T.DamageLimit = 100;
            T.ChillSeconds = .65f;
        }
        if (Id == Tech::InfernoField)
            T.DamageLimit = 140;
        if (Id == Tech::SteamVeil)
            T.DamageLimit = 80;
        if (Id == Tech::Shatter)
            T.BonusDamage = 60;
        if (Id == Tech::ThermalShock)
            T.BonusDamage = 65;
        if (Id == Tech::ThunderDive)
            T.BonusDamage = 50;
        if (Id == Tech::CometRush)
            T.BonusDamage = 30;
        T.Label = Label;
        T.Schools = Schools;
        T.Form = Form;
        T.AnimationTag = Tag;
        T.Cost = Cost;
        T.Cooldown = CD;
        T.Construction = Build;
        T.Startup = CastTime;
        T.Recovery = Recovery;
        T.Damage = Damage;
        T.Radius = Radius;
        T.SpeedOrRange = Range;
        T.Duration = Duration;
        T.Force = Force;
        if (Form == EWeaveForm::Shot && Radius < 60)
            T.HitRadius = Radius;
    };
    Add(Tech::ArcBolt, TEXT("Arc Bolt"), 1, EWeaveForm::Shot, TEXT("Spell.Storm.ArcBolt"), 8, 1.5, .28f, .17f, .24f, 85,
        28, 3500, 0, 0);
    Add(Tech::ChainDischarge, TEXT("Chain Discharge"), 1, EWeaveForm::Ray, TEXT("Spell.Storm.Thunderline"), 16, 5, .4f,
        .32f, .42f, 65, 590, 1700, 0, 0);
    Add(Tech::Overcharge, TEXT("Overcharge"), 1, EWeaveForm::Self, TEXT("Spell.Storm.StaticField"), 14, 7, .35f, .35f,
        .28f, 0, 0, 0, 6, 0);
    Add(Tech::FlashPropulsion, TEXT("Flash Propulsion"), 1, EWeaveForm::Dash, TEXT("Spell.Storm.ArcBolt"), 12, 4, .3f,
        .16f, .26f, 50, 135, 1750, .22f, 0);
    Add(Tech::Repulse, TEXT("Pressure Burst"), 2, EWeaveForm::Self, TEXT("Spell.Gravity.RepulseWave"), 10, 3, .35f, .26f, .36f,
        55, 470, 1150, 0, 0);
    Add(Tech::Grasp, TEXT("Vortex Snare"), 2, EWeaveForm::Ground, TEXT("Spell.Gravity.SingularitySeed"), 14, 5, .45f, .39f,
        .43f, 30, 395, 1800, 0, 1050);
    Add(Tech::Ascension, TEXT("Updraft"), 2, EWeaveForm::Self, TEXT("Spell.Gravity.Orbit"), 12, 5, .32f, .18f, .2f, 0,
        0, 780, 1.2f, 0);
    Add(Tech::ImpactDrive, TEXT("Gale Drive"), 2, EWeaveForm::Dash, TEXT("Spell.Gravity.EventHorizon"), 18, 6, .42f,
        .3f, .48f, 115, 205, 1900, .39f, 630);
    Add(Tech::Fireball, TEXT("Fireball"), 4, EWeaveForm::Shot, TEXT("Spell.Echo.PulseRing"), 10, 2.5, .36f, .32f, .36f,
        105, 230, 1850, 0, 0);
    Add(Tech::Eruption, TEXT("Eruption"), 4, EWeaveForm::Ground, TEXT("Spell.Echo.Crescendo"), 18, 7, .5f, .72f, .55f,
        145, 320, 2150, 0, 450);
    Add(Tech::FlameSurge, TEXT("Flame Surge"), 4, EWeaveForm::Wave, TEXT("Spell.Echo.Disrupt"), 14, 4, .37f, .24f, .36f,
        90, 165, 1650, .72f, 0);
    Add(Tech::InfernoField, TEXT("Inferno Field"), 4, EWeaveForm::Ground, TEXT("Spell.Echo.PulseRing"), 20, 9, .55f,
        .65f, .62f, 35, 345, 1850, 4, 0);
    Add(Tech::IceLance, TEXT("Ice Lance"), 8, EWeaveForm::Shot, TEXT("Spell.Prism.ShardVolley"), 10, 2, .32f, .22f,
        .32f, 90, 30, 2780, 2, 0);
    Add(Tech::FrostNova, TEXT("Frost Nova"), 8, EWeaveForm::Self, TEXT("Spell.Prism.CathedralOfLight"), 15, 6, .42f,
        .34f, .45f, 45, 440, 0, 2, 0);
    Add(Tech::Encroach, TEXT("Encroach"), 8, EWeaveForm::Ground, TEXT("Spell.Prism.Lattice"), 16, 6, .45f, .46f, .48f,
        15, 375, 880, 3.4f, 0);
    Add(Tech::Shatter, TEXT("Shatter"), 8, EWeaveForm::Ray, TEXT("Spell.Prism.RefractionWall"), 18, 7, .39f, .33f, .39f,
        130, 230, 1450, 0, 0);
    Add(Tech::Stormflight, TEXT("Stormflight"), 3, EWeaveForm::Self, TEXT("Spell.Storm.StaticField"), 26, 10, .9f, .32f,
        .25f, 0, 0, 900, 3.5f, 0);
    Add(Tech::ThunderDive, TEXT("Thunder Dive"), 3, EWeaveForm::Ground, TEXT("Spell.Storm.TempestArray"), 28, 9, 1,
        .48f, .75f, 130, 325, 1450, .7f, 540);
    Add(Tech::PlasmaLance, TEXT("Plasma Lance"), 5, EWeaveForm::Shot, TEXT("Spell.Storm.Thunderline"), 26, 8, .88f,
        .68f, .63f, 175, 40, 4400, 0, 0);
    Add(Tech::Supernova, TEXT("Supernova"), 5, EWeaveForm::Ground, TEXT("Spell.Storm.TempestArray"), 32, 12, 1.15f,
        .95f, .9f, 190, 625, 1850, .42f, 840);
    Add(Tech::CryoDischarge, TEXT("Cryo Discharge"), 9, EWeaveForm::Shot, TEXT("Spell.Prism.ShardVolley"), 22, 6, .85f,
        .42f, .49f, 115, 280, 2300, 2, 0);
    Add(Tech::FrozenCircuit, TEXT("Frozen Circuit"), 9, EWeaveForm::Ground, TEXT("Spell.Storm.StaticField"), 26, 9, 1,
        .68f, .67f, 25, 440, 1750, 4, 0);
    Add(Tech::MeteorForge, TEXT("Meteor Forge"), 6, EWeaveForm::Ground, TEXT("Spell.Echo.Crescendo"), 28, 10, 1.15f,
        .87f, .83f, 180, 445, 2400, 1.05f, 650);
    Add(Tech::CometRush, TEXT("Comet Rush"), 6, EWeaveForm::Dash, TEXT("Spell.Echo.Disrupt"), 24, 8, .85f, .39f, .58f,
        125, 245, 2100, .46f, 790);
    Add(Tech::OrbitArsenal, TEXT("Orbit Arsenal"), 10, EWeaveForm::Self, TEXT("Spell.Gravity.Orbit"), 24, 9, 1, .5f,
        .31f, 55, 30, 2400, 8, 0);
    Add(Tech::GlacialPrison, TEXT("Glacial Prison"), 10, EWeaveForm::Ground, TEXT("Spell.Prism.RefractionWall"), 30, 12,
        1, .74f, .65f, 70, 230, 1650, 3, 0);
    Add(Tech::ThermalShock, TEXT("Thermal Shock"), 12, EWeaveForm::Ground, TEXT("Spell.Prism.CathedralOfLight"), 28, 9,
        .85f, .5f, .52f, 125, 240, 1550, .36f, 0);
    Add(Tech::SteamVeil, TEXT("Steam Veil"), 12, EWeaveForm::Ground, TEXT("Spell.Echo.Refrain"), 24, 9, .82f, .34f,
        .38f, 20, 440, 1850, 4, 0);
}

void UArcaneWeaving::GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UArcaneWeaving, SlipUntil);
    DOREPLIFETIME(UArcaneWeaving, Ink);
    DOREPLIFETIME(UArcaneWeaving, Feedback);
    DOREPLIFETIME(UArcaneWeaving, Phase);
    DOREPLIFETIME(UArcaneWeaving, Current);
    DOREPLIFETIME(UArcaneWeaving, Ends);
    DOREPLIFETIME(UArcaneWeaving, Shots);
    DOREPLIFETIME(UArcaneWeaving, Rival);
    DOREPLIFETIME(UArcaneWeaving, Point);
    DOREPLIFETIME(UArcaneWeaving, Locked);
    DOREPLIFETIME(UArcaneWeaving, Manual);
    DOREPLIFETIME(UArcaneWeaving, Bot);
    DOREPLIFETIME(UArcaneWeaving, Wins);
    DOREPLIFETIME(UArcaneWeaving, Shards);
    DOREPLIFETIME(UArcaneWeaving, Until);
    DOREPLIFETIME(UArcaneWeaving, HeldUntil);
    DOREPLIFETIME(UArcaneWeaving, HeldPhase);
    DOREPLIFETIME(UArcaneWeaving, Started);
    DOREPLIFETIME(UArcaneWeaving, DodgeEnd);
    DOREPLIFETIME(UArcaneWeaving, Chill);
    DOREPLIFETIME(UArcaneWeaving, Frozen);
    DOREPLIFETIME(UArcaneWeaving, Blind);
    DOREPLIFETIME(UArcaneWeaving, Flight);
    DOREPLIFETIME(UArcaneWeaving, Charge);
    DOREPLIFETIME(UArcaneWeaving, FloatEnd);
}
AMageCharacter *UArcaneWeaving::Mage() const
{
    return CastChecked<AMageCharacter>(GetOwner());
}
UAbilitySystemComponent *UArcaneWeaving::ASC() const
{
    return Mage()->GetAbilitySystemComponent();
}
UArcaneWeaving *UArcaneWeaving::Other() const
{
    return IsValid(Rival) ? Rival->FindComponentByClass<UArcaneWeaving>() : nullptr;
}
float UArcaneWeaving::Now() const
{
    auto *GS = GetWorld()->GetGameState();
    return GS ? GS->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
}
float UArcaneWeaving::Mana() const
{
    return ASC() ? ASC()->GetNumericAttribute(UMageCombatAttributes::GetManaAttribute()) : 0;
}
float UArcaneWeaving::Health() const
{
    return ASC() ? ASC()->GetNumericAttribute(UMageCombatAttributes::GetHealthAttribute()) : 0;
}
void UArcaneWeaving::ChangeMana(float Delta)
{
    MageCombat::ApplyDelta(*ASC(), *ASC(), UMageManaDelta::StaticClass(), Delta);
}
UInkCollection::UInkCollection()
{
    for (int i = 0; i < (int)ETechnique::Count; i++)
        Spells.AddDefaulted_GetRef().Spell = ETechnique(i);
}
const FInkCue *UArcaneWeaving::Art(ETechnique Spell) const
{
    return Artwork ? Artwork->Spells.FindByPredicate([Spell](const FInkCue &Cue) { return Cue.Spell == Spell; })
                   : nullptr;
}
void UArcaneWeaving::BeginPlay()
{
    Super::BeginPlay();
    if (Mage()->HasAuthority())
        Mage()->GetCapsuleComponent()->OnComponentHit.AddDynamic(this, &UArcaneWeaving::OnSpellWall);
    Home = Mage()->GetActorTransform();
    Walk = Mage()->GetCharacterMovement()->MaxWalkSpeed;
    Gravity = Mage()->GetCharacterMovement()->GravityScale;
    const auto *GS = GetWorld()->GetGameState();
    const auto *Settings = GetWorld()->GetAuthGameMode<AMageGameMode>();
    if (!Settings && GS)
        Settings = GS->GetDefaultGameMode<AMageGameMode>();
    if (Settings)
        Rules = Settings->InscriptionPreset ? Settings->InscriptionPreset->Rules : Settings->WeaveRules;
    const auto *Defaults = GetDefault<UArcaneWeaving>();
    if (!Rules.MeteorTail)
        Rules.MeteorTail = Defaults->Rules.MeteorTail;
    if (!Rules.MeteorMesh)
        Rules.MeteorMesh = Defaults->Rules.MeteorMesh;
    if (!Rules.MeteorSurface)
        Rules.MeteorSurface = Defaults->Rules.MeteorSurface;
    if (!Rules.WarningMaterial)
        Rules.WarningMaterial = Defaults->Rules.WarningMaterial;
    Artwork = Settings ? Settings->SpellArtwork : nullptr;
    if (GetNetMode() != NM_DedicatedServer)
    {
        for (const auto &It : Defaults->Rules.Styles)
        {
            auto &S = Rules.Styles.FindOrAdd(It.Key, It.Value);
            if (S.SealMaterial.IsNull())
                S.SealMaterial = It.Value.SealMaterial;
        }
        InitInk();
        if (Artwork && Artwork->CombatBlur >= 0)
            if (auto *View = Mage()->FindComponentByClass<UCameraComponent>())
            {
                View->PostProcessSettings.bOverride_MotionBlurAmount = true;
                View->PostProcessSettings.MotionBlurAmount = Artwork->CombatBlur;
            }
    }
    if (Rules.Techniques.Num() != (int)Tech::Count)
        Rules.Techniques = Defaults->Rules.Techniques;
    for (int i = 0; i < Rules.Techniques.Num(); ++i)
        if ((int)Rules.Techniques[i].Id != i)
            Rules.Techniques[i] = Defaults->Rules.Techniques[i];
    // Upgrade only legacy labels in saved presets, preserving custom names.
    const TCHAR *OldNames[] = {TEXT("Repulse"), TEXT("Grasp"), TEXT("Ascension"), TEXT("Impact Drive")};
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(OldNames); ++Index)
    {
        const int32 Slot = int32(Tech::Repulse) + Index;
        if (Rules.Techniques[Slot].Label == OldNames[Index])
            Rules.Techniques[Slot].Label = Defaults->Rules.Techniques[Slot].Label;
    }
    if (Settings)
        if (auto *Library = Settings->GetPresentationLibrary())
            for (auto &T : Rules.Techniques)
                if (!T.Look)
                    T.Look = const_cast<UMageSpellVfx *>(
                        Library->Find(FGameplayTag::RequestGameplayTag(T.AnimationTag, false)));
    for (auto &T : Rules.Techniques)
        if (const auto *Cue = Art(T.Id))
        {
            if (Cue->Look)
                T.Look = Cue->Look;
            T.Travel = Cue->Travel;
            T.Burst = Cue->Burst;
            T.Sound = nullptr;
        }
}
bool UArcaneWeaving::Choosing() const
{
    return Phase == PhaseType::Drawing || Phase == PhaseType::Constructing || Phase == PhaseType::Ready;
}
void UArcaneWeaving::Enter(PhaseType P, float Time)
{
    if (P != PhaseType::Dodging)
        HeldUntil = 0;
    if (P != PhaseType::Drawing && P != PhaseType::Neutral)
        Capturing = false;
    Phase = P;
    Started = Now();
    Until = Started + Time;
}
void UArcaneWeaving::HealthChanged(const FOnAttributeChangeData &Data)
{
    if (Data.NewValue < Data.OldValue && Phase != PhaseType::Finished && Phase != PhaseType::Countdown)
        Interrupt(Rules.Flinch);
}
void UArcaneWeaving::Interrupt(float Time)
{
    if (Phase == PhaseType::Casting)
        Mage()->CancelSpellPresentation(FGameplayTag::RequestGameplayTag(Active().AnimationTag, false));
    if (Phase == PhaseType::Recovery || Phase == PhaseType::Stagger)
        Time = FMath::Max(Time, Until - Now());
    Enter(PhaseType::Stagger, Time);
}
bool UArcaneWeaving::CanFire() const
{
    return Phase == PhaseType::Ready && Now() < Until && Ends.IsValidIndex((int)Current) &&
           Ends[(int)Current] <= Now() && Mana() >= Active().Cost &&
           (Flight <= Now() || Shots > 0 || Current == Tech::ThunderDive);
}
void UArcaneWeaving::Startup()
{
    const auto &T = Active();
    if (Mana() < T.Cost || Ends[(int)Current] > Now() || (Flight > Now() && Shots <= 0 && Current != Tech::ThunderDive))
        return;
    Point = TargetPoint(T);
    Enter(PhaseType::Casting, T.Startup);
    Mage()->PlaySpellPreparation(FGameplayTag::RequestGameplayTag(T.AnimationTag, false), Aim(), T.Startup);
}
void UArcaneWeaving::Command_Implementation(Cmd Op, int32 V)
{
    if (!ASC())
        return;
    if (Op == Cmd::Bot && GetNetMode() == NM_Standalone && !Other())
    {
        SpawnBot();
        return;
    }
    if (Op == Cmd::Rematch && (Phase == PhaseType::Finished || (GetNetMode() == NM_Standalone && !Bot)))
    {
        ResetRound(true);
        if (Other())
            Other()->ResetRound(true);
        return;
    }
    if (Health() <= 0 || Phase == PhaseType::Countdown || Phase == PhaseType::Finished)
        return;
    if (Op == Cmd::Manual)
    {
        Manual = V != 0;
        return;
    }
    if (Op == Cmd::Lock)
    {
        Locked = !Locked && Rival && !HiddenBySteam();
        return;
    }
    if (Op == Cmd::Cancel && Phase == PhaseType::Dodging)
    {
        HeldUntil = 0;
        return;
    }
    if (Op == Cmd::Cancel && Choosing())
    {
        Enter(PhaseType::Recovery, Rules.CancelRecovery);
        return;
    }
    if (Op == Cmd::Dodge && (Choosing() || Phase == PhaseType::Neutral) && Now() >= DodgeEnd && Frozen <= Now())
    {
        auto *Mode = GetWorld()->GetAuthGameMode<AMageGameMode>();
        auto *Lib = Mode ? Mode->GetAnimationLibrary() : nullptr;
        if (!Lib)
            Lib = GetDefault<UMageAnimationLibrary>();
        FVector Dir = Mage()->GetCharacterMovement()->GetCurrentAcceleration().GetSafeNormal2D();
        if (Dir.IsNearlyZero())
            Dir = Bot ? Mage()->GetActorRightVector() : Mage()->GetActorForwardVector();
        // Preserve completed seals without refreshing their construction or expiry clocks.
        HeldPhase = Phase;
        HeldStart = Started;
        HeldUntil = Choosing() && (Phase != PhaseType::Drawing || Ink.Sustained) ? Until : 0;
        Mage()->StartDodgeMotion(Dir, *Lib);
        MageCombat::ApplyTimedState(*ASC(), MageTags::DodgeInvulnerable, FMath::Min(Rules.Evade, Lib->DodgeRecovery));
        DodgeEnd = Now() + Rules.DodgeCooldown;
        Enter(PhaseType::Dodging, Lib->DodgeRecovery);
        return;
    }
    if (Op == Cmd::Confirm && Phase == PhaseType::Ready)
    {
        Startup();
        return;
    }
    if (Op == Cmd::Jump && (Choosing() || Phase == PhaseType::Neutral) && Frozen <= Now() && !Floating())
        Mage()->Jump();
    if (Phase != PhaseType::Neutral)
        return;
    if (Op == Cmd::Shard && Shards > 0 && Now() < OrbitEnd)
    {
        for (TActorIterator<AWeaveForm> It(GetWorld()); It; ++It)
            if (It->Source == this && It->Kind == EFormKind::Orbit)
            {
                FVector P = It->GetActorLocation();
                It->Destroy();
                --Shards;
                Shoot(Tech::OrbitArsenal, P, (Mage()->GetActorLocation() + Aim() * 1300 - P).GetSafeNormal());
                Enter(PhaseType::Recovery, .19f);
                break;
            }
    }
}
UWeaveRelease::UWeaveRelease()
{
    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
    InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
}
void UWeaveRelease::ActivateAbility(const FGameplayAbilitySpecHandle H, const FGameplayAbilityActorInfo *Info,
                                    const FGameplayAbilityActivationInfo A, const FGameplayEventData *Event)
{
    if (auto *W = Info->AvatarActor->FindComponentByClass<UArcaneWeaving>())
        W->Release();
    EndAbility(H, Info, A, true, false);
}
void UArcaneWeaving::SetMovement()
{
    auto *M = Mage()->GetCharacterMovement();
    float Scale = Choosing()                     ? Rules.WeaveMove
                  : Phase == PhaseType::Casting  ? .36f
                  : Phase == PhaseType::Recovery ? .68f
                                                 : 1;
    const bool Air = Floating() && Phase != PhaseType::Countdown && Phase != PhaseType::Finished && Health() > 0;
    if (Air)
        Scale = 1;
    if (Phase == PhaseType::Stagger || Phase == PhaseType::Countdown || Phase == PhaseType::Finished || Frozen > Now())
        Scale = 0;
    if (Chill > Now())
        Scale *= Rules.ChillScale;
    FSpellWorld::Movement(*this);
    M->MaxWalkSpeed = Walk * Scale;
    if (Air && !InSpellFlight)
    {
        PriorBrake = M->BrakingDecelerationFlying;
        PriorSpeed = M->MaxFlySpeed;
        PriorAccel = M->MaxAcceleration;
        InSpellFlight = true;
    }
    if (Air)
    {
        M->BrakingDecelerationFlying = Rules.AirBraking;
        M->MaxAcceleration = Rules.AirAcceleration;
        M->MaxFlySpeed = (Flight > Now() ? Def(Tech::Stormflight).SpeedOrRange : Walk) * Scale;
        if (!M->IsFlying() && M->MovementMode != MOVE_None)
            M->SetMovementMode(MOVE_Flying);
    }
    else if (InSpellFlight)
    {
        M->RemoveRootMotionSource(TEXT("StormLift"));
        M->BrakingDecelerationFlying = PriorBrake;
        M->MaxFlySpeed = PriorSpeed;
        M->MaxAcceleration = PriorAccel;
        if (M->IsFlying())
            M->SetMovementMode(MOVE_Falling);
        InSpellFlight = false;
    }
}
void UArcaneWeaving::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction *Fn)
{
    Super::TickComponent(Dt, Type, Fn);
    if (!ASC())
        return;
    if (Mage()->IsLocallyControlled() && !Bot)
        HandleInput(Dt);
    SetMovement();
    PaintInk();
    MovementInk(Dt);
    UpdateStormflight();
    UpdateDiveLightning();
    UpdatePlasmaCharge();
    UpdateCometWake();
    UpdateArsenalWind();
    UpdateStrokes(Phase == PhaseType::Countdown || Phase == PhaseType::Finished);
    if (!Mage()->HasAuthority())
        return;
    if (BoundSystem.Get() != ASC())
    {
        BoundSystem = ASC();
        ASC()->SetNumericAttributeBase(UMageCombatAttributes::GetMaxHealthAttribute(), Rules.Vitality);
        ASC()->SetNumericAttributeBase(UMageCombatAttributes::GetHealthAttribute(), Rules.Vitality);
        ASC()
            ->GetGameplayAttributeValueChangeDelegate(UMageCombatAttributes::GetHealthAttribute())
            .AddUObject(this, &UArcaneWeaving::HealthChanged);
        if (!ASC()->FindAbilitySpecFromClass(UWeaveRelease::StaticClass()))
            ASC()->GiveAbility(FGameplayAbilitySpec(UWeaveRelease::StaticClass()));
    }
    if (!Other() && Now() >= NextRivalScan)
    {
        NextRivalScan = Now() + .5f;
        for (TActorIterator<AMageCharacter> It(GetWorld()); It; ++It)
            if (*It != Mage() && It->GetAbilitySystemComponent())
            {
                Rival = *It;
                Other()->Rival = Mage();
                ResetRound(true);
                Other()->ResetRound(true);
                break;
            }
        if (!IsValid(Rival))
            for (TActorIterator<AMagePracticeTarget> It(GetWorld()); It; ++It)
            {
                Rival = *It;
                break;
            }
    }
    UpdateRound();
    if (Phase == PhaseType::Finished || Phase == PhaseType::Countdown || Health() <= 0)
        return;
    if (HiddenBySteam())
        Locked = false;
    if (Bot && Now() >= NextThink)
    {
        NextThink = Now() + FMath::Max(.2f, Rules.BotThink);
        Think();
    }
    if (Phase == PhaseType::Drawing && Now() >= Until)
        Enter(PhaseType::Recovery, Rules.CancelRecovery);
    if (Bot && Phase == PhaseType::Drawing)
    {
        auto P = Inscription::Example(Active().Schools, 0, Active().Finish);
        float Fraction = (Now() - Started) / FMath::Max(.22f, Active().Construction);
        if (Fraction >= 1)
            FinishInk(Ink.Serial, P);
        else
        {
            P.SetNum(FMath::Clamp(FMath::FloorToInt(Fraction * P.Num()), 1, P.Num()));
            PreviewInk(Ink.Serial, P);
        }
    }
    if (Bot && Phase == PhaseType::Ready)
        Startup();
    if (Phase != PhaseType::Neutral && Phase != PhaseType::Drawing && Now() >= Until)
    {
        switch (Phase)
        {
        case PhaseType::Dodging:
            if (HeldUntil > Now())
            {
                const float Deadline = HeldUntil;
                Enter(HeldPhase);
                Started = HeldStart;
                Until = Deadline;
            }
            else if (HeldUntil > 0 && HeldPhase == PhaseType::Constructing &&
                     HeldUntil + Rules.HoldSeconds > Now() && Mana() >= Active().Cost)
                Enter(PhaseType::Ready, HeldUntil + Rules.HoldSeconds - Now());
            else
                Enter(PhaseType::Neutral);
            break;
        case PhaseType::Constructing:
            if (Mana() >= Active().Cost)
                Enter(PhaseType::Ready, Rules.HoldSeconds);
            else
                Enter(PhaseType::Neutral);
            break;
        case PhaseType::Casting:
            if (!ASC()->TryActivateAbilityByClass(UWeaveRelease::StaticClass()))
                Enter(PhaseType::Neutral);
            break;
        default:
            Enter(PhaseType::Neutral);
            break;
        }
    }
    Simulate(Dt);
    if (Now() >= OrbitEnd)
        Shards = 0;
    if (Flight > Now())
    {
        ChangeMana(-Rules.FlightDrain * Dt);
        if (Mana() <= 0)
            Flight = 0;
    }
    else if (Phase != PhaseType::Casting && Phase != PhaseType::Constructing && Phase != PhaseType::Ready &&
             Mana() < ASC()->GetNumericAttribute(UMageCombatAttributes::GetMaxManaAttribute()))
        ChangeMana(Dt * (Now() - LastSpend > 3 ? Rules.RestRegen : Rules.Regen));
}
