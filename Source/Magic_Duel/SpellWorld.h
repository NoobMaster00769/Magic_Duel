#pragma once
#include "ArcaneWeaving.h"
#include "SpellWorld.generated.h"

UCLASS(BlueprintType)
class USpellWorldRules : public UDataAsset
{
    GENERATED_BODY()
  public:
    USpellWorldRules();
    UPROPERTY(EditAnywhere, Category="Tempest") bool ArcInterception = true;
    UPROPERTY(EditAnywhere, Category="Tempest", meta=(ClampMin="1",ClampMax="14")) int32 ChainNodes = 9;
    UPROPERTY(EditAnywhere, Category="Tempest", meta=(ClampMin="1",ClampMax="14")) int32 BoltNodes = 4;
    UPROPERTY(EditAnywhere, Category="Tempest", meta=(ClampMin=".02",ClampMax=".18")) float HopSeconds = .068f;
    UPROPERTY(EditAnywhere, Category="Tempest", meta=(ClampMin="0",ClampMax="600")) float IceJumpReach = 390;
    UPROPERTY(EditAnywhere, Category="Tempest", meta=(ClampMin="0",ClampMax="1")) float IceShockScale = .42f;
    UPROPERTY(EditAnywhere, Category="Tempest", meta=(ClampMin=".1",ClampMax="4")) float LinkWidth = 1.65f;
    UPROPERTY(EditAnywhere, Category="Tempest", meta=(ClampMin=".04",ClampMax=".28")) float LinkSeconds = .19f;
    UPROPERTY(EditAnywhere, Category="Tempest", meta=(ClampMin="30",ClampMax="350")) float ForkLength = 164;
    UPROPERTY(EditAnywhere, Category="Tempest", meta=(ClampMin="0",ClampMax="2")) float PlasmaFlashScale = .87f;
    // Projectile-only tolerance. Does not change hit size against characters or cover.
    UPROPERTY(EditAnywhere, Category="Projectiles", meta=(ClampMin="0",ClampMax="60")) float ClashPadding = 18;
    UPROPERTY(EditAnywhere, Category="Projectiles", meta=(ClampMin="0",ClampMax=".5")) float ReturnWindow = .18f;
    UPROPERTY(EditAnywhere, Category="Projectiles", meta=(ClampMin="0",ClampMax="1")) float ReturnAim = 1;
    UPROPERTY(EditAnywhere, Category="Projectiles", meta=(ClampMin=".5",ClampMax="1.5")) float ReturnSpeed = 1;
    UPROPERTY(EditAnywhere, Category="Projectiles", meta=(ClampMin="0",ClampMax="2")) float VaporScale = .85f;
    UPROPERTY(EditAnywhere, Category="Projectiles", meta=(ClampMin=".1",ClampMax="2")) float VaporSeconds = .75f;
    UPROPERTY(EditAnywhere, Category="Projectiles", meta=(ClampMin="0",ClampMax="8")) int32 ClashChips = 4;
    // Empty slots inherit the Steam Veil bank and flash.
    UPROPERTY(EditAnywhere, Category="Projectiles") TObjectPtr<UNiagaraSystem> VaporCloud;
    UPROPERTY(EditAnywhere, Category="Projectiles") TObjectPtr<UNiagaraSystem> VaporFlash;
    // Multipliers on the combat rules' Prison HP, per independently breakable piece.
    UPROPERTY(EditAnywhere, Category="Ice", meta=(ClampMin=".05",ClampMax="5")) float PillarDurability = 1;
    UPROPERTY(EditAnywhere, Category="Ice", meta=(ClampMin=".05",ClampMax="5")) float NodeDurability = .75f;
    UPROPERTY(EditAnywhere, Category="Ice", meta=(ClampMin="0",ClampMax="5")) float MeltMultiplier = 1.6f;
    UPROPERTY(EditAnywhere, Category="Ice", meta=(ClampMin="0",ClampMax="1")) float BlastSpill = .42f;
    UPROPERTY(EditAnywhere, Category="Ice", meta=(ClampMin="0",ClampMax="2")) float DisruptTime = .8f;
    UPROPERTY(EditAnywhere, Category="Ice", meta=(ClampMin="0",ClampMax="10")) int32 BreakChips = 5;
    UPROPERTY(EditAnywhere, Category="Surfaces", meta=(ClampMin="0",ClampMax="5")) float BurnSeconds = 1.65f;
    UPROPERTY(EditAnywhere, Category="Surfaces", meta=(ClampMin="0",ClampMax="10")) float BurnDamage = 4;
    UPROPERTY(EditAnywhere, Category="Surfaces", meta=(ClampMin=".35",ClampMax="2")) float BurnInterval = .75f;
    UPROPERTY(EditAnywhere, Category="Surfaces", meta=(ClampMin=".1",ClampMax="6")) float FrostSeconds = 2.2f;
    UPROPERTY(EditAnywhere, Category="Surfaces", meta=(ClampMin=".1",ClampMax="1")) float Traction = .32f;
    UPROPERTY(EditAnywhere, Category="Surfaces", meta=(ClampMin="0",ClampMax="3")) float SteamSeconds = .85f;
    UPROPERTY(EditAnywhere, Category="Surfaces", meta=(ClampMin="60",ClampMax="240")) float TrailSpacing = 125;
    UPROPERTY(EditAnywhere, Category="Forces", meta=(ClampMin="0",ClampMax="1600")) float ScatterSpeed = 740;
    UPROPERTY(EditAnywhere, Category="Forces", meta=(ClampMin="0",ClampMax="250")) float LooseMassLimit = 45;
    UPROPERTY(EditAnywhere, Category="Forces", meta=(ClampMin="0",ClampMax=".7")) float Bend = .33f;
    UPROPERTY(EditAnywhere, Category="Forces", meta=(ClampMin="0",ClampMax="600")) float UpdraftLift = 335;
    UPROPERTY(EditAnywhere, Category="Forces", meta=(ClampMin="0",ClampMax="1")) float WallStagger = .19f;
    UPROPERTY(EditAnywhere, Category="Forces", meta=(ClampMin="0",ClampMax="900")) float RelayReach = 530;
    UPROPERTY(EditAnywhere, Category="Fragments", meta=(ClampMin="0",ClampMax="24")) int32 MaxFragments = 14;
    UPROPERTY(EditAnywhere, Category="Fragments", meta=(ClampMin=".3",ClampMax="4")) float FragmentLife = 2.4f;
    UPROPERTY(EditAnywhere, Category="Fragments") TObjectPtr<UStaticMesh> IceShard;
    UPROPERTY(EditAnywhere, Category="Fragments") TObjectPtr<UMaterialInterface> IceSurface;
    UPROPERTY(EditAnywhere, Category="Surfaces") TObjectPtr<UMaterialInterface> Scorch;
    UPROPERTY(EditAnywhere, Category="Surfaces") TObjectPtr<UMaterialInterface> Rime;
    UPROPERTY(EditAnywhere, Category="Surfaces") TObjectPtr<UStaticMesh> Plane;
};

// Only instances explicitly placed by the level designer opt into structural damage.
UCLASS(Blueprintable)
class AMageReactiveProp : public AActor
{
    GENERATED_BODY()
  public:
    AMageReactiveProp();
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> Body;
    UPROPERTY(EditAnywhere, Category="Response", meta=(ClampMin="1")) float Durability = 130;
    UPROPERTY(EditAnywhere, Category="Response") bool Conductive = false;
    UPROPERTY(EditAnywhere, Category="Response") bool Flammable = false;
    UPROPERTY(EditAnywhere, Category="Response") bool Freezable = true;
    UPROPERTY(EditAnywhere, Category="Response") bool Breakable = true;
    UPROPERTY(EditAnywhere, Category="Response") bool Loose = false;
    UPROPERTY(ReplicatedUsing=Refresh) bool Broken = false;
    UPROPERTY(ReplicatedUsing=Refresh) TObjectPtr<UMaterialInterface> Coating;
    UFUNCTION() void Refresh();
    void ResetProp();
    void React(UArcaneWeaving& W, ETechnique Id, float Strength);
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Props) const override;
    virtual void BeginPlay() override;
  private:
    FTransform Initial;
    float Wear = 0;
    FTimerHandle Thaw;
};

struct FSpellWorld
{
    static const USpellWorldRules& Rules(const UArcaneWeaving& W);
    static void CheckFlights(AWeaveForm& First, float Dt);
    static void Redirect(UArcaneWeaving& W, AWeaveForm& Shot);
    static void Resolve(UArcaneWeaving& W, ETechnique Id, FVector Point, AActor* Direct = nullptr, bool Trail = false);
    static void Fragments(UArcaneWeaving& W, ETechnique Id, FVector Point, bool Ice, int Count);
    static void Patch(UArcaneWeaving& W, ETechnique Id, FVector Point, float Radius, bool Ice);
    static void Shatter(AWeaveForm& F, FVector At);
    static bool Special(AWeaveForm& F, float Dt);
    static void Movement(UArcaneWeaving& W);
    static bool Clear(UArcaneWeaving& W, FVector From, FVector To, AActor* Ignore = nullptr);
    static void TraceIce(UArcaneWeaving& W, AWeaveForm& Ring, int32 Entry, ETechnique Id, bool CanHit);
    static void Relay(UArcaneWeaving& W, ETechnique Id, FVector At, AActor* Direct);
};
