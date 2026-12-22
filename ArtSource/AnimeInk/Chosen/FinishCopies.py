"""Finish the numbered project copies using their existing master graphs and imported emitters."""
import unreal as u
import re
a=u.get_editor_subsystem(u.EditorAssetSubsystem)
mat=u.MaterialEditingLibrary
root='/Game/VFX/Chosen/'
collection=a.load_asset(root+'DA_SpellArtwork')
cues=list(collection.get_editor_property('spells'))
if a.get_metadata_tag(collection,'PressPass'):
    raise RuntimeError('Already tuned. Use the asset editors to customise.')
def main(n):
    e=cues[n-1]
    return e.get_editor_property('travel') or e.get_editor_property('burst')
def save(asset):
    if not a.save_loaded_asset(asset,False):raise RuntimeError(asset.get_path_name())
steam=main(28)
if not u.InkRendererTools.borrow_emitter(steam,main(15),'Smoke','ColdSteam'):raise RuntimeError('Steam layer')
smoke=a.load_asset(root+'15_Encroach/MI_M_Free_Spells_Smoke')
path=root+'28_SteamVeil/MI_ColdSteam'
mist=a.load_asset(path) if a.does_asset_exist(path) else a.duplicate_asset(smoke.get_path_name().split('.')[0],path)
u.InkRendererTools.ink_slots(steam,{smoke.get_path_name():mist})
save(steam)
cues[27].set_editor_properties(dict(travel=steam,show_burst=False,travel_scale=1.15))
cues[22].set_editor_property('travel_scale',.33)
cues[13].set_editor_property('burst_scale',.32)
cues[4].set_editor_property('burst_scale',.28)
# Interleave warm and cold light instead of averaging complementary dyes.
pal={
'T':((.009,.094,.45),(.012,.63,1),(.81,.975,1)),
'V':((.026,.004,.09),(.33,.035,.89),(.834,.49,1)),
'P':((.27,.002,.002),(1,.106,.003),(1,.765,.23)),
'F':((.013,.107,.245),(.14,.65,.91),(.83,.99,1)),
'M':((.049,.106,.158),(.44,.71,.77),(.99,.92,.77)),
'D':((.013,.007,.026),(.165,.046,.035),(.57,.24,.144))}
# Each row defines body family, secondary family, exposure, light cap and edge threshold.
recipe=[
('T','T',1.5,1.88,.33),('T','T',1.41,1.91,.33),('T','T',1.12,1.37,.42),('T','T',1.29,1.55,.36),
('V','V',.97,1.14,.38),('V','V',.85,1.45,.46),('V','V',1.11,1.25,.41),('V','V',1.15,1.41,.36),
('P','P',1.25,1.63,.31),('P','P',1.18,1.58,.37),('P','P',1.31,1.61,.33),('P','P',.97,1.22,.46),
('F','F',1.28,1.62,.34),('F','F',.93,1.25,.41),('F','F',.86,1.17,.46),('F','F',1.37,1.79,.35),
('T','V',1.1,1.46,.37),('T','V',1.27,1.76,.32),('P','T',1.34,1.66,.33),('P','T',1.08,1.55,.41),
('F','T',1.19,1.64,.39),('T','F',1.05,1.47,.44),('P','V',.98,1.58,.37),('P','V',1.21,1.55,.42),
('F','V',1.16,1.42,.41),('F','V',.94,1.25,.39),('P','F',1.17,1.47,.37),('M','P',.94,1.19,.32)]
for p in a.list_assets('/Game/VFX/Chosen',recursive=True):
    if '/MI_' not in p or '/Support/' in p or '/MI_Forge' in p:continue
    k=p.split('/')[4][:2]
    if not k.isdigit() or int(k)>28:continue
    n=int(k)
    obj=a.load_asset(p)
    name=obj.get_name().lower()
    params=set(map(str,mat.get_scalar_parameter_names(obj)))
    if not params:continue
    base,second,exposure,peak,cut=recipe[n-1]
    alt=any(x in name for x in ['ring','spiral','spark','flash','streak','shock','ripple','plane','star','glow','mote'])
    family=second if alt else base
    fog=any(x in name for x in ['dust','smoke','foam','steam'])
    if fog:family='M' if base in ['M','F'] else 'D' if base=='P' else 'V'
    if 'debris' in name and n!=8:family='D'
    if n==6 and 'dark' in name:peak=.32
    if n==28:family='P' if 'ripple' in name else 'M'
    density=.83
    if fog:density=.27 if n==28 else .16 if n in [10,20,14,23] else .24
    elif 'glow' in name or 'flare' in name:density=.21
    elif 'distort' in name:density=.28
    elif 'trail' in name:density=.58
    elif n in (4,5,7,14,17,24):density=.49
    controls={'Density':density,'Exposure':exposure,'Peak':peak,'Blend':.985,'Cut':cut,'Edge':.037 if fog else .024,'EdgeWeight':.79 if fog else .87,'Highlight':.81 if fog else .695}
    for key,num in controls.items():
        if 'Print '+key in params:mat.set_material_instance_scalar_parameter_value(obj,'Print '+key,num)
    if 'Print Blend' in params:
        for key,v in zip(['Shade','Pigment','Paper'],pal[family]):
            mat.set_material_instance_vector_parameter_value(obj,'Print '+key,u.LinearColor(*v,1))
    mat.update_material_instance(obj)
    save(obj)
    u.log('PRINT_PASS '+name)
collection.set_editor_property('spells',cues)
a.set_metadata_tag(collection,'PressPass','1')
save(collection)
u.log('PRESS_DONE')
