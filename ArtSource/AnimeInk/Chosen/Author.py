"""Offline UE 5.8 authoring. Only creates new assets below Chosen, never modifies the source packs."""
import unreal as ue
import json,pathlib
source=pathlib.Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))/'ArtSource/AnimeInk/Chosen'
rows=json.loads((source/'Selections.json').read_text())
root='/Game/VFX/Chosen'
assets=ue.get_editor_subsystem(ue.EditorAssetSubsystem)
mat=ue.MaterialEditingLibrary
tools=ue.AssetToolsHelpers.get_asset_tools()
def slots(obj,refs):return ue.InkRendererTools.ink_slots(obj,refs)
def require(value, message):
    if not value:
        raise RuntimeError(message)
    return value


def enum_value(enum, name):
    # Unreal Python converts C++ enum names to upper snake case.
    normalized = name.replace("_", "").lower()
    for key in dir(enum):
        if key.replace("_", "").lower() == normalized:
            return getattr(enum, key)
    raise RuntimeError(f"{name} not in {enum}: {dir(enum)}")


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



def duplicate(src,dest):
    if assets.does_asset_exist(dest):return assets.load_asset(dest),False
    return require(assets.duplicate_asset(src.get_path_name().split('.')[0],dest),dest),True

# Linear colour. First pigment, second pigment, lit paper.
palette={
 1:((.014,.15,.55),(.04,.82,1),(.92,1,1)),
 2:((.095,.007,.24),(.47,.05,1),(.84,.48,1)),
 4:((.43,.013,.004),(1,.155,.012),(1,.78,.34)),
 8:((.025,.21,.36),(.20,.76,.88),(.88,1,1)),
 3:((.089,.006,.34),(.21,.26,1),(.61,.92,1)),
 5:((.42,.014,.074),(.99,.28,.035),(1,.92,.54)),
 9:((.02,.09,.38),(.055,.54,.95),(.84,1,1)),
 6:((.17,.016,.29),(.94,.084,.055),(1,.62,.31)),
 10:((.11,.028,.31),(.27,.28,.97),(.71,1,1)),
 12:((.026,.19,.31),(.97,.19,.034),(1,.88,.61))}
def paint(m):
    props=ue.MaterialProperty
    def param(k,v,x,y):
        e=scalar if isinstance(v,(int,float)) else vector
        return (k,e(m,'Print '+k,v,'01 Ink and pigment',x,y),'')
    def feed(p):
        return mat.get_material_property_input_node(m,p),mat.get_material_property_input_node_output_name(m,p)
    alpha,ao=feed(props.MP_OPACITY)
    painted=False
    for prop in [props.MP_EMISSIVE_COLOR,props.MP_BASE_COLOR]:
        old,out=feed(prop)
        if not old:continue
        x,y=mat.get_material_expression_node_position(old)
        args=[('OriginalRGB',old,out)]
        controls=dict(Ink=(.006,.003,.018),Shade=palette[1][0],Pigment=palette[1][1],Paper=palette[1][2],Cut=.36,Highlight=.78,Edge=.045,Exposure=1.0,Peak=2.8,Blend=.94)
        for i,(k,v) in enumerate(controls.items()):
            args.append(param(k,v,x+310,y+220+i*170))
        fx=custom(m,'Woodblock | pigment, cut edge and paper light',(source/'Pigment.ush').read_text(),args,x+720,y)
        require(mat.connect_material_property(fx,'',prop),'RGB output')
        painted=True
    if alpha:
        x,y=mat.get_material_expression_node_position(alpha)
        args=[('Coverage',alpha,ao),param('EdgeWeight',.37,x+300,y+250)]
        fx=custom(m,'Preserve fades and sharpen brush silhouette',"""
float a=saturate(Coverage);
float cut=.22*smoothstep(.05,.13,a)+.43*smoothstep(.27,.36,a)+.35*smoothstep(.65,.78,a);
return lerp(a,cut,saturate(EdgeWeight));""",args,x+720,y)
        fx.set_editor_property('output_type',ue.CustomMaterialOutputType.CMOT_FLOAT1)
        require(mat.connect_material_property(fx,'',props.MP_OPACITY),'opacity')
    require(painted or alpha,'No paintable output '+m.get_name())
    mat.recompile_material(m)
    save(m)

def undercoat(src):
    obj,new=duplicate(src,root+'/Base/'+src.get_name())
    if new or not assets.get_metadata_tag(obj,'PrintReady'):
        if isinstance(src,ue.MaterialInstanceConstant):
            mat.set_material_instance_parent(obj,undercoat(src.get_editor_property('parent')))
            mat.update_material_instance(obj)
            save(obj)
        else:paint(obj)
        assets.set_metadata_tag(obj,'PrintReady','yes')
        save(obj)
    return obj
def tint(src,group,mask):
    path=root+'/'+group+'/MI_'+src.get_name()
    if assets.does_asset_exist(path):return assets.load_asset(path)
    parent=undercoat(src)
    mi,_=create(root+'/'+group,'MI_'+src.get_name(),ue.MaterialInstanceConstant,ue.MaterialInstanceConstantFactoryNew())
    mat.set_material_instance_parent(mi,parent)
    for key,c in zip(['Shade','Pigment','Paper'],palette[mask]):
        mat.set_material_instance_vector_parameter_value(mi,'Print '+key,ue.LinearColor(*c,1))
    if mask==2:mat.set_material_instance_scalar_parameter_value(mi,'Print Blend',1.)
    mat.update_material_instance(mi)
    return save(mi)

def system(src,group,name,mask):
    obj,new=duplicate(src,root+'/'+group+'/'+name)
    if new or not assets.get_metadata_tag(obj,'PrintReady'):
        refs=slots(obj,{})
        require(refs,src.get_name())
        swaps={m.get_path_name():tint(m,group+("/Second" if name.endswith("_Second") else ""),mask) for m in refs}
        slots(obj,swaps)
        for m in slots(obj,{}):require(m.get_path_name().startswith(root+'/'),m.get_path_name())
        assets.set_metadata_tag(obj,'PrintReady','yes')
        save(obj)
    ue.log('PRINT_OK '+obj.get_path_name())
    return obj
def name_for(row):
    return str(row['id']).zfill(2)+'_'+row['name'].replace(' ','').replace('+','')
for row in rows:
    tag=name_for(row)
    for j,path in enumerate(row['sources']):
        mask=row['mask'] if row['id']<=32 else sorted(b for b in (1,2,4,8) if row['mask']&b)[j]
        suffix='' if j==0 else '_Second'
        system(assets.load_asset(path),tag,'NS_'+tag+suffix,mask)
ue.log('PICKS_COMPLETE')

# Maps animation sockets to their original release profiles. Each technique gets its own art overrides.
profiles=["Storm/ArcBolt/DA_RK_ArcBolt","Storm/Thunderline/DA_RK_Thunderline","Storm/StaticField/DA_RK_StaticField","Storm/ArcBolt/DA_RK_ArcBolt","Gravity/RepulseWave/DA_RK_RepulseWave","Gravity/SingularitySeed/DA_RK_SingularitySeed","Gravity/Orbit/DA_RK_Orbit","Gravity/EventHorizon/DA_RK_EventHorizon","Echo/PulseRing/DA_RK_PulseRing","Echo/Crescendo/DA_RK_Crescendo","Echo/Disrupt/DA_RK_Disrupt","Echo/PulseRing/DA_RK_PulseRing","Prism/ShardVolley/DA_RK_ShardVolley","Prism/CathedralOfLight/DA_RK_CathedralOfLight","Prism/Lattice/DA_RK_Lattice","Prism/RefractionWall/DA_RK_RefractionWall","Storm/StaticField/DA_RK_StaticField","Storm/TempestArray/DA_RK_TempestArray","Storm/Thunderline/DA_RK_Thunderline","Storm/TempestArray/DA_RK_TempestArray","Prism/ShardVolley/DA_RK_ShardVolley","Storm/StaticField/DA_RK_StaticField","Echo/Crescendo/DA_RK_Crescendo","Echo/Disrupt/DA_RK_Disrupt","Gravity/Orbit/DA_RK_Orbit","Prism/RefractionWall/DA_RK_RefractionWall","Prism/CathedralOfLight/DA_RK_CathedralOfLight","Echo/Refrain/DA_RK_Refrain"]
travel={1,9,11,12,13,15,19,22,23,25}
field={12,15,22,26,28,20,27}
def selected(row,second=False):
    tag=name_for(row)
    obj=require(assets.load_asset(root+'/'+tag+'/NS_'+tag+('_Second' if second else '')),tag)
    refs=slots(obj,{})
    require(refs and all(m.get_path_name().startswith(root+'/'+tag+'/') for m in refs),tag+' lost material bindings')
    return obj
def support(row,cue):
    i=row['id']
    tag=name_for(row)
    folder=tag+'/Support'
    srcpath='/Game/VFX/AnimeInk/Action/Rokoko/'+profiles[i-1]
    origin=require(assets.load_asset(srcpath+'Vfx'),srcpath)
    charge=assets.load_asset(srcpath+'Charge')
    if charge:
        sys=charge.get_editor_property('cast').get_editor_property('system')
        if sys:cue.set_editor_property('charge',system(sys,folder,'NS_'+tag+'_Charge',row['mask']))
    look,new=duplicate(origin,root+'/'+tag+'/DA_'+tag)
    if new or not assets.get_metadata_tag(look,'PrintReady'):
        roles=['cast']
        if i not in [4,24] and i in travel:roles.append('impact')
        if i in [2,16]:roles.append('release')
        if i in [21,24,26]:roles.append('flight')
        if i in [20,27,28]:roles.append('field')
        for k in roles:
            layer=origin.get_editor_property(k)
            src=layer.get_editor_property('system')
            if not src:continue
            obj=system(src,folder,'NS_'+tag+'_'+k.title(),row['mask'])
            # Read a separate struct on the copy before replacing its pointer.
            value=look.get_editor_property(k)
            value.set_editor_property('system',obj)
            look.set_editor_property(k,value)
        assets.set_metadata_tag(look,'PrintReady','yes')
        save(look)
    cue.set_editor_property('look',look)
    cue.set_editor_property('travel' if i in travel else 'burst',selected(row))
    if i in [3,4,5,7,14,17,24]:cue.set_editor_property('burst_offset',ue.Vector(0,0,-80))
    if i in [1,11,25]:cue.set_editor_property('travel_scale',{1:.25,11:.45,25:.32}[i])
    if i in [3,4,5,7,17,24]:cue.set_editor_property('burst_scale',.58)
    return cue

def assemble():
    factory=ue.DataAssetFactory()
    factory.set_editor_property('data_asset_class',ue.InkCollection)
    obj,new=create(root,'DA_SpellArtwork',ue.InkCollection,factory)
    if not new and assets.get_metadata_tag(obj,'PrintReady'):return
    cues=list(obj.get_editor_property('spells'))
    require(len(cues)==28,'28 slots expected')
    auras={}
    for i,row in enumerate(rows):
        if i<28:
            cues[i]=support(row,cues[i])
        else:
            aura=ue.InkAura()
            aura.set_editor_property('first',selected(row))
            if i>=32:aura.set_editor_property('second',selected(row,True))
            auras[row['mask']]=aura
    obj.set_editor_property('spells',cues)
    obj.set_editor_property('auras',auras)
    assets.set_metadata_tag(obj,'PrintReady','yes')
    save(obj)
    ue.log('COLLECTION_SAVED')
assemble()
