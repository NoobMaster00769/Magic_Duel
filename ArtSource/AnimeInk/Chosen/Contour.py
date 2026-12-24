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
folder=root+'/Strokes/'
m=assets.load_asset(folder+'M_CutFacet')
if assets.get_metadata_tag(m,'ContourPass'):raise RuntimeError('Edit Curl in the numbered instances')
inputs=[('Pos',node(m,ue.MaterialExpressionWorldPosition,-1180,1020),''),
        ('Centre',node(m,ue.MaterialExpressionObjectPositionWS,-1180,1240),''),
        ('Clock',node(m,ue.MaterialExpressionTime,-1180,1420),''),
        ('Curl',scalar(m,'Curl',0,'Contour motion',-1180,1580),''),
        ('Tempo',scalar(m,'Tempo',1,'Contour motion',-1180,1770),'')]
offset=custom(m,'Break the sweep into drifting crests',"""
float3 q=Pos.xyz-Centre.xyz;
float3 d=q*rsqrt(25+dot(q,q));
float t=Clock*Tempo;
float bend=sin(dot(q,float3(.045,.022,.018))+t*5.6);
float curl=sin(dot(q,float3(-.013,.068,.035))-t*8.1);
float ripple=sin(dot(q,float3(.091,.057,.026))+2.4*bend+t*4);
float3 wave=d*(.51*bend+.46*curl+.19*ripple);
wave.z+=.45*bend-.24*curl;
return wave*Curl;
""",inputs,-554,1100)
require(mat.connect_material_property(offset,'',ue.MaterialProperty.MP_WORLD_POSITION_OFFSET),'Connect contour')
mat.recompile_material(m)
assets.set_metadata_tag(m,'ContourPass','1')
save(m)
for i,name,a,speed in [(5,'Iris',17,1.4),(6,'Iris',16,1.6),(7,'Iris',11,1.2),(8,'Iris',10,1.7),(17,'Iris',12,1.9),(17,'Volt',5,2.2),(18,'Iris',13,1.35),(24,'Iris',11,2.5),(24,'Pyre',7,2.1),(25,'Iris',4,.95),(26,'Iris',6,.7),(9,'Pyre',3,1.8),(11,'Pyre',5,1.4),(12,'Pyre',5,1.2)]:
    mi=assets.load_asset(folder+'%02d/MI_%02d_%s'%(i,i,name))
    if not mi:raise RuntimeError(name)
    for k,v in [('Curl',a),('Tempo',speed)]:mat.set_material_instance_scalar_parameter_value(mi,k,v)
    mat.update_material_instance(mi)
    save(mi)
art=assets.load_asset(root+'/DA_SpellArtwork')
slots=list(art.get_editor_property('spells'))
layers=list(slots[23].get_editor_property('strokes'))
for layer in layers:
    label=layer.get_editor_property('label')
    if label=='Comet tail':
        layer.set_editor_properties({'from':ue.Vector(-54,0,-5),'to':ue.Vector(-88,0,7),'size':ue.Vector(177,40,46),'velocity_lag':0.0,'fall':.125})
    if label.startswith('Split fire'):
        p=layer.get_editor_property('to')
        layer.set_editor_properties({'to':ue.Vector(-110,p.y,p.z),'velocity_lag':0.0})
slots[23].set_editor_property('strokes',layers)
art.set_editor_property('spells',slots)
save(art)
ue.log('CONTOUR_DONE')
