#pragma once
#include "CoreMinimal.h"

class AMageCharacter;
class AMageSpellProjectile;
class AMageSpellZone;
class UMageSpellData;
class AMageGameMode;
class UAbilitySystemComponent;

namespace MageExecution
{
	bool Cast(AMageCharacter& Caster, const AMageGameMode& Mode, const UMageSpellData& Spell, FVector Direction);
	AMageSpellZone* SpawnZone(AActor& Source, const UMageSpellData& Spell, FVector Center, FVector Forward, float Radius, int32 Depth = 0);
	void DamageArea(AActor& Source, FVector Center, float Radius, float Damage, TSet<AActor*>& HitTargets);
	const AMageGameMode* Mode(const AActor& Source);
}
