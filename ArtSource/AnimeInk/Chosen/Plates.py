"""Author editable spell volumes. Existing OBJ files, MIs and tuned layer lists are preserved."""
import unreal as ue
import pathlib
source=pathlib.Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))/'ArtSource/AnimeInk/Chosen'
root='/Game/VFX/Chosen'
assets=ue.get_editor_subsystem(ue.EditorAssetSubsystem)
mat=ue.MaterialEditingLibrary
tools=ue.AssetToolsHelpers.get_asset_tools()
def require(value, message):
    if not value:
        raise RuntimeError(message)
    return value


def save(asset):
    require(assets.save_loaded_asset(asset, only_if_is_dirty=False), asset.get_path_name())
    return asset


def create(folder, name, cls, factory):
    path = folder+"/"+name
    if assets.does_asset_exist(path):
        return require(assets.load_asset(path), path), False
    return require(tools.create_asset(name, folder, cls, factory), path), True


def node(owner, cls, x, y):
    return require(mat.create_material_expression(owner, cls, x, y), str(cls))


def scalar(owner, name, value, group, x, y):
    item = node(owner, ue.MaterialExpressionScalarParameter, x, y)
    item.set_editor_properties({"parameter_name":name,"default_value":value,"group":group})
    return item


def vector(owner, name, value, group, x, y):
    item = node(owner,ue.MaterialExpressionVectorParameter,x,y)
    item.set_editor_properties({"parameter_name":name,"default_value":ue.LinearColor(*value,1),"group":group})
    return item


def wire(source,target,pin,output=""):
    require(mat.connect_material_expressions(source,output,target,pin), f"Connect {output} -> {pin}")



def custom(owner,description,code,inputs,x,y):
    item=node(owner,ue.MaterialExpressionCustom,x,y)
    custom_inputs=[]
    for name,source,output in inputs:
        entry=ue.CustomInput()
        entry.set_editor_property("input_name",name)
        custom_inputs.append(entry)
    item.set_editor_properties({"description":description,"code":code,
                                "output_type":ue.CustomMaterialOutputType.CMOT_FLOAT3,"inputs":custom_inputs})
    for name,source,output in inputs:
        wire(source,item,name,output)
    return item
from math import cos,sin,pi
# Rounded and faceted sweeps use local X as the long axis. Cross-sections are authored by hand.
folder=root+'/Strokes'
meshdir=source/'Strokes'
meshdir.mkdir(exist_ok=True)
def sculpt(name,paths,sides,radial=False):
    path=folder+'/SM_'+name
    if not assets.does_asset_exist(path):
        verts=[]; faces=[]
        for sweep in paths:
            start=len(verts)+1
            for i,(x,y,z,w,h) in enumerate(sweep):
                for j in range(sides):
                    a=2*pi*j/sides
                    v=(x,y+w*cos(a),z+h*sin(a))
                    if radial:v=((y+w*cos(a))*cos(x),(y+w*cos(a))*sin(x),z+h*sin(a))
                    verts.append(v)
                    if i:
                        b=start+i*sides
                        l=b+j;r=b+(j+1)%sides
                        faces.extend([(l-sides,r-sides,l),(l,r-sides,r)])
            for j in range(1,sides-1):
                k=len(verts)-sides+1
                faces.extend([(start,start+j+1,start+j),(k,k+j,k+j+1)])
        obj=meshdir/('SM_'+name+'.obj')
        if not obj.exists():
            obj.write_text('o '+name+'\n'+''.join('v %.6f %.6f %.6f\n'%v for v in verts)+'vt 0 0\nvt 1 0\nvt 0 1\ns off\n'+''.join('f %d/1 %d/2 %d/3\n'%v for v in faces))
        t=ue.AssetImportTask()
        ui=ue.FbxImportUI()
        ui.set_editor_properties(dict(automated_import_should_detect_type=False,import_as_skeletal=False,import_mesh=True,import_materials=False,import_textures=False,mesh_type_to_import=ue.FBXImportType.FBXIT_STATIC_MESH))
        t.set_editor_properties(dict(filename=str(obj),destination_path=folder,destination_name='SM_'+name,automated=True,save=True,options=ui))
        tools.import_asset_tasks([t])
    mesh=require(assets.load_asset(path),name)
    ue.log('PROFILE '+name+' '+str(mesh.get_bounds().box_extent))
    return mesh
arc=sculpt('SwordWind',[[(t*4.8,49,3*t,max(.14,4*sin(pi*t)**1.2),max(.1,1.4*sin(pi*t))) for t in (i/48 for i in range(49))]],5,True)
loop=sculpt('BrushRing',[[(t*2*pi,49,0,1.15+.45*sin(6*pi*t),.85) for t in (i/64 for i in range(65))]],6,True)
fork=sculpt('ThunderFork',[
 [(-50,0,0,.12,.12),(-32,2,5,1,1.6),(-25,1,-1,.7,1),(-13,0,-9,1.8,2.1),(-4,-1,4,1,1.3),(6,0,7,1.8,2.4),(14,2,-4,1.1,1.7),(33,0,2,1,1.4),(50,0,0,.15,.25)],
 [(-13,0,-9,1,1),(-4,0,-13,.6,.7),(4,2,-11,.5,.45),(22,4,-19,.1,.1)],
 [(6,0,7,.7,1),(12,2,16,.6,.6),(25,3,14,.3,.55),(31,3,20,.1,.1)]],4)
spear=sculpt('SplitLance',[
 [(-48,0,0,.2,.2),(-26,0,0,6,9),(-15,0,0,8,8),(50,0,0,.12,.12)],
 [(-41,2,19,.1,.1),(-20,0,8,3,4),(-3,0,3,.1,.1)],
 [(-31,1,-15,.1,.1),(-16,0,-7,3,4),(14,0,0,.1,.1)]],5)
ice=sculpt('Glacier',[
 [(-50,0,0,16,19),(-22,0,0,17,20),(29,3,1,11,14),(50,4,5,.4,.3)],
 [(-50,0,12,8,9),(-15,0,20,9,10),(14,1,28,.3,.2)],
 [(-50,-3,-11,9,10),(-7,0,-18,8,8),(27,3,-26,.1,.1)]],5)
fire=sculpt('FireTongue',[
 [(-48,0,0,7,8),(-31,0,1,12,18),(-15,0,-3,10,15),(7,0,-6,6,10),(25,0,5,4,6),(36,0,7,2,3),(50,0,1,.2,.2)],
 [(-36,0,5,4,8),(-12,0,16,6,8),(2,0,14,3,5),(23,1,23,.1,.1)],
 [(-27,0,-6,4,7),(-10,0,-18,4,5),(8,0,-22,.1,.1)]],7)
sphere=assets.load_asset('/Engine/BasicShapes/Sphere')
plane=assets.load_asset('/Engine/BasicShapes/Plane')
rock=assets.load_asset('/Game/CobaltVFXStarter/Meshes/SM_CVX_Rock')
gem=assets.load_asset('/Game/Art/AnimeInk/Meshes/SM_PrismShard')
def master(ground):
    m,new=create(folder,'M_SealFloor' if ground else 'M_CutFacet',ue.Material,ue.MaterialFactoryNew())
    if not new:return m
    m.set_editor_properties(dict(shading_model=ue.MaterialShadingModel.MSM_UNLIT,two_sided=True))
    args=[]
    if ground:
        m.set_editor_property('blend_mode',ue.BlendMode.BLEND_TRANSLUCENT)
        args=[('UV',node(m,ue.MaterialExpressionTextureCoordinate,-900,-400),''),('Clock',node(m,ue.MaterialExpressionTime,-900,-570),'')]
    else:
        args=[('N',node(m,ue.MaterialExpressionPixelNormalWS,-900,-400),''),('Eye',node(m,ue.MaterialExpressionCameraVectorWS,-900,-600),'')]
    defaults=dict(Ink=(.007,.006,.025),Shade=(.02,.045,.24),Hue=(.02,.47,1),Glint=(.74,1,1),Gain=1.2)
    defaults.update(dict(Opacity=.86,Flow=1.,Pattern=0.,Lane=.16) if ground else dict(Border=.16,Cut=.08,High=.68))
    for j,(key,val) in enumerate(defaults.items()):
        args.append((key,(vector if isinstance(val,tuple) else scalar)(m,key,val,'Colour and cut',-900,190*j),''))
    if ground:
        fx=custom(m,'Living ground ink',"""
float2 p=UV*2-1;
float r=length(p), a=atan2(p.y,p.x+.000001), t=Clock*Flow;
float scallop=sin(a*9+t)*sin(a*17-t*.6);
float dist=abs(r-.968);
float edge=1-smoothstep(.008,.016,dist);
float spoke=abs(frac(a*1.909859+.5)-.5);
float glyph=step(spoke,.028)*step(.865,r)*step(r,.989);
float ink=0;
float wash=.07;
if(Pattern<.5){
    float crack=abs(frac(a*1.11408+.10*sin(17*r+3*a)+.06*sin(47*r)+.5)-.5);
    ink=max(1-smoothstep(.012,.043,crack),step(.75+.09*scallop+.09*sin(a*7-t*3),r)*.7);
    wash=.36;
}else if(Pattern<1.5){
    float needle=abs(frac(a*.95493+.5)-.5);
    float branch=abs(frac((r-needle)*5.5)-.5);
    ink=max(1-smoothstep(.007,.02,needle),step(needle,.16)*step(branch,.05))*(1-smoothstep(.74,.94,r));
    ink=max(ink,.67*step(.69+.18*abs(sin(a*15)),r));
    wash=.26;
}else if(Pattern<2.5){
    float d=min(abs(p.x),abs(p.y));
    ink=max(step(d,Lane)*(.37+.32*step(.68,sin(36*r-7*t))),1-smoothstep(.006,.016,abs(d-Lane)));
    ink=max(ink,1-smoothstep(.005,.014,abs(d-.021*sin(r*37+t)*cos(r*17-5*t))));
}else if(Pattern<3.5){
    ink=step(.955,cos(a*3+r*12+t*5))*smoothstep(.08,.55,r);
    wash=.27*(1-r);
}else{
    ink=step(.82,sin(a*11+3*r+1.5*t))*step(.78+.14*scallop,r);
}
float f=max(max(glyph,edge),ink);
float3 c=lerp(Shade.rgb,Hue.rgb,smoothstep(.05,.45,f));
c=lerp(c,Glint.rgb,smoothstep(.88,1.,f)*(.6+.32*sin(a*4+3*t)));
c=lerp(c,Ink.rgb,step(.985,r));
return float4(c*Gain,Opacity*max(max(f,wash),step(.985,r)*.85)*(1-smoothstep(.993,1.,r)));
""",args,-360,0)
        fx.set_editor_property('output_type',ue.CustomMaterialOutputType.CMOT_FLOAT4)
        for rgb,prop in [(True,ue.MaterialProperty.MP_EMISSIVE_COLOR),(False,ue.MaterialProperty.MP_OPACITY)]:
            mask=node(m,ue.MaterialExpressionComponentMask,-130,0 if rgb else 220)
            mask.set_editor_properties(dict(r=rgb,g=rgb,b=rgb,a=not rgb))
            wire(fx,mask,'')
            require(mat.connect_material_property(mask,'',prop),'ground')
    else:
        fx=custom(m,'Ink shadow and cut light',"""
float s=dot(N,normalize(float3(-.44,-.49,.78)));
float f=abs(dot(N,Eye));
float3 v=lerp(Shade.rgb,Hue.rgb,smoothstep(Cut-.018,Cut+.018,s));
v=lerp(v,Glint.rgb,smoothstep(High-.02,High+.02,s));
v=lerp(v,Glint.rgb,.65*step(.94,abs(dot(N,normalize(Eye+float3(-.45,.35,.07))))));
return lerp(Ink.rgb,v*Gain,smoothstep(Border,Border+.03,f));
""",args,-360,0)
        require(mat.connect_material_property(fx,'',ue.MaterialProperty.MP_EMISSIVE_COLOR),'facet')
    mat.recompile_material(m)
    return save(m)
solid=master(False)
ground=master(True)
# Shadow, body, light, gain, edge width
colors={
 'Volt':((.018,.17,.48),(.02,.75,1),(.81,1,1),2.,.045),
 'Spark':((.68,.24,.015),(1,.74,.1),(1,.97,.64),2.45,.045),
 'Void':((.009,.004,.027),(.104,.012,.29),(.56,.08,1),.86,.24),
 'Iris':((.145,.016,.52),(.69,.11,1),(1,.65,1),1.65,.1),
 'Cinder':((.032,.008,.024),(.25,.028,.021),(.97,.105,.006),1.,.18),
 'Pyre':((.54,.013,.003),(1,.17,.008),(1,.77,.12),1.85,.11),
 'Rime':((.012,.059,.18),(.055,.46,.79),(.68,1,1),1.25,.17),
 'Pale':((.095,.39,.71),(.46,.91,1),(.99,1,1),1.52,.07),
 'Haze':((.085,.16,.33),(.38,.66,.72),(.94,.92,.74),1.,.075)}
collection=assets.load_asset(root+'/DA_SpellArtwork')
spells=list(collection.get_editor_property('spells'))
edits={}
def paint(color,pattern):
    name='MI_'+str(num).zfill(2)+'_'+color+('Ground' if pattern!=None else '')
    mi,new=create(folder+'/'+str(num).zfill(2),name,ue.MaterialInstanceConstant,ue.MaterialInstanceConstantFactoryNew())
    if new:
        mat.set_material_instance_parent(mi,ground if pattern!=None else solid)
        shade,hue,glint,gain,border=colors[color]
        for key,c in zip(['Shade','Hue','Glint'],[shade,hue,glint]):
            mat.set_material_instance_vector_parameter_value(mi,key,ue.LinearColor(*c,1))
        mat.set_material_instance_scalar_parameter_value(mi,'Gain',gain)
        if pattern==None:mat.set_material_instance_scalar_parameter_value(mi,'Border',border)
        else:
            mat.set_material_instance_scalar_parameter_value(mi,'Pattern',float(pattern))
            if num==22:mat.set_material_instance_scalar_parameter_value(mi,'Lane',95./440.)
        mat.update_material_instance(mi)
        save(mi)
    return mi
def spell(n,travel=True,burst=True,scale=None):
    global num,parts
    num=n
    parts=[]
    edits[n]=(parts,travel,burst,scale)
def stroke(label,mesh,color,size,life,origin=(0,0,0),end=None,at='BODY',copies=1,tilt=(0,0,0),spin=(0,0,0),turn=0,bearing=0,sweep=360,delay=0,step=0,attack=.035,fall=.12,pulse=0,finish=(1,1,1),pattern=None,match=False):
    def rot(v):return ue.Rotator(pitch=v[0],yaw=v[1],roll=v[2])
    s=ue.SpellStroke()
    s.set_editor_properties(dict(label=label,moment=getattr(ue.InkMoment,at),mesh=mesh,surface=paint(color,pattern),size=ue.Vector(*size),seconds=life,**{'from':ue.Vector(*origin)},to=ue.Vector(*(end or origin)),copies=copies,tilt=rot(tilt),spin=rot(spin),revolution=turn,bearing=bearing,sweep=sweep,delay=delay,stagger=step,rise=attack,fall=fall,pulse=pulse,end_scale=ue.Vector(*finish),match_radius=match))
    parts.append(s)
def floor(color,pattern,life,at='BODY',**kw):
    stroke('Boundary and interior',plane,color,(2,2,1),life,(0,0,.008),at=at,match=True,pattern=pattern,**kw)
def burst(*a,**kw):stroke(*a,at='BURST',**kw)
def ride(*a,**kw):stroke(*a,at='MOTION',**kw)
def spokes(mesh,color,length,width,range_,count,life,z=0,pitch=20,**kw):
    burst('Radial '+color,mesh,color,(length,width,width),life,(18,0,z),(range_,0,z+.42*range_),copies=count,tilt=(pitch,0,0),**kw)

# Existing Niagara carries the secondary motion. Meshes accent the leading edge and contact.
spell(1,scale=.085)
stroke('Leader',gem,'Volt',(100,19,21),2,attack=.008)
stroke('Single fork',fork,'Volt',(169,24,50),2,(-53,0,0),spin=(0,0,310),attack=.009)
spokes(fork,'Volt',80,15,95,4,.22)
spell(2,scale=.21)
stroke('Hand to contact',fork,'Volt',(1,36,110),.28,at='BEAM',attack=.01,fall=.15)
stroke('Return stroke',fork,'Volt',(1,17,69),.18,at='BEAM',delay=.074,tilt=(0,0,85))
spokes(fork,'Volt',127,39,136,5,.32)
spell(3,scale=.23)
ride('Induction arcs',fork,'Volt',(81,8,25),6,(49,0,27),copies=3,tilt=(48,0,0),turn=199,pulse=3)
burst('Upward spark',gem,'Volt',(55,8,8),.42,(59,0,-63),(39,0,96),copies=7,tilt=(93,0,0),step=.018)
spell(4,scale=.23)
for side in [-1,1]:
    ride('Propulsion wake',fork,'Volt',(261,12,34),.23,(-59,42*side,0),(-126,42*side,0),attack=.01,fall=.071)
burst('Broken slipstream',arc,'Volt',(127,139,12),.29,tilt=(90,0,0),finish=(1.6,1.6,.2))
spell(5,scale=.39)
burst('Outward force',loop,'Iris',(148,148,16),.46,(0,0,-28),(0,0,-65),finish=(6.35,6.35,.3))
burst('Swept stones',rock,'Void',( 30,21,24),.45,( 50,0,- 70),(439,0,- 14),copies= 9,spin=(362,0,94))
spell(6,scale=.36)
burst('Tightening orbit',arc,'Iris',(541,541,22),.56,(0,0,84),tilt=(12,0,0),spin=(0,-472,0),finish=(.13,.13,.24))
burst('Infall',rock,'Void',(43,24,32),.49,(345,0, 20),(12,0,102),copies=8,turn=184,spin=(312,42,66))
spell(7,scale=.32)
burst('Lift',loop,'Iris',(110,110,15),.36,(0,0,-76),finish=(3,3,.3))
ride('Rising wind',arc,'Iris',(140,140,11),1.2,(0,0,-68),(0,0,-48),tilt=(16,0,0),spin=(0,306,0))
burst('Lifted gravel',rock,'Void',( 19,16,22),.61,(90,0,-69),(144,0,98),copies=7,spin=(177,259,0))
spell(8,scale=.38)
ride('Ram pressure',arc,'Iris',(183,203,27),.39,(108,0,0),tilt=(90,0,0),spin=(0,0,430))
spokes(rock,'Void',62,45,172, 8,.49,spin=(337,56,0))
burst('Shock front',loop,'Iris',(102,102, 18),.34,finish=(3.95,3.95,.24))
spell(9,scale=.48)
stroke('Sun coal',sphere,'Pyre',(78, 70, 70),3,attack=.018)
stroke('Backdraft',fire,'Pyre',(151, 50, 70),3,(-57,0,0),tilt=(0,180,0),spin=(0,0,273))
spokes(fire,'Pyre',85,38,156,5,.36)
spell(10,scale=.49)
floor('Pyre',0,.88,'BURST')
burst('Jet',fire,'Pyre',(361,119,136),.61,(67,0,77),(119,0,237),tilt=(76,0,0),attack=.095,copies=3,step=.049)
spokes(rock,'Cinder',63,48,229,7,.78,z=81,pitch=63,spin=(299,83,0))
spell(11,scale=.21)
for i in range(-3,4):
    stroke('Wave crest '+str(i),fire,'Pyre' if i!=0 else 'Spark',(169-19*abs(i),52,68),.72,(-6*i*i,i*45,0),tilt=(115,0,9*i),pulse=2+.33*i)
spell(12,scale=.59)
floor('Pyre',0,4)
stroke('Fire perimeter',fire,'Pyre',(108, 50, 60),4,(307,0,41),copies=11,tilt=(99,0,0),turn=9,pulse=1.19,step=.013)
stroke('Burning rubble',rock,'Cinder',(43,64,39),4,(224,0,9),copies=7)
spell(13,scale=.26)
stroke('Ice spear',spear,'Pale',(228,34,44),3,spin=(0,0,203),attack=.012)
stroke('Barb',gem,'Rime',(102,18,26),3,(-61,0,0),tilt=(13,0,0),spin=(0,0,203))
spokes(gem,'Pale',62,16,157,9,.33,spin=(247,0,0))
spell(14,scale=.43)
burst('Freezing front',loop,'Pale',(192,192,14),.43,(0,0,-72),finish=(4.58,4.58,.3))
burst('Radial teeth',ice,'Rime',(142,43,62),.62,(51,0,- 60),(368,0,-31),tilt=(44,0,0),copies=12,step=.007,fall=.23)
spell(15,scale=.32)
stroke('Advance',plane,'Rime',(135,135,1),1.7,(0,0,3),finish=(5.55,5.55,1),pattern=1,fall=.04)
floor('Rime',1,1.74,delay=1.66)
stroke('Growing teeth',ice,'Pale',(67,28, 40),1.7,( 60,0,18),(342,0,23),copies=10,tilt=(48,0,0),fall=.05)
stroke('Sealed rim',ice,'Rime',(89,41, 50),1.74,(342,0,31),copies=10,tilt=(57,0,0),delay=1.66)
spell(16,scale=.56)
stroke('Stress line',spear,'Pale',(1,10,18),.19,at='BEAM',attack=.01)
burst('Fracture',gem,'Rime',(91,34, 40),.48,(4,0,4),(208,0, 90),copies=9,spin=(331,140,0))
spokes(gem,'Pale', 50,14,247,10,.36,bearing= 14,pitch= 70)

spell(17,scale=.21)
ride('Lower current',arc,'Iris',(149,149,11),3.5,(0,0,-61),spin=(0,211,0),tilt=(12,0,0),pulse=1.6)
ride('Electrified edges',fork,'Volt',(86,13,29),3.5,(59,0,-58),copies=3,turn=246,tilt=(5,88,0),pulse=2.)
burst('Pressure',loop,'Iris',(115,115,16),.38,(0,0,- 70),finish=(3.,3.,.3))
spell(18,scale=.44)
ride('Descent trace',fork,'Volt',(276,33,48),.42,(0,0,144),tilt=(90,0,0),spin=(0,0,315),delay=.29)
burst('Ground strike',fork,'Volt',(241,22,51),.44,(90,0,-73),(185,0,-73),copies= 7,tilt=(0,0,90))
burst('Compression ring',loop,'Iris',(132,132,25),.46,(0,0,- 70),finish=(4.9,4.9,.5))
spokes(rock,'Void',64,38,239,6,.61,z=-26,spin=(336,0,52))
spell(19,scale=.37)
stroke('Lightning lance',spear,'Volt',(314, 20,35),2,(-79,0,0),spin=(0,0,443),attack=.008)
stroke('Plasma sheath',fire,'Pyre',(182, 30,53),2,(-95,0,0),tilt=(0,180,0),spin=(0,0,499))
stroke('Outer arc',fork,'Volt',(247,33,84),2,(-61,0,0),spin=(0,0,-476))
spokes(fork,'Volt',144,31,205,5,.31)
spell(20,scale=.54)
stroke('Solar compression',sphere,'Spark',(219,219,219),.42,(0,0,124),finish=(.19,.19,.19))
stroke('Photosphere',arc,'Pyre',(453,453,36),.42,(0,0,131),tilt=(32,0,0),spin=(0,681,0),finish=(.27,.27,.49))
stroke('Surface discharge',fork,'Volt',(214,32,72),.42,(99,0,128),( 20,0,129),copies=4,turn=259,tilt=(0,90,0))
burst('Solar edge',loop,'Spark',(272,272, 30),.54,(0,0, 20),finish=(4.58,4.58,.23))
spokes(fork,'Volt',352,86,382,8,.55,step=.011)
spell(21,scale=.34)
stroke('Hail core',ice,'Rime',(117,61,74),3,spin=(0,0,320))
stroke('Charge',fork,'Volt',(156,26,113),3,spin=(0,0,-390))
spokes(fork,'Volt',180,31,190,5,.39)
spokes(ice,'Pale',84, 30,223, 7,.51,bearing=26,spin=(369,42,0))
spell(22,scale=.35)
floor('Volt',2,4)
stroke('Terminals',ice,'Rime',(134, 60, 70),4,(406,0,51),copies=4,tilt=(87,0,0))
stroke('Conduction',fork,'Pale',(423,16,44),4,(202,0,17),copies=4,tilt=(0,0,90),pulse=2)
stroke('Pulse node',gem,'Volt',(92,45,45),4,(0,0,46),tilt=(90,0,0),spin=(0,0,91),pulse=2)
spell(23)
spokes(rock,'Cinder',83, 50,296,9,.64,z= 40,spin=(259,77,102))
burst('Crater',loop,'Pyre',(216,216,21),.42,(0,0,14),finish=(4.1,4.1,.22))
spell(24,scale=.38)
ride('Comet tail',fire,'Pyre',(279, 90,127),.49,(-136,0,7),tilt=(0,180,0),spin=(0,0,223))
ride('Shear',arc,'Iris',(190,201, 17),.49,(48,0,0),tilt=(90,0,0),spin=(0,0,441))
stroke('Wake',arc,'Pyre',(170,113,8),.32,(0,0,- 70),at='TRAIL',finish=(1.35,1.5,.32))
spell(25,scale=.13)
stroke('Guard blade',spear,'Pale',(129, 30, 40),8,tilt=(78,0,0),spin=(0,0,116),at='ORBIT')
stroke('Gyroscope',loop,'Iris',(89,89, 7),8,tilt=(31,0,0),spin=(0,183,0),at='ORBIT')
stroke('Released blade',spear,'Rime',(174,25,41),3,spin=(0,0,409))
spokes(gem,'Iris',58,18,110,5,.29)
spell(26,scale=.41)
stroke('Rampart',ice,'Rime',(277,45,173),3,(230,0,129),tilt=(90,0,90),copies=8,attack=.165,fall=.21)
stroke('Binding',loop,'Iris',(474,474,12),3,(0,0,212),attack=.17,pulse=1.38)
floor('Pale',1,3)
stroke('Thaw',gem,'Pale',( 60, 19, 20),.33,(228,0, 90),(266,0,45),copies=12,delay=2.67,spin=(322,42,0))
spell(27,scale=.47)
for side,color in [(1,'Rime'),(-1,'Pyre')]:
    stroke('Temperature front',arc,color,(277,213,24),.36,(0,side*114, 70),(0,0, 60),tilt=(side*43,0,0),spin=(0,side*417,0))
spokes(ice,'Pale',128,49,208,6,.53,spin=(170,0,0))
spokes(fire,'Pyre',158, 60,177,6,.43,bearing= 30,pitch=59)
spell(28,scale=.51)
floor('Pyre',4,4)
stroke('Cool boundary',arc,'Haze',(864,864,11),4,(0,0,16),spin=(0, 40,0))
stroke('Heat edge',arc,'Pyre',(824,827, 7),4,(0,0,9),spin=(0,-57,0))
require(len(edits)==28,'Spell count')
for n,(parts,travel,burst_on,scale) in edits.items():
    entry=spells[n-1]
    require(int(entry.get_editor_property('spell').value)==n-1,'Spell order')
    if entry.get_editor_property('strokes'):continue
    entry.set_editor_properties(dict(use_strokes=True,show_travel=travel,show_burst=burst_on,strokes=parts))
    if scale!=None:entry.set_editor_property('travel_scale' if entry.get_editor_property('travel') else 'burst_scale',scale)
collection.set_editor_property('spells',spells)
save(collection)
ue.log('STROKES_COMPLETE')
