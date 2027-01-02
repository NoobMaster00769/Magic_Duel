#pragma once
#include "Abilities/GameplayAbility.h"
#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ArcaneWeaving.generated.h"

struct FOnAttributeChangeData;
class AMageCharacter;
class AWeaveForm;
class UMageSpellVfx;
class UNiagaraSystem;
class USoundBase;

UENUM(BlueprintType)
enum class ETechnique : uint8
{
    ArcBolt,
    ChainDischarge,
    Overcharge,
    FlashPropulsion,
    Repulse,
    Grasp,
    Ascension,
    ImpactDrive,
    Fireball,
    Eruption,
    FlameSurge,
    InfernoField,
    IceLance,
    FrostNova,
    Encroach,
    Shatter,
    Stormflight,
    ThunderDive,
    PlasmaLance,
    Supernova,
    CryoDischarge,
    FrozenCircuit,
    MeteorForge,
    CometRush,
    OrbitArsenal,
    GlacialPrison,
    ThermalShock,
    SteamVeil,
    Count UMETA(Hidden)
};
USTRUCT(BlueprintType)
struct FSpellResponse
{
    GENERATED_BODY()
    // Horizontal velocity in cm/s. Added to the technique's Force before scaling.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0", ClampMax="1500")) float Push = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0", ClampMax="2")) float ForceScale = 1;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0", ClampMax=".45")) float PushSeconds = .12f;
    // Vertical takeoff speed in cm/s. Only a grounded opponent can be launched.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0", ClampMax="700")) float Lift = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0", ClampMax="32")) float BendDegrees = 12;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin=".1", ClampMax=".8")) float RecoverySeconds = .3f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0", ClampMax="15")) float CastRecoilDegrees = 3;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0", ClampMax="1")) float RepeatScale = .4f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0", ClampMax="2")) float RepeatWindow = .45f;
};

UCLASS(BlueprintType)
class USpellImpactLibrary : public UDataAsset
{
    GENERATED_BODY()
  public:
    USpellImpactLibrary();
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TMap<ETechnique, FSpellResponse> Responses;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1", ClampMax="1.6")) float ChillBreakScale = 1.24f;
};

UENUM(BlueprintType)
enum class EWeavePhase : uint8
{
    Neutral,
    Drawing,
    Constructing,
    Ready,
    Casting,
    Recovery,
    Dodging,
    Stagger,
    Countdown,
    Finished
};
UENUM(BlueprintType)
enum class EWeaveForm : uint8
{
    Shot,
    Ray,
    Self,
    Wave,
    Dash,
    Ground
};
UENUM()
enum class EWeaveCommand : uint8
{
    Cancel,
    Confirm,
    Dodge,
    Lock,
    Manual,
    Jump,
    Shard,
    Bot,
    Rematch
};

UENUM(BlueprintType)
enum class EFinish : uint8
{
    Up,
    Right,
    Down,
    Left,
    None
};
UENUM(BlueprintType)
enum class ESpellAim : uint8
{
    Assisted,
    Direction,
    Ground,
    Self,
    Movement
};
USTRUCT(BlueprintType)
struct FInscriptionStyle
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere) FLinearColor Ink = FLinearColor::White;
    UPROPERTY(EditAnywhere) TSoftObjectPtr<UNiagaraSystem> Aura;
    UPROPERTY(EditAnywhere) TSoftObjectPtr<class UMaterialInterface> SealMaterial;
    UPROPERTY(EditAnywhere) TSoftObjectPtr<UNiagaraSystem> SealSystem;
    UPROPERTY(EditAnywhere, meta=(ClampMin="0.05")) float SealScale = 1.f;
    UPROPERTY(EditAnywhere, meta = (ClampMin = ".05")) float MergeSeconds = .53f;
    UPROPERTY(EditAnywhere) float EntryDegrees = 32;
    UPROPERTY(EditAnywhere) float BloomKick = .12f;
    UPROPERTY(EditAnywhere) float Scale = .29f;
};
USTRUCT()
struct FInscriptionTrace
{
    GENERATED_BODY()
    UPROPERTY() TArray<FIntPoint> Points;
    UPROPERTY() FRotator Facing = FRotator::ZeroRotator;
    UPROPERTY() bool Sustained = false;
    UPROPERTY() int32 Serial = 0;
    UPROPERTY() int32 Schools = 0;
    UPROPERTY() int32 Split = 0;
    UPROPERTY() int32 Tail = 0;
    UPROPERTY() int32 First = 0;
    UPROPERTY() EFinish Finish = EFinish::None;
};
USTRUCT(BlueprintType)
struct FTechnique
{
    GENERATED_BODY()
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) ETechnique Id = ETechnique::ArcBolt;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FString Label;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 Schools = 1;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) EWeaveForm Form = EWeaveForm::Shot;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0")) float Cost = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0")) float Cooldown = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0")) float Construction = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0")) float Startup = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0")) float Recovery = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0")) float Damage = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0")) float Radius = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0")) float SpeedOrRange = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0")) float Duration = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0")) float Force = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0")) float HitRadius = 25;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) EFinish Finish = EFinish::Up;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) ESpellAim Targeting = ESpellAim::Assisted;
    UPROPERTY(EditAnywhere) float MaxRange = 5500;
    UPROPERTY(EditAnywhere) float BonusDamage = 0;
    UPROPERTY(EditAnywhere) float DamageLimit = 0;
    UPROPERTY(EditAnywhere) float InitialDamage = 0;
    UPROPERTY(EditAnywhere) float PulsePeriod = 1;
    UPROPERTY(EditAnywhere) float ChillSeconds = 0;
    UPROPERTY(EditAnywhere) bool Amplifiable = false;
    UPROPERTY(EditAnywhere) bool Deflectable = false;
    UPROPERTY(EditAnywhere) bool ConvertsChill = false;
    UPROPERTY(EditAnywhere) TObjectPtr<class UAnimSequenceBase> CastAnimation;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FName AnimationTag;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UMageSpellVfx> Look;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UNiagaraSystem> Travel;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UNiagaraSystem> Burst;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<USoundBase> Sound;
};

UENUM(BlueprintType)
enum class EInkMoment : uint8
{
    Body,
    Burst,
    Motion,
    Beam,
    Orbit,
    Trail
};

USTRUCT(BlueprintType)
struct FSpellStroke
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere) FString Label;
    UPROPERTY(EditAnywhere) EInkMoment Moment = EInkMoment::Body;
    UPROPERTY(EditAnywhere) TObjectPtr<class UStaticMesh> Mesh;
    UPROPERTY(EditAnywhere) TObjectPtr<class UMaterialInterface> Surface;
    // Local centre, full extents in cm, and local Euler angles. +X faces down range.
    UPROPERTY(EditAnywhere) FVector From = FVector::ZeroVector;
    UPROPERTY(EditAnywhere) FVector To = FVector::ZeroVector;
    UPROPERTY(EditAnywhere) FVector Size = FVector(100);
    UPROPERTY(EditAnywhere) FVector EndScale = FVector::OneVector;
    UPROPERTY(EditAnywhere) FRotator Tilt = FRotator::ZeroRotator;
    UPROPERTY(EditAnywhere) FRotator Spin = FRotator::ZeroRotator;
    UPROPERTY(EditAnywhere, meta = (ClampMin = "1", ClampMax = "16")) int32 Copies = 1;
    UPROPERTY(EditAnywhere) float Sweep = 360;
    UPROPERTY(EditAnywhere) float Bearing = 0;
    UPROPERTY(EditAnywhere) float Revolution = 0;
    UPROPERTY(EditAnywhere) float Delay = 0;
    UPROPERTY(EditAnywhere) float Stagger = 0;
    UPROPERTY(EditAnywhere) float Seconds = .35f;
    UPROPERTY(EditAnywhere) float Rise = .04f;
    UPROPERTY(EditAnywhere) float Fall = .12f;
    // Stable per-copy variation, lateral flutter in cm, and timing bias (positive eases out).
    UPROPERTY(EditAnywhere, meta=(ClampMin="0",ClampMax=".65")) float Scatter = 0;
    UPROPERTY(EditAnywhere) float Flutter = 0;
    UPROPERTY(EditAnywhere, meta=(ClampMin="0",ClampMax="1")) float Snap = 0;
    UPROPERTY(EditAnywhere, meta=(ClampMin="0",ClampMax=".2")) float VelocityLag = 0;
    UPROPERTY(EditAnywhere) float Pulse = 0;
    UPROPERTY(EditAnywhere) bool MatchRadius = false;
};
struct FPlayingStroke
{
    TWeakObjectPtr<class UStaticMeshComponent> Part;
    FSpellStroke Style;
    FVector Origin;
    FQuat Frame;
    FVector Fit;
    float Birth;
    ETechnique Spell;
};
USTRUCT(BlueprintType)
struct FInkCue
{
    GENERATED_BODY()
    UPROPERTY(VisibleAnywhere) ETechnique Spell = ETechnique::ArcBolt;
    UPROPERTY(EditAnywhere) bool UseStrokes = true;
    UPROPERTY(EditAnywhere) bool ShowTravel = true;
    UPROPERTY(EditAnywhere) bool ShowBurst = true;
    UPROPERTY(EditAnywhere, meta = (ClampMin = ".08", ClampMax = "3")) float BurstWindow = 1.2f;
    UPROPERTY(EditAnywhere, meta = (TitleProperty = "Label")) TArray<FSpellStroke> Strokes;
    UPROPERTY(EditAnywhere) TObjectPtr<UMageSpellVfx> Look;
    UPROPERTY(EditAnywhere) TObjectPtr<UNiagaraSystem> Charge;
    UPROPERTY(EditAnywhere) TObjectPtr<UNiagaraSystem> Travel;
    UPROPERTY(EditAnywhere) TObjectPtr<UNiagaraSystem> Burst;
    UPROPERTY(EditAnywhere, meta = (ClampMin = ".01")) float TravelScale = 1;
    UPROPERTY(EditAnywhere, meta = (ClampMin = ".01")) float BurstScale = 1;
    UPROPERTY(EditAnywhere) FVector BurstOffset = FVector::ZeroVector;
};
USTRUCT(BlueprintType)
struct FInkAura
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere) TObjectPtr<UNiagaraSystem> First;
    UPROPERTY(EditAnywhere) TObjectPtr<UNiagaraSystem> Second;
    UPROPERTY(EditAnywhere, meta = (ClampMin = ".01")) float Scale = .29f;
};
UCLASS(BlueprintType)
class UInkCollection : public UDataAsset
{
    GENERATED_BODY()
  public:
    UInkCollection();
    UPROPERTY(EditAnywhere, Category = "Readability", meta = (ClampMin = "-1", ClampMax = "1"))
    float CombatBlur = .025f;
    UPROPERTY(EditAnywhere, Category = "Readability") float PenFlare = 1.f;
    UPROPERTY(EditAnywhere, Category = "Movement") TObjectPtr<UNiagaraSystem> FootDust;
    UPROPERTY(EditAnywhere, Category = "Movement") TObjectPtr<UNiagaraSystem> Evasion;
    UPROPERTY(EditAnywhere, Category = "Movement") TObjectPtr<UNiagaraSystem> DodgeGlint;
    UPROPERTY(EditAnywhere, Category = "Movement", meta = (ClampMin = "0")) float MovementScale = 1.f;
    UPROPERTY(EditAnywhere, Category = "Movement", meta = (ClampMin = "0")) float StepSpacing = 185.f;
    UPROPERTY(EditAnywhere, meta = (TitleProperty = "Spell")) TArray<FInkCue> Spells;
    UPROPERTY(EditAnywhere) TMap<int32, FInkAura> Auras;
};
USTRUCT(BlueprintType)
struct FWeaveRules
{
    GENERATED_BODY()
    FWeaveRules();
    UPROPERTY(EditAnywhere, Category="Interactions") bool QuenchInferno = true;
    UPROPERTY(EditAnywhere, Category="Interactions") bool DisperseVeil = true;
    UPROPERTY(EditAnywhere, Category="Interactions") bool OpposedShotsCancel = true;
    UPROPERTY(EditAnywhere, Category="Interactions") bool ConductCircuit = true;
    UPROPERTY(EditAnywhere, Category="Interactions", meta=(ClampMin="1", ClampMax="2"))
    float VortexFieldPull = 1.35f;
    UPROPERTY(EditAnywhere, Category = "Movement", meta = (ClampMin = "0")) float StormLiftHeight = 360;
    UPROPERTY(EditAnywhere, Category = "Movement", meta = (ClampMin = ".05")) float StormLiftSeconds = .29f;
    UPROPERTY(EditAnywhere, Category = "Meteor", meta = (ClampMin = "100")) float DropHeight = 1100;
    UPROPERTY(EditAnywhere, Category = "Meteor", meta = (ClampMin = "10")) float RockRadius = 96;
    UPROPERTY(EditAnywhere, Category = "Meteor") bool UseParticleTrail = false;
    UPROPERTY(EditAnywhere, Category = "Meteor") TObjectPtr<class UMaterialInterface> MeteorTail;
    UPROPERTY(EditAnywhere, Category = "Meteor", meta = (ClampMin = "0")) float TailLength = 3.7f;
    UPROPERTY(EditAnywhere, Category = "Presentation") FLinearColor FriendlyMark = FLinearColor(.13f, .76f, 1);
    UPROPERTY(EditAnywhere, Category = "Presentation") FLinearColor EnemyMark = FLinearColor(1, .045f, .016f);
    UPROPERTY(EditAnywhere, Category = "Meteor") float MeteorSpin = 225;
    UPROPERTY(EditAnywhere, Category = "Meteor") TObjectPtr<class UStaticMesh> MeteorMesh;
    UPROPERTY(EditAnywhere, Category = "Meteor") TObjectPtr<class UMaterialInterface> MeteorSurface;
    UPROPERTY(EditAnywhere, Category = "Meteor") TObjectPtr<class UMaterialInterface> WarningMaterial;
    UPROPERTY(EditAnywhere, Category = "Inscription") float DrawTimeout = 6;
    UPROPERTY(EditAnywhere, Category = "Inscription") float Closure = .32f;
    UPROPERTY(EditAnywhere, Category = "Inscription") float MinExtent = 18;
    UPROPERTY(EditAnywhere, Category = "Inscription") float FinishFraction = .18f;
    UPROPERTY(EditAnywhere, Category = "Inscription") float FitTolerance = .105f;
    UPROPERTY(EditAnywhere, Category = "Inscription") float MinStraightness = .68f;
    UPROPERTY(EditAnywhere, Category = "Inscription") bool InvertY = false;
    UPROPERTY(EditAnywhere, Category = "Inscription") float CancelRecovery = .14f;
    UPROPERTY(EditAnywhere, Category = "Inscription") float PlaneDistance = 112;
    UPROPERTY(EditAnywhere, Category = "Inscription") float PlaneSide = 112;
    UPROPERTY(EditAnywhere, Category = "Inscription") float PlaneHeight = 48;
    UPROPERTY(EditAnywhere, Category = "Inscription") float PlaneSize = 126;
    UPROPERTY(EditAnywhere, Category = "Inscription") float Thickness = 2.4f;
    UPROPERTY(EditAnywhere, Category = "Inscription", meta = (ClampMin = ".5", ClampMax = "15"))
    float SustainSeconds = 5;
    UPROPERTY(EditAnywhere, Category = "Inscription", meta = (ClampMin = "0.65", ClampMax = ".9"))
    float TriangleFit = .716f;
    UPROPERTY(EditAnywhere, Category = "Inscription", meta = (ClampMin = "0", ClampMax = ".08"))
    float DiamondBias = .022f;
    UPROPERTY(EditAnywhere, Category = "Inscription", meta = (ClampMin = "0", ClampMax = "96")) int32 RuneCount = 36;
    UPROPERTY(EditAnywhere, Category = "Inscription") float RingSpeed = .32f;
    UPROPERTY(EditAnywhere, Category = "Inscription") float EtchWeight = 1.f;
    UPROPERTY(EditAnywhere, Category = "Inscription") float SealBloomSeconds = .28f;
    UPROPERTY(EditAnywhere, Category = "Inscription") FLinearColor UnboundInk = FLinearColor(1, .48f, .105f);
    UPROPERTY(EditAnywhere, Category = "Inscription") TSoftObjectPtr<class UMaterialInterface> QuillMaterial;
    UPROPERTY(EditAnywhere, Category = "Inscription", meta = (ClampMin = ".3", ClampMax = "2")) float SealSize = 1.24f;
    UPROPERTY(EditAnywhere, Category = "Inscription", meta = (ClampMin = "20")) float DrawSpan = 148;
    UPROPERTY(EditAnywhere, Category = "Inscription") float SwishBend = .13f;
    UPROPERTY(EditAnywhere, Category = "Inscription", meta = (ClampMin = ".12", ClampMax = "2"))
    float SwishLifetime = .62f;
    UPROPERTY(EditAnywhere, Category = "Inscription", meta = (ClampMin = ".1", ClampMax = "3"))
    float LinkStrength = 1.f;
    UPROPERTY(EditAnywhere, Category = "Inscription") bool ShowReady = true;
    UPROPERTY(EditAnywhere, Category = "Inscription") FLinearColor ReadyColor = FLinearColor(.36f, 1, .76f);
    UPROPERTY(EditAnywhere, Category = "Inscription", meta = (ClampMin = "0", ClampMax = ".4"))
    float InputBuffer = .18f;
    UPROPERTY(EditAnywhere, Category = "Inscription") bool SteadyBetweenStrokes = true;
    UPROPERTY(EditAnywhere, Category = "Inscription", meta = (ClampMin = "4", ClampMax = "100"))
    float FlickDistance = 12.f;
    UPROPERTY(EditAnywhere, Category = "Inscription") bool Engrave = true;
    UPROPERTY(EditAnywhere, Category = "Inscription") float FadeSeconds = .24f;
    UPROPERTY(EditAnywhere, Category = "Inscription") float Glow = 4;
    UPROPERTY(EditAnywhere, Category = "Inscription") TMap<int32, FInscriptionStyle> Styles;
    UPROPERTY(EditAnywhere, Category = "Balance") float Vitality = 1000;
    UPROPERTY(EditAnywhere, Category = "Balance") float OverchargeMultiplier = 1.5f;
    UPROPERTY(EditAnywhere, Category = "Balance") float FreezeTime = .36f;
    UPROPERTY(EditAnywhere, Category = "Balance") float StaggerTime = .34f;
    UPROPERTY(EditAnywhere, Category = "Balance") float ChainScale = .65f;
    UPROPERTY(EditAnywhere, EditFixedSize, BlueprintReadOnly, Category = "Weaving",
              meta = (EditFixedOrder, TitleProperty = "Label"))
    TArray<FTechnique> Techniques;

    UPROPERTY(EditAnywhere, Category = "Balance", meta = (ClampMin = "0")) float WeaveMove = 0.45f;
    UPROPERTY(EditAnywhere, Category = "Balance", meta = (ClampMin = "0")) float Evade = 0.21f;
    UPROPERTY(EditAnywhere, Category = "Balance", meta = (ClampMin = "0")) float DodgeCooldown = 1.1f;
    UPROPERTY(EditAnywhere, Category = "Balance", meta = (ClampMin = "0")) float Regen = 6;
    UPROPERTY(EditAnywhere, Category = "Balance", meta = (ClampMin = "0")) float RestRegen = 10;
    UPROPERTY(EditAnywhere, Category = "Balance", meta = (ClampMin = "0")) float FlightDrain = 5;
    UPROPERTY(EditAnywhere, Category = "Balance", meta = (ClampMin = "0")) float ChillScale = 0.53f;
    UPROPERTY(EditAnywhere, Category = "Balance", meta = (ClampMin = "0")) float Countdown = 3;
    UPROPERTY(EditAnywhere, Category = "Balance", meta = (ClampMin = "0")) float PrisonHP = 150;
    UPROPERTY(EditAnywhere, Category = "Balance", meta = (ClampMin = "0")) float Flinch = 0.16f;
    UPROPERTY(EditAnywhere, Category = "Balance", meta = (ClampMin = "0")) float FieldInterval = 0.55f;
    UPROPERTY(EditAnywhere, Category = "Balance", meta = (ClampMin = "0")) int32 OrbitCount = 3;
    UPROPERTY(EditAnywhere, Category = "Balance", meta = (ClampMin = "0")) int32 AirShots = 3;

    UPROPERTY(EditAnywhere, Category = "Balance", meta = (ClampMin = "0")) float LandingRecovery = 0.32f;
    UPROPERTY(EditAnywhere, Category = "Balance", meta = (ClampMin = "0")) float BotThink = 0.68f;

    UPROPERTY(EditAnywhere, Category = "Keyboard") FKey CancelKey = EKeys::Q;
    UPROPERTY(EditAnywhere, Category = "Keyboard") FKey ConfirmKey = EKeys::LeftMouseButton;
    UPROPERTY(EditAnywhere, Category = "Keyboard") FKey DrawKey = EKeys::RightMouseButton;
    UPROPERTY(EditAnywhere, Category = "Keyboard") FKey LockKey = EKeys::MiddleMouseButton;
    UPROPERTY(EditAnywhere, Category = "Keyboard") FKey DodgeKey = EKeys::LeftShift;
    UPROPERTY(EditAnywhere, Category = "Keyboard") FKey JumpKey = EKeys::SpaceBar;
    UPROPERTY(EditAnywhere, Category = "Keyboard") FKey DescendKey = EKeys::C;
    UPROPERTY(EditAnywhere, Category = "Movement", meta = (ClampMin = "1")) float AirBraking = 1800;
    UPROPERTY(EditAnywhere, Category = "Movement", meta = (ClampMin = "1")) float AirAcceleration = 3600;
    UPROPERTY(EditAnywhere, Category = "Keyboard") FKey PracticeBotKey = EKeys::B;
    UPROPERTY(EditAnywhere, Category = "Keyboard") FKey ResetKey = EKeys::R;

    UPROPERTY(EditAnywhere, Category = "Balance", meta = (ClampMin = ".1")) float HoldSeconds = 5;
    UPROPERTY(EditAnywhere, Category = "Balance") float MomentumThreshold = 350;
    UPROPERTY(EditAnywhere, Category = "Balance") float RushMultiplier = 1.22f;
    UPROPERTY(EditAnywhere, Category = "Balance") float DiveHeight = 400;
    UPROPERTY(EditAnywhere, Category = "Balance") float SteamOpacity = .22f;
    UPROPERTY(EditAnywhere, Category = "Balance", meta=(ClampMin="0",ClampMax="900")) float CircuitWallHeight = 420;
    UPROPERTY(EditAnywhere, Category = "Balance", meta=(ClampMin=".6",ClampMax="1")) float CircuitWallReach = .8f;
    UPROPERTY(EditAnywhere, Category = "Balance") float CircuitWidth = 95;
    UPROPERTY(EditAnywhere, Category = "Balance") float OrbitRadius = 118;
    UPROPERTY(EditAnywhere, Category = "Balance") float OrbitDegreesPerSecond = 170;
    UPROPERTY(EditAnywhere, Category = "Balance") float ShotLifetime = 3;
    UPROPERTY(EditAnywhere, Category = "Presentation") bool DebugShapes = false;
    UPROPERTY(EditAnywhere, Category = "Presentation") bool RawHUD = true;
};

UCLASS(BlueprintType)
class UInscriptionPreset : public UDataAsset
{
    GENERATED_BODY()
  public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FWeaveRules Rules;
};
namespace Inscription
{
void Parse(FInscriptionTrace &Ink, const FWeaveRules &Rules);
ETechnique Resolve(const FInscriptionTrace &Ink, const FWeaveRules &Rules);
TArray<FIntPoint> Example(int32 First, int32 Second, EFinish Finish);
} // namespace Inscription
UCLASS()
class UWeaveRelease : public UGameplayAbility
{
    GENERATED_BODY()
  public:
    UWeaveRelease();
    virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo *Info,
                                 const FGameplayAbilityActivationInfo Activation,
                                 const FGameplayEventData *Event) override;
};

USTRUCT()
struct FFusionLayer
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere) TSoftObjectPtr<UNiagaraSystem> System;
    UPROPERTY(EditAnywhere) TSoftObjectPtr<UMaterialInterface> Material;
};

USTRUCT()
struct FFusionLook
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere) TSoftObjectPtr<UMaterialInterface> Skin;
    UPROPERTY(EditAnywhere) TSoftObjectPtr<UMaterialInterface> WindSheets;
    UPROPERTY(EditAnywhere) FFusionLayer First;
    UPROPERTY(EditAnywhere) FFusionLayer Second;
    UPROPERTY(EditAnywhere) FFusionLayer Contact;
    UPROPERTY(EditAnywhere, meta=(ClampMin="0")) float ElementAIntensity = 1.f;
    UPROPERTY(EditAnywhere, meta=(ClampMin="0")) float ElementBIntensity = 1.f;
    UPROPERTY(EditAnywhere, meta=(ClampMin="0",ClampMax="1")) float FusionBlend = .5f;
    UPROPERTY(EditAnywhere, meta=(ClampMin=".1",Units="cm")) float BoundaryWidth = 5.f;
    UPROPERTY(EditAnywhere, meta=(ClampMin="0",Units="cm")) float BoundaryNoise = 8.f;
    UPROPERTY(EditAnywhere, meta=(ClampMin="0")) float TransitionIntensity = 1.f;
    UPROPERTY(EditAnywhere, meta=(ClampMin=".01",Units="s")) float RiseSeconds = .38f;
};

UCLASS(ClassGroup = Combat, meta = (BlueprintSpawnableComponent))
class UArcaneWeaving : public UActorComponent
{
    GENERATED_BODY()
  public:
    UArcaneWeaving();
    UPROPERTY(EditAnywhere, Category="Fusion|Charge") TMap<int32, FFusionLook> FusionLooks;
    UPROPERTY(EditAnywhere, Category="Tempest|Charge") TObjectPtr<UNiagaraSystem> BodyLightning;
    UPROPERTY(EditAnywhere, Category="Pyre|Charge") TObjectPtr<UNiagaraSystem> FlameBody;
    UPROPERTY(EditAnywhere, Category="Air|Charge") TObjectPtr<UStaticMesh> FunnelMesh;
    UPROPERTY(EditAnywhere, Category="Air|Charge", meta=(ClampMin="0")) float AirIgnition = .24f;
    UPROPERTY(EditAnywhere, Category="Air|Charge") TSoftObjectPtr<UNiagaraSystem> WindScatter =
        TSoftObjectPtr<UNiagaraSystem>(FSoftObjectPath(TEXT("/Game/MyVFX/Air/NS_WindScatter.NS_WindScatter")));
    UPROPERTY(EditAnywhere, Category="Air|Charge") TObjectPtr<UNiagaraSystem> AirBody;
    UPROPERTY(EditAnywhere, Category="Air|Charge") TObjectPtr<UMaterialInterface> AirOverlay;
    UPROPERTY(EditAnywhere, Category="Air|Charge") TSoftObjectPtr<UMaterialInterface> FunnelMaterial =
        TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/MyVFX/Air/MI_Cyclone.MI_Cyclone")));
    UPROPERTY(EditAnywhere, Category="Air|Charge", meta=(ClampMin="1",Units="cm")) float FunnelRadius = 112.f;
    UPROPERTY(EditAnywhere, Category="Air|Charge", meta=(ClampMin="1",Units="cm")) float FunnelHeight = 264.f;
    UPROPERTY(EditAnywhere, Category="Pyre|Charge") TSoftObjectPtr<UNiagaraSystem> PyreOverflow =
        TSoftObjectPtr<UNiagaraSystem>(FSoftObjectPath(TEXT("/Game/MyVFX/Flame/NS_PyreOverflow.NS_PyreOverflow")));
    UPROPERTY(Transient) TObjectPtr<UNiagaraSystem> WarmOverflow;
    UPROPERTY(EditAnywhere, Category="Tempest|Charge", meta=(ClampMin="0")) float FlashGain = .78f;
    UPROPERTY(EditAnywhere, Category="Pyre|Charge", meta=(ClampMin="0")) float FlameFlicker = .19f;
    UPROPERTY(EditAnywhere, Category="Air|Charge") TSoftObjectPtr<UNiagaraSystem> AirRibbons =
        TSoftObjectPtr<UNiagaraSystem>(FSoftObjectPath(TEXT("/Game/MyVFX/Air/NS_WindRibbons.NS_WindRibbons")));
    UPROPERTY(EditAnywhere, Category="Tempest|Charge") TObjectPtr<UMaterialInterface> LightningOverlay;
    UPROPERTY(EditAnywhere, Category="Air|Charge") FLinearColor AirInk = FLinearColor(.02f,.95f,.48f);
    UPROPERTY(EditAnywhere, Category="Pyre|Charge") TObjectPtr<UMaterialInterface> FlameOverlay;
    UPROPERTY(EditAnywhere, Category="Frost|Charge") TObjectPtr<UNiagaraSystem> FrostBody;
    UPROPERTY(EditAnywhere, Category="Frost|Charge") TObjectPtr<UMaterialInterface> FrostOverlay;
    UPROPERTY(EditAnywhere, Category="Frost|Charge") TSoftObjectPtr<UNiagaraSystem> FrostRibbons =
        TSoftObjectPtr<UNiagaraSystem>(FSoftObjectPath(TEXT("/Game/MyVFX/Frost/NS_FrostRibbons.NS_FrostRibbons")));
    UPROPERTY(EditAnywhere, Category="Tempest|Charge") TObjectPtr<UNiagaraSystem> GroundLightning;
    UPROPERTY(EditAnywhere, Category="Tempest|Inscription", meta=(ClampMin="0")) float TempestQuillFlow = 1.f;
    UPROPERTY(EditAnywhere, Category="Tempest|Charge", meta=(ClampMin="0.01")) float BoltScale = 1.f;
    UPROPERTY(EditAnywhere, Category="Tempest|Charge", meta=(Units="cm")) FVector2D BoltRadius = FVector2D(155, 355);
    UPROPERTY(EditAnywhere, Category="Tempest|Charge", meta=(Units="s")) FVector2D BoltInterval = FVector2D(.68, 1.02);
    UPROPERTY(EditAnywhere, Category="Tempest|Charge", meta=(ClampMin=".1",Units="s")) float ReturnStrikeDelay = .19f;
    UPROPERTY(EditAnywhere, Category="Tempest|Charge") bool bShowDarkImpact = false;
    UPROPERTY(EditAnywhere, Category="Charge|Impact", meta=(ClampMin="0",ClampMax="12")) int32 ChargeWarmupFrames = 7;
    UPROPERTY(EditAnywhere, Category="Charge|Impact", meta=(ClampMin="0",ClampMax=".3")) float SealRebound = .14f;
    UPROPERTY(EditAnywhere, Category="Charge|Impact", meta=(ClampMin="0",ClampMax="3")) float SurgeStrength = 1.f;
    UPROPERTY(EditAnywhere, Category="Charge|Impact", meta=(ClampMin=".05",ClampMax=".36",Units="s")) float AuraReleaseSeconds = .24f;
    UPROPERTY(EditAnywhere, Category="Charge|Impact", meta=(ClampMin="0",ClampMax="3")) float CrestIntensity = 1.f;
    UPROPERTY(EditAnywhere, Category="Charge|Impact", meta=(ClampMin=".1",Units="s")) float SurgeSeconds = .48f;
    UPROPERTY(EditAnywhere, Category="Tempest|Charge", meta=(ClampMin="0.05", ClampMax="2", Units="s")) float BoltLifetime = 1.4f;
    virtual void BeginPlay() override;
    virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction *Fn) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &Props) const override;

    UPROPERTY(BlueprintReadOnly, Category = "Weaving") FWeaveRules Rules;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Weaving") EWeavePhase Phase = EWeavePhase::Neutral;
    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Weaving") ETechnique Current = ETechnique::ArcBolt;
    UPROPERTY(Replicated) TArray<float> Ends;
    UPROPERTY(Replicated) TObjectPtr<APawn> Rival;
    UPROPERTY(Replicated) FVector Point;
    UPROPERTY(Replicated) bool Locked = false;
    UPROPERTY(Replicated) bool Manual = false;
    UPROPERTY(Replicated) bool Bot = false;
    UPROPERTY(Replicated) int32 Wins = 0;
    UPROPERTY(Replicated) int32 Shards = 0;
    UPROPERTY(Replicated) float Until = 0;
    UPROPERTY(Replicated) float Started = 0;
    UPROPERTY(Replicated) float DodgeEnd = 0;
    UPROPERTY(Replicated) float Chill = 0;
    UPROPERTY(Replicated) float Frozen = 0;
    UPROPERTY(Replicated) float Blind = 0;
    UPROPERTY(Replicated) float Flight = 0;
    UPROPERTY(Replicated) float Charge = 0;
    UPROPERTY(Replicated) float FloatEnd = 0;

    UPROPERTY(Replicated) FInscriptionTrace Ink;
    UPROPERTY(Replicated) FString Feedback;
    UFUNCTION(Server, Reliable) void BeginInk(int32 Serial);
    UFUNCTION(Server, Unreliable) void PreviewInk(int32 Serial, const TArray<FIntPoint> &Points);
    UFUNCTION(Server, Reliable) void FinishInk(int32 Serial, const TArray<FIntPoint> &Points);
    bool IsDrawing() const
    {
        return Capturing || (Phase == EWeavePhase::Drawing && (Rules.SteadyBetweenStrokes || !Ink.Sustained));
    }
    UPROPERTY(Transient) TObjectPtr<UInkCollection> Artwork;
    const FInkCue *Art(ETechnique Spell) const;
    bool Floating() const
    {
        return Flight > Now() || FloatEnd > Now();
    }
    void PaintInk();
    void InitInk();
    bool CanFire() const;
    float Now() const;
    float Mana() const;
    float Health() const;
    AMageCharacter *Mage() const;
    UAbilitySystemComponent *ASC() const;
    UArcaneWeaving *Other() const;
    const FTechnique &Def(ETechnique Id) const
    {
        return Rules.Techniques[(int32)Id];
    }
    const FTechnique &Active() const
    {
        return Def(Current);
    }
    bool Choosing() const;

    UFUNCTION(BlueprintPure, Category = "Weaving") FString Status() const;
    FVector Aim() const;
    FVector TargetPoint(const FTechnique &T) const;
    UFUNCTION(Server, Reliable) void Command(EWeaveCommand Op, int32 Value = 0);
    void Release();
    void Enter(EWeavePhase NewPhase, float Seconds = 0);
    void ResetRound(bool NewMatch);
    void Strike(const FTechnique &T, FVector Center, float Scale = 1, bool Direct = false);
    void Impact(ETechnique Id, FVector Center);
    UFUNCTION(NetMulticast, Unreliable) void Cue(ETechnique Id, FVector Where);
    void Shoot(ETechnique Id, FVector Start, FVector Direction, float Scale = 1);
    bool HiddenBySteam() const;

  private:
    friend class FWeaveTest;
    friend struct FSpellWorld;
    UPROPERTY(EditDefaultsOnly, Category="Combat") TObjectPtr<class USpellWorldRules> WorldRules;
    UFUNCTION(NetMulticast, Unreliable) void Conduct(FVector_NetQuantize From, FVector_NetQuantize To);
    UFUNCTION(NetMulticast, Unreliable) void Vaporize(FVector_NetQuantize At, FVector_NetQuantizeNormal ClashAxis);
    UFUNCTION(NetMulticast, Unreliable) void ArcClash(FVector_NetQuantize At, FVector_NetQuantizeNormal Axis, ETechnique OtherSpell);
    float ReturnUntil = 0;
    float NextForceWake = 0, NextBurn = 0, NextSpark = 0;
    bool bSliding = false;
    float DryFriction = 0, DryBrake = 0;
    UPROPERTY(Replicated) float SlipUntil = 0;
    float WallCheckUntil = 0;
    UFUNCTION() void OnSpellWall(UPrimitiveComponent* BodyPart, AActor* Obstacle, UPrimitiveComponent* ObstaclePart,
                                 FVector Impulse, const FHitResult& Contact);
    friend struct FMageMovementLayer;
    UPROPERTY(EditDefaultsOnly, Category="Combat") TObjectPtr<USpellImpactLibrary> Impacts;
    void ApplySpellImpact(const FTechnique& T, UArcaneWeaving& Victim, FVector Center, float Power, bool bConvert);
    UFUNCTION(NetMulticast, Unreliable) void Recoil(FVector_NetQuantizeNormal RecoilDirection, float Degrees, float Seconds, bool bCaster);
    FVector ReactionAxis = FVector::ZeroVector;
    float ReactionStart = -10, ReactionDuration = .3f, ReactionAngle = 0;
    bool bReceiving = false;
    float LastImpactAt = -10;
    ETechnique LastImpactSpell = ETechnique::Count;
    UPROPERTY(EditDefaultsOnly, Category="Presentation|Tempest")
    TObjectPtr<class UStormflightVfx> StormStyle;
    void UpdateStormflight();
    UPROPERTY(EditDefaultsOnly, Category="Presentation|Tempest")
    TObjectPtr<class UThunderDiveVfx> DiveStyle;
    void UpdateDiveLightning();
    UPROPERTY(EditDefaultsOnly, Category="Presentation|Fusion")
    TObjectPtr<class UPlasmaLanceVfx> PlasmaStyle;
    void UpdatePlasmaCharge();
    UPROPERTY(EditDefaultsOnly, Category="Presentation|Fusion")
    TObjectPtr<class UCometRushVfx> RushStyle;
    TWeakObjectPtr<class UNiagaraComponent> CometWake;
    void UpdateCometWake();
    UPROPERTY(EditDefaultsOnly, Category="Presentation|Fusion")
    TObjectPtr<class UOrbitArsenalVfx> ArsenalStyle;
    TWeakObjectPtr<class UNiagaraComponent> ArsenalWind;
    TArray<TWeakObjectPtr<class UStaticMeshComponent>> ArsenalGusts;
    void UpdateArsenalWind();
    void ArsenalImpact(FVector Site);
    UPROPERTY(EditDefaultsOnly, Category="Presentation|Fusion")
    TObjectPtr<class UGlacialPrisonVfx> BlizzardStyle;
    UPROPERTY(EditDefaultsOnly, Category="Presentation|Fusion")
    TObjectPtr<class USteamVeilVfx> VeilStyle;
    UPROPERTY(EditDefaultsOnly, Category="Presentation|Pyre")
    TObjectPtr<class UPyreStyles> PyreStyles;
    void PyreLayer(ETechnique Spell, FVector Site, USceneComponent* Follow = nullptr,
                   float Size = 1.f, float Window = 0.f);
    void CometImpact(FVector Site);
    void PlasmaImpact(FVector Site);
    UPROPERTY(EditDefaultsOnly, Category="Presentation|Fusion")
    TObjectPtr<class USupernovaVfx> NovaStyle;
    void NovaImpact(FVector Site);
    UPROPERTY(EditDefaultsOnly, Category="Presentation|Fusion")
    TObjectPtr<class UMeteorForgeVfx> ForgeStyle;
    void ForgeImpact(FVector Site);
    UPROPERTY(EditDefaultsOnly, Category="Presentation|Fusion")
    TObjectPtr<class UCryoDischargeVfx> CryoStyle;
    void CryoImpact(FVector Site);
    UPROPERTY(EditDefaultsOnly, Category="Presentation|Fusion")
    TObjectPtr<class UFrozenCircuitVfx> CircuitStyle;
    TWeakObjectPtr<class UNiagaraComponent> PlasmaHeat, PlasmaCurrent;
    void DiveImpact(FVector Contact, bool Return = false);
    float NextDiveSpark = 0;
    TWeakObjectPtr<class UNiagaraComponent> DiveBody;
    bool StormVisible = false;
    float StormStart = 0, NextSky = 0, NextWake = 0;
    int32 SkyCount = 0, WakeCount = 0;
    FVector LiftAnchor = FVector::ZeroVector;
    TWeakObjectPtr<class UNiagaraComponent> StormBody;
    UPROPERTY(EditDefaultsOnly, Category="Presentation|Tempest")
    TObjectPtr<class UChainDischargeVfx> ChainPresentation;
    UFUNCTION(NetMulticast, Unreliable)
    void ChainStrike(FVector_NetQuantize Palm, FVector_NetQuantize Contact, bool HasRelay, FVector_NetQuantize Relay);
    AWeaveForm *FieldAt(FVector Site, ETechnique Cast) const;
    void Dispel(ETechnique Cast, FVector Center);
    friend class FSpellReel;
    TArray<FPlayingStroke> Playing;
    void MovementInk(float Dt);
    void Punctuation(UNiagaraSystem *System, FVector Location, float Size, float Life);
    UFUNCTION(NetMulticast, Unreliable) void EvadeInk();
    float FootDistance = 0, PreviousVertical = 0, LastGlint = -10;
    bool PrevAir = false, PrevDash = false, RightFoot = false;
    void DrawStrokes(ETechnique Spell, EInkMoment Moment, FVector Site, AWeaveForm *Form = nullptr);
    void UpdateStrokes(bool Clear = false);
    UFUNCTION(NetMulticast, Unreliable) void MotionInk(ETechnique Spell);
    friend class AWeaveForm;
    FInscriptionTrace LocalInk, Painted, SavedInk, LocalBase;
    TArray<FIntPoint> Stroke;
    float SealStart = 0;
    float SwishStart = -10, BufferedDraw = -1, BufferedCast = -1;
    int32 SwishSerial = -1;
    bool PredictHold = false;
    int32 SealMask = 0;
    void ReadStroke(FInscriptionTrace &Out, const FInscriptionTrace &Prior, const TArray<FIntPoint> &Input) const;
    bool Capturing = false;
    int32 Sequence = 0;
    float NextSample = 0, NextPreview = 0, FadeStart = -1, LastAura = -10;
    FVector2D MousePath = FVector2D::ZeroVector;
    UPROPERTY() TObjectPtr<class UStaticMeshComponent> AimDisc;
    UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> AimMaterial;
    UPROPERTY(Transient) TObjectPtr<class UNiagaraComponent> SealFX;
    UPROPERTY(Transient) TMap<int32,TObjectPtr<UNiagaraSystem>> SealSystems;
    UPROPERTY() TObjectPtr<class UStaticMeshComponent> Plate;
    UPROPERTY(Transient) TMap<int32, TObjectPtr<class UMaterialInstanceDynamic>> SealMIDs;
    UPROPERTY(Transient) TArray<TObjectPtr<class UNiagaraSystem>> WarmAuras;
    UPROPERTY() TObjectPtr<class UInstancedStaticMeshComponent> Brush;
    UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> BrushInk;
    UPROPERTY() TObjectPtr<class UStaticMesh> InkPlane;
    int32 CachedSegments = 0;
    int32 BrushCount = 0, BrushTail = -1, BrushSerial = -1;
    FIntPoint BrushLast = FIntPoint::ZeroValue;
    UPROPERTY() TArray<TObjectPtr<class UNiagaraComponent>> Auras;
    UPROPERTY(Transient) TObjectPtr<UNiagaraSystem> WarmRibbons;
    UPROPERTY(Transient) TObjectPtr<UNiagaraSystem> WarmScatter;
    UPROPERTY(Transient) TObjectPtr<UNiagaraSystem> WarmWind;
    UPROPERTY(Transient) TObjectPtr<UMaterialInterface> WarmFunnel;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> FunnelLayers;
    UPROPERTY(Replicated) float HeldUntil = 0;
    UPROPERTY(Replicated) EWeavePhase HeldPhase = EWeavePhase::Neutral;
    float HeldStart = 0;

    int32 AuraMask = 0;
    UPROPERTY(Transient) TObjectPtr<UMaterialInterface> PreviousOverlay;
    UPROPERTY(Transient) TArray<TObjectPtr<UObject>> FusionAssets;
    UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> FusionParticles;
    float AuraReleaseStart = -1.f;
    int32 CarriedElement = 0;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> ChargeOverlay;
    float SurgeStart = 0.f;
    float StrikeStart = -10.f;
    bool FollowStrike = false;
    float StrikeSide = 1.f;
    struct FGroundBolt
    {
        TWeakObjectPtr<UNiagaraComponent> Component;
        float Expires;
    };
    TArray<FGroundBolt> GroundBolts;
    float NextBolt = 0;
    FRandomStream BoltRandom;
    void UpdateTempest(float Time);
    void HandleInput(float Dt);
    void Think();
    void SpawnBot();
    void UpdateRound();
    void Startup();
    void Interrupt(float Time);
    void Simulate(float Dt);
    void SetMovement();
    void ChangeMana(float Delta);
    void Field(ETechnique Id, FVector Where);
    void ProjectileHit(ETechnique Id, FVector Where, bool Direct, float Scale);
    FTransform Home;
    FVector Direction, Origin, Destination;
    float NextRivalScan = 0;
    bool InSpellFlight = false;
    float PriorBrake = 0, PriorSpeed = 0, PriorAccel = 0;
    float Walk = 480, Gravity = 1, LastSpend = -10, NextThink = 0, MotionEnd = 0, OrbitEnd = 0,
          Takeoff = 0;
    UPROPERTY(Replicated) int32 Shots = 0;
    bool WasAir = false, HitDash = false, ManualHeld = false;
    TWeakObjectPtr<UAbilitySystemComponent> BoundSystem;
    void HealthChanged(const FOnAttributeChangeData &Data);
};

UENUM()
enum class EFormKind : uint8
{
    Bolt,
    Field,
    Prison,
    Orbit,
    Meteor,
    Wave,
    Trail,
    Fragment,
    Surface
};
UCLASS()
class AWeaveForm : public AActor
{
    GENERATED_BODY()
  public:
    AWeaveForm();
    UPROPERTY(Replicated) ETechnique Id = ETechnique::ArcBolt;
    UPROPERTY(Replicated) EFormKind Kind = EFormKind::Bolt;
    UPROPERTY(Replicated) float Radius = 20;
    UPROPERTY() TObjectPtr<UArcaneWeaving> Source;
    FVector Velocity = FVector::ZeroVector, Start = FVector::ZeroVector;
    UPROPERTY(Replicated) FVector Goal = FVector::ZeroVector;
    UPROPERTY(Replicated) float Birth = 0;
    UPROPERTY(Replicated) float Expires = 0;
    float Next = 0, Scale = 1;
    int32 Index = 0;
    float Applied = 0;
    bool Hit = false, Reflected = false;
    void Init(UArcaneWeaving *OwnerWeave, ETechnique Spell, EFormKind Type, FVector Location, float Life);
    void Simulate(float Dt);
    virtual void Tick(float Dt) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &Props) const override;

  private:
    friend struct FSpellWorld;
    friend class FWeaveTest;
    UPROPERTY(Replicated) bool bIce = false;
    UPROPERTY(Replicated) float SuppressedUntil = 0;
    float NextContact = 0;
    float NextTrack = 0;
    int32 Bounces = 0;
    FVector FieldDrift = FVector::ZeroVector;
    float MaxFieldRadius = 0, ClearedRadius = 0;
    FVector ClearedAt = FVector::ZeroVector;
    void ShowMeteor();
    void UpdateArcWake(const FVector& Previous);
    void UpdatePlasmaWake(const FVector& Previous);
    void UpdateNovaCore();
    void UpdateCryoWake(const FVector& Previous);
    friend class UArcaneWeaving;
    void StartCircuit();
    void StartBlizzard();
    void StartVeil(UNiagaraSystem* Cloud);
    virtual void Destroyed() override;
    friend class FSpellReel;
    UPROPERTY(ReplicatedUsing=RefreshIce) uint32 BrokenIce = 0;
    UFUNCTION() void RefreshIce();
    uint64 FlightFrame = MAX_uint64;
    uint32 RemovedIce = 0;
    TArray<float> IceHP;
    TArray<TWeakObjectPtr<class UBoxComponent>> IceWalls, IceCores;
    TArray<TWeakObjectPtr<UNiagaraComponent>> IceCrowns;
    bool Standing(int32 I) const { return IceHP.IsValidIndex(I) && !(BrokenIce & (1u << I)); }
    void BuildIce();
    int32 Sector(FVector Point) const;
    bool Powered(FVector Point) const;
    void FlashCircuit(bool Pulse);
    float CircuitFlashTime = -100.f;
    TArray<FVector> CircuitFeet;
    TArray<FVector> CircuitTips;
    int32 CircuitStep = 0;
    void BeginForgeRain();
    void UpdateForgeRain(float Progress);
    UPROPERTY(Transient) TArray<TObjectPtr<class UStaticMeshComponent>> ForgeStones;
    TArray<FVector> ForgeOrigins, ForgeSites;
    TArray<float> ForgeSizes;
    float NextNovaArc = 0;
    UPROPERTY(Transient) TArray<TObjectPtr<class UNiagaraComponent>> PlasmaRails;
    UPROPERTY(Transient) TObjectPtr<class UNiagaraComponent> ArcWake;
    FVector LastArcHead = FVector::ZeroVector;
    FVector ArcOrigin = FVector::ZeroVector;
    FVector ArcDirection = FVector::ZeroVector;
    UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> Tail;
    UPROPERTY() TObjectPtr<class UStaticMeshComponent> Rock;
    UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> Warning;
    bool Shown = false;
};
