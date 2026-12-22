#pragma once
#include "CoreMinimal.h"

class AMageSpellProjectile;
class AMageSpellZone;
class AMageGravityField;
class UMageSpellVfx;

namespace MageInteractions
{
	void ProjectileMeetsZone(AMageSpellProjectile& Projectile, AMageSpellZone& Zone);
	void ProjectileMeetsSeed(AMageSpellProjectile& Projectile, AMageGravityField& Seed);
	void PulseMeetsZone(AMageSpellZone& Pulse, AMageSpellZone& Zone);
	void PulseMeetsSeed(AMageSpellZone& Pulse, AMageGravityField& Seed);
	void DischargeNetwork(AActor& Source, AMageSpellZone& Start, float Damage, const UMageSpellVfx* Look = nullptr);
}
