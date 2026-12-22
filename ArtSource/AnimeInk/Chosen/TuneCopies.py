"""One-time editing pass on Chosen copies. List values are density, lifetime, muted and local emitters."""
import unreal as u
import re
a=u.get_editor_subsystem(u.EditorAssetSubsystem)
root='/Game/VFX/Chosen'
tuning={
1:(.46,.33,'BeamLine Bolt* Hop* Light* Sparks2 Sparks3 Sparks4 MuzzleGlow',''),
2:(.61,.37,'BeamLine Bolt* Hop* Light* Sparks2 Sparks3 Sparks4 MuzzleGlow',''),
3:(.44,.68,'Ray','Flash'),
4:(.48,.41,'Wave',''),
5:(.47,.58,'Spiral1','Wave'),
6:(.54,.32,'Light',''),
7:(.46,.64,'','Smoke Wave'),
8:(.43,.44,'Glow DustGlow* Dust2 Light','RockBurst RockChunks Dust GroundShockwave'),
9:(.68,.62,'REF Spiral1','Flash'),
10:(.44,.52,'ShockDome LensStreak Light Glow Glints','Burst Fireball Shockwave FireRing Flames'),
11:(.72,.56,'Wave Spiral1',''),
12:(.53,.77,'Ray','Smoke'),
13:(.37,.51,'Flash REF Mesh1 Mesh2 Spiral1 Ray',''),
14:(.56,.51,'Mesh1 Mesh2 Trace','Wave'),
15:(.42,.74,'Spiral1',''),
16:(.55,.44,'GlyphRing Light','StarFlash'),
17:(.34,.58,'Wave',''),
18:(.61,.58,'StormCloud BoltGlow1 Light','ShockRing'),
19:(.48,.42,'Light SmokeTrail GlowTrail Core',''),
20:(.49,.51,'ShockDome LensStreak Light Glow','Fireball Flames Burst Shockwave FireRing'),
21:(.51,.39,'Fireball Flames LensStreak Light Glow Embers Smoke','Burst Shockwave'),
22:(.54,.56,'Spiral1',''),
23:(.14,.23,'Rock Light Core CoreFlame GlowTrail Ribbon',''),
24:(.43,.46,'Wave','Smoke'),
25:(.41,.36,'Light Core* Star* HeadStar Ribbon2 Ribbon3',''),
26:(.52,.62,'Trace Ray Spiral1','Wave'),
27:(.55,.45,'Light LensStreak Glow Fireball','Flames Shockwave'),
28:(.29,.62,'WaveWall WaterDrops Light','Foam')}
for path in a.list_assets(root,recursive=True):
    if '/NS_' not in path:continue
    num=int(path.split('/')[4][:2])
    if num>28:continue
    obj=a.load_asset(path)
    if a.get_metadata_tag(obj,'EditedStackV1'):continue
    d,l,remove,follow=tuning[num]
    if '/Support/' in path:
        d=max(.44,d)
        l=.85
        remove='PalmSilhouette TravelGlyph SignatureEmblem ReleaseSilhouette'
        follow=''
    names=[s.split('@')[0].split(' ')[0] for s in u.InkRendererTools.retune_ink(obj,0,1,[],[])]
    mute=[n for n in names if any(n.startswith(k[:-1]) if k.endswith('*') else n==k for k in remove.split())]
    if len(mute)>=len(names):continue
    changed=u.InkRendererTools.retune_ink(obj,d,l,mute,follow.split())
    a.set_metadata_tag(obj,'EditedStackV1','yes')
    if not a.save_loaded_asset(obj,False):raise RuntimeError(path)
    u.log('STACK_EDIT '+obj.get_name()+' '+str(changed))
u.log('STACKS_DONE')
