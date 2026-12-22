#include "MageSpellData.h"

// Registered semantic identities for editable spell definitions.
UE_DEFINE_GAMEPLAY_TAG_STATIC(TagStaticField, "Spell.Storm.StaticField");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TagThunderline, "Spell.Storm.Thunderline");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TagTempestArray, "Spell.Storm.TempestArray");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TagRepulseWave, "Spell.Gravity.RepulseWave");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TagOrbit, "Spell.Gravity.Orbit");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TagEventHorizon, "Spell.Gravity.EventHorizon");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TagShardVolley, "Spell.Prism.ShardVolley");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TagRefractionWall, "Spell.Prism.RefractionWall");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TagLattice, "Spell.Prism.Lattice");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TagCathedralOfLight, "Spell.Prism.CathedralOfLight");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TagPulseRing, "Spell.Echo.PulseRing");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TagRefrain, "Spell.Echo.Refrain");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TagDisrupt, "Spell.Echo.Disrupt");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TagCrescendo, "Spell.Echo.Crescendo");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TagCDStaticField, "Cooldown.Spell.StaticField");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TagCDThunderline, "Cooldown.Spell.Thunderline");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TagCDTempestArray, "Cooldown.Spell.TempestArray");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TagCDRepulseWave, "Cooldown.Spell.RepulseWave");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TagCDOrbit, "Cooldown.Spell.Orbit");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TagCDEventHorizon, "Cooldown.Spell.EventHorizon");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TagCDShardVolley, "Cooldown.Spell.ShardVolley");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TagCDRefractionWall, "Cooldown.Spell.RefractionWall");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TagCDLattice, "Cooldown.Spell.Lattice");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TagCDCathedral, "Cooldown.Spell.CathedralOfLight");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TagCDPulseRing, "Cooldown.Spell.PulseRing");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TagCDRefrain, "Cooldown.Spell.Refrain");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TagCDDisrupt, "Cooldown.Spell.Disrupt");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TagCDCrescendo, "Cooldown.Spell.Crescendo");

namespace MageTags
{
	UE_DEFINE_GAMEPLAY_TAG(Storm, "Discipline.Storm");
	UE_DEFINE_GAMEPLAY_TAG(Gravity, "Discipline.Gravity");
	UE_DEFINE_GAMEPLAY_TAG(Prism, "Discipline.Prism");
	UE_DEFINE_GAMEPLAY_TAG(Echo, "Discipline.Echo");
	UE_DEFINE_GAMEPLAY_TAG(ArcBolt, "Spell.Storm.ArcBolt");
	UE_DEFINE_GAMEPLAY_TAG(SingularitySeed, "Spell.Gravity.SingularitySeed");
	UE_DEFINE_GAMEPLAY_TAG(CastPrimary, "Input.Cast.Primary");
	UE_DEFINE_GAMEPLAY_TAG(CastSecondary, "Input.Cast.Secondary");
	UE_DEFINE_GAMEPLAY_TAG(SwitchSecondary, "Input.Attunement.Switch");
	UE_DEFINE_GAMEPLAY_TAG(Dodge, "Input.Dodge");
	UE_DEFINE_GAMEPLAY_TAG(Casting, "State.Casting");
	UE_DEFINE_GAMEPLAY_TAG(Channeling, "State.Channeling");
	UE_DEFINE_GAMEPLAY_TAG(HitStun, "State.HitStun");
	UE_DEFINE_GAMEPLAY_TAG(DodgeRecovery, "State.Dodge.Recovery");
	UE_DEFINE_GAMEPLAY_TAG(DodgeInvulnerable, "State.Dodge.Invulnerable");
	UE_DEFINE_GAMEPLAY_TAG(DodgeCooldown, "Cooldown.Dodge");
	UE_DEFINE_GAMEPLAY_TAG(SwitchCooldown, "Cooldown.Attunement.Switch");
	UE_DEFINE_GAMEPLAY_TAG(ArcBoltCooldown, "Cooldown.Spell.ArcBolt");
	UE_DEFINE_GAMEPLAY_TAG(SeedCooldown, "Cooldown.Spell.SingularitySeed");
}

const UMageSpellData* UMageSpellLibrary::Find(FGameplayTag Discipline, int32 Slot) const
{
	for (const UMageSpellData* Spell : Spells)
	{
		if (Spell && Spell->Discipline == Discipline && Spell->Slot == Slot)
		{
			return Spell;
		}
	}
	return nullptr;
}
