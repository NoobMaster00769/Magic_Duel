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
