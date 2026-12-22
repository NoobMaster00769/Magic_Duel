"""Final camera and movement settings for the active project collection. Run once after FinishCopies."""
import unreal as u
a=u.get_editor_subsystem(u.EditorAssetSubsystem)
root='/Game/VFX/Chosen/'
c=a.load_asset(root+'DA_SpellArtwork')
if a.get_metadata_tag(c,'MotionPass'):raise RuntimeError('Use the live settings to tune existing art')
spells=list(c.get_editor_property('spells'))
# Hard cap in seconds for the one-shot slot, independently of held auras and travelling bodies.
for n,seconds in enumerate([.32,.35,.61,.34,.49,.68,.54,.66,.41,.94,.6,1,.55,.75,.6,.45,.39,.79,.52,1.16,.49,.44,1.16,.48,.35,.83,.57,1.1],1):
    spells[n-1].set_editor_property('burst_window',seconds)
def main(n):
    cue=spells[n-1]
    return cue.get_editor_property('travel') or cue.get_editor_property('burst')
c.set_editor_properties(dict(spells=spells,combat_blur=.015,pen_flare=.83,foot_dust=main(15),evasion=main(4),dodge_glint=main(16),movement_scale=.79,step_spacing=206.))
mist=a.load_asset(root+'28_SteamVeil/MI_ColdSteam')
for key,num in [('Density',.69),('Cut',.21),('Exposure',1.47),('EdgeWeight',.52)]:
    u.MaterialEditingLibrary.set_material_instance_scalar_parameter_value(mist,'Print '+key,num)
u.MaterialEditingLibrary.update_material_instance(mist)
if not a.save_loaded_asset(mist,False):raise RuntimeError('Mist')
a.set_metadata_tag(c,'MotionPass','1')
if not a.save_loaded_asset(c,False):raise RuntimeError('Save')
u.log('MOTION_READY')
