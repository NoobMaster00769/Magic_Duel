"""One-shot pass on the project's Chosen copies. Hand edits belong in DA_SpellArtwork."""
import unreal as u
a=u.get_editor_subsystem(u.EditorAssetSubsystem)
root='/Game/VFX/Chosen/'
art=a.load_asset(root+'DA_SpellArtwork')
if a.get_metadata_tag(art,'FlowPass'): raise RuntimeError('Already applied')
spells=list(art.get_editor_property('spells'))
v=u.Vector
def get(s,k):return s.get_editor_property(k)
def save(o):
    if not a.save_loaded_asset(o,False):raise RuntimeError(o.get_path_name())
def rot(p=0,y=0,r=0):return u.Rotator(pitch=p,yaw=y,roll=r)
def tune(s,**kw):
    s.set_editor_properties(kw)
    return s
arc=a.load_asset(root+'Strokes/SM_SwordWind')
def add(s,name,**kw):
    c=s.copy()
    layers.append(tune(c,label=name,**kw))
for n,cue in enumerate(spells[:28],1):
    layers=list(get(cue,'strokes'))
    for s in layers[:]:
        name=get(s,'label')
        count=get(s,'copies')
        if count>1 and n not in (22,26):
            tune(s,scatter=.32 if count>4 else .17,flutter=6 if n not in (12,15) else 1.8)
        if get(s,'moment')==u.InkMoment.BURST:
            tune(s,snap=.44 if n not in (6,10) else .1)
        if name in ('Outward force','Lift','Shock front','Pressure','Compression ring','Crater','Solar edge','Freezing front'):
            tune(s,mesh=arc,spin=rot(0,331),tilt=rot(4,0,-5),snap=.69,flutter=5,fall=.16)
            add(s,'Trailing brush',size=get(s,'size')*v(.84,.79,.53),bearing=167,delay=.045,
                spin=rot(0,-157),tilt=rot(-4,0,2),snap=.47)
        if name=='Swept stones':tune(s,size=v(24,15,18),stagger=.006,revolution=53)
        if name=='Tightening orbit':
            tune(s,tilt=rot(18,0,-7),flutter=14,spin=rot(0,-580,41))
            add(s,'Inward curl',size=v(433,376,14),bearing=151,delay=.068,tilt=rot(-13,0,15))
        if name=='Infall':tune(s,stagger=.012,scatter=.49,flutter=17)
        if name=='Rising wind':tune(s,tilt=rot(29,0,-13),flutter=15,velocity_lag=.046,spin=rot(0,402,19))
        if name=='Ram pressure':tune(s,size=v(128,182,13),flutter=7,spin=rot(0,0,302))
        if name=='Lower current':
            tune(s,size=v(114,72,7),tilt=rot(41,-12,18),spin=rot(0,227,0),flutter=17,velocity_lag=.063)
        if name=='Electrified edges':
            tune(s,size=v(111,11,19),copies=2,tilt=rot(64,38,0),revolution=218,flutter=16,velocity_lag=.045,pulse=4.1)
            for side in (-1,1):
                add(s,'Wind shear '+str(side),copies=1,size=v(164,12,24),tilt=rot(69,side*14,0),
                    **{'from':v(-28,side*32,-52)},to=v(-32,side*48,-81),revolution=0,
                    velocity_lag=.08,flutter=9,delay=.04,seconds=.56,end_scale=v(.18,.4,.5))
        if name=='Comet tail':
            tune(s,size=v(164,31,47),**{'from':v(-76,0,-8)},to=v(-124,0,9),
                end_scale=v(1.28,.35,.24),flutter=8,velocity_lag=.015,spin=rot(0,0,418),rise=.052,fall=.19)
            for side in (-1,1):
                add(s,'Split fire '+str(side),size=v(126,14,26),**{'from':v(-66,side*23,-21)},to=v(-151,side*50,side*27),
                    delay=.029 if side==1 else .066,tilt=rot(side*6,180+side*9,0),spin=rot(0,0,side*627),seconds=.37)
        if name=='Shear':tune(s,size=v(128,111,9),flutter=6,tilt=rot(69,8,21),spin=rot(0,0,380))
        if name=='Wake':
            tune(s,mesh=get(layers[0],'mesh'),size=v(49,10,12),
                 tilt=rot(63,0,0),seconds=.27,copies=3,scatter=.53,flutter=11,to=v(21,0,-19),end_scale=v(.11,.12,.11))
        if n==28:
            if name in ('Cool boundary','Heat edge'):
                tune(s,seconds=0)
            else:
                mi=get(s,'surface')
                u.MaterialEditingLibrary.set_material_instance_scalar_parameter_value(mi,'Opacity',.12)
                u.MaterialEditingLibrary.update_material_instance(mi)
                save(mi)
        if name in ('Wave crest 0','Wave crest 2','Wave crest -3'):tune(s,delay=.034,flutter=9)
        if name in ('Induction arcs','Propulsion wake','Plasma sheath','Backdraft','Outer arc','Single fork','Descent trace'):
            tune(s,flutter=5.5)
        if name in ('Return stroke','Stress line'):tune(s,flutter=2.4,fall=.09)
        if name=='Gyroscope':tune(s,mesh=arc,size=v(72,98,5),flutter=4)
        if name=='Conduction':tune(s,flutter=6.4,stagger=.045)
        if name=='Pulse node':tune(s,flutter=9,pulse=2.45)
        if name=='Ice spear':tune(s,spin=rot(0,0,286))
        if name=='Binding':tune(s,mesh=arc,spin=rot(0,112),flutter=5)
        if name=='Temperature front':tune(s,flutter=14,snap=.24)
    cue.set_editor_property('strokes',layers)
    if n in [5,6,7,8,17,24]:
        tune(cue,burst_scale={5:.44,6:.52,7:.43,8:.46,17:.49,24:.56}[n],burst_window=.69 if n!=17 else .92)
    if n==28:tune(cue,travel_scale=1.64)
    u.log('FLOW %d %s %s'%(n,get(cue,'travel'),get(cue,'burst')))
# Rebalance existing particles, keeping the original textures and emitter graphs.
for n,rate,life in [(5,1.33,1.08),(6,1.55,1.04),(7,1.11,1.09),(17,1.63,1.22),(24,1.28,1.16),(28,1.86,1.39)]:
    slot=spells[n-1]
    system=get(slot,'travel') or get(slot,'burst')
    if not a.get_metadata_tag(system,'FlowPass'):
        report=u.InkRendererTools.retune_ink(system,rate,life,[],[])
        u.log('FLOW_STACK '+str(list(report)))
        if not u.InkRendererTools.bake_ink(system):raise RuntimeError(system.get_name())
        a.set_metadata_tag(system,'FlowPass','1')
        save(system)
for name,density,cut in [('ColdSteam',.89,.14),('MI_CVX_Water_Foam',.34,.23),('MI_CVX_Water_Ripples',.06,.53)]:
    mi=a.load_asset(root+'28_SteamVeil/MI_'+name)
    for param,x in [('Density',density),('Cut',cut)]:
        u.MaterialEditingLibrary.set_material_instance_scalar_parameter_value(mi,'Print '+param,x)
    u.MaterialEditingLibrary.update_material_instance(mi)
    save(mi)
art.set_editor_property('spells',spells)
a.set_metadata_tag(art,'FlowPass','1')
save(art)
u.log('FLOW_DONE')