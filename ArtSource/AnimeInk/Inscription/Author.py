"""Create editable Unreal material assets from the project's seal masks."""
import pathlib
import unreal as ue

root = "/Game/VFX/Inscription"
assets = ue.get_editor_subsystem(ue.EditorAssetSubsystem)
tools = ue.AssetToolsHelpers.get_asset_tools()
mat = ue.MaterialEditingLibrary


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


def texture(owner,name,asset,group,x,y,normal=False):
    item=node(owner,ue.MaterialExpressionTextureSampleParameter2D,x,y)
    sampler = "SAMPLERTYPE_Normal" if normal else ("SAMPLERTYPE_Color" if asset.get_editor_property("srgb") else "SAMPLERTYPE_LinearColor")
    item.set_editor_properties({"parameter_name":name,"texture":asset,"group":group,
                                "sampler_type":enum_value(ue.MaterialSamplerType,sampler)})
    return item


def multiply(owner,a,b,x,y,output_a="",output_b=""):
    item=node(owner,ue.MaterialExpressionMultiply,x,y)
    wire(a,item,"A",output_a)
    wire(b,item,"B",output_b)
    return item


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


def finish(owner):
    mat.layout_material_expressions(owner)
    mat.recompile_material(owner)
    save(owner)
    ue.log("MAGE_SEAL_MASTER "+owner.get_path_name())


def instance(folder,name,parent,scalars,vectors,textures=None):
    asset,fresh=create(folder,name,ue.MaterialInstanceConstant,ue.MaterialInstanceConstantFactoryNew())
    if fresh:
        mat.set_material_instance_parent(asset,parent)
        for key,v in scalars.items():
            mat.set_material_instance_scalar_parameter_value(asset,key,float(v))
        for key,v in vectors.items():
            mat.set_material_instance_vector_parameter_value(asset,key,ue.LinearColor(*v,1))
        for key,v in (textures or {}).items():
            mat.set_material_instance_texture_parameter_value(asset,key,v)
        mat.update_material_instance(asset)
        for key,v in scalars.items():
            actual=mat.get_material_instance_scalar_parameter_value(asset,key)
            require(abs(actual-v)<0.0001,f"{key}: expected {v}, actual {actual}")
        save(asset)
    ue.log("MAGE_SEAL_INSTANCE "+asset.get_path_name())
    return asset


src=pathlib.Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))/'ArtSource/AnimeInk/Inscription'
maps={}
for png in sorted((src/'PNG').glob('T_Seal_*.png')):
    path=root+'/Masks/'+png.stem
    if not assets.does_asset_exist(path):
        t=ue.AssetImportTask()
        t.set_editor_properties(dict(filename=str(png),destination_path=root+'/Masks',destination_name=png.stem,automated=True,save=True))
        tools.import_asset_tasks([t])
        tex=require(assets.load_asset(path),path)
        tex.set_editor_properties(dict(srgb=False,compression_settings=ue.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,address_x=ue.TextureAddress.TA_CLAMP,address_y=ue.TextureAddress.TA_CLAMP))
        save(tex)
    maps[png.stem[7:]]=require(assets.load_asset(path),path)
def base(name):
    m,fresh=create(root,name,ue.Material,ue.MaterialFactoryNew())
    if fresh:
        m.set_editor_properties(dict(shading_model=ue.MaterialShadingModel.MSM_UNLIT,blend_mode=ue.BlendMode.BLEND_TRANSLUCENT,two_sided=True))
    return m,fresh

def output(m,fx):
    fx.set_editor_property('output_type',ue.CustomMaterialOutputType.CMOT_FLOAT4)
    for rgb,prop in [(True,'MP_EMISSIVE_COLOR'),(False,'MP_OPACITY')]:
        cut=node(m,ue.MaterialExpressionComponentMask,1000,0 if rgb else 240)
        cut.set_editor_properties(dict(r=rgb,g=rgb,b=rgb,a=not rgb))
        wire(fx,cut,'')
        require(mat.connect_material_property(cut,'',enum_value(ue.MaterialProperty,prop)),prop)
    finish(m)

m,fresh=base('M_Inscription')
if fresh:
    uv=node(m,ue.MaterialExpressionTextureCoordinate,-1800,0)
    time=node(m,ue.MaterialExpressionTime,-1800,200)
    args=[('Coord',uv,''),('Clock',time,'')]
    for j,(key,tex,rate) in enumerate([('Frame','Tempest',0),('Script','Script',.43),('Heart','TempestHeart',-.8)]):
        sample=texture(m,key,maps[tex],'01 Artwork',-800,j*340)
        if rate:
            rot=custom(m,'Independent '+key+' rotation','float a=Clock*Rate*Motion; float2 p=Coord-.5; return float2(cos(a)*p.x-sin(a)*p.y,sin(a)*p.x+cos(a)*p.y)+.5;',args[:2]+[('Rate',scalar(m,key+'Speed',rate,'02 Motion',-1800,j*400),''),('Motion',scalar(m,'Motion',1,'05 Runtime',-1800,j*400+160),'')],-1300,j*400)
            rot.set_editor_property('output_type',ue.CustomMaterialOutputType.CMOT_FLOAT2)
            wire(rot,sample,'UVs')
        args.append((key+'Art',sample,'RGB'))
    for j,(key,c) in enumerate([('Radiance',(1,.24,.018)),('Filament',(1,.82,.38)),('Glass',(.006,.003,.022))]):
        args.append((key,vector(m,key,c,'03 Palette',-700,1300+j*220),''))
    for j,(key,val) in enumerate(dict(Intensity=3.5,InnerGlow=.53,OuterGlow=.48,GlassOpacity=.42,StrokeGain=1.35,ScriptGain=1,HeartGain=1,ChaseSpeed=2.3,Flare=1.2,Visibility=1,Ignition=0,Etch=1,Runes=1,Brightness=1).items()):
        args.append((key,scalar(m,key,val,'04 Light' if j<9 else '05 Runtime',-350,j*150),''))
    output(m,custom(m,'Illuminated vellum and moving caustic sparks',"""
float2 p=(Coord-.5)*2;
float r=length(p), a=atan2(p.y,p.x+.00001);
float3 bands=FrameArt+ScriptArt*ScriptGain*Runes+HeartArt*HeartGain;
float arc=pow(saturate(.5+.5*cos(a*3+Clock*ChaseSpeed-r*3)),12);
float pulse=pow(saturate(1-abs(r-(1-Ignition)) * 6),2)*Ignition;
float brush=saturate(bands.r*StrokeGain*Etch);
float haze=saturate(bands.g*InnerGlow+bands.b*OuterGlow);
float disk=GlassOpacity*(1-smoothstep(.78,.94,r));
float spark=pow(saturate(cos(19*a+Clock*1.7)),36)*pow(saturate(1-abs(r-.953-.017*sin(7*a+Clock*3))*90),2);
float light=brush*(.72+arc*Flare)+haze*.45+pulse+spark;
float opacity=saturate(disk+brush+haze*.84+spark+pulse);
float3 tint=lerp(Radiance.rgb,Filament.rgb,saturate(.54*brush+.4*arc+.35*Ignition));
float3 col=Glass.rgb+tint*Intensity*Brightness*light*(1+.48*Ignition)/max(.16,opacity);
return float4(col,opacity*saturate(Visibility));
""",args,400,0))
for name,glow,hot,rate in [('Tempest',(1,.155,.008),(1,.78,.27),.48),('Vector',(.46,.062,1),(1,.61,.94),-.36),('Pyre',(1,.032,.004),(1,.56,.08),.28),('Frost',(.065,.52,1),(.72,1,1),-.22)]:
    instance(root,'MI_Seal_'+name,m,{'ScriptSpeed':rate,'HeartSpeed':-rate*1.7},{'Radiance':glow,'Filament':hot},{'Frame':maps[name],'Heart':maps['Iris' if name=='Tempest' else name+'Heart']})
storm=assets.load_asset(root+'/MI_Seal_Tempest')
if mat.get_material_instance_texture_parameter_value(storm,'Heart')==maps['TempestHeart']:
    mat.set_material_instance_texture_parameter_value(storm,'Heart',maps['Iris'])
    mat.update_material_instance(storm)
    save(storm)
m,fresh=base('M_Confluence')
if fresh:
    uv=node(m,ue.MaterialExpressionTextureCoordinate,-1800,0)
    time=node(m,ue.MaterialExpressionTime,-1800,200)
    args=[('Coord',uv,''),('Clock',time,'')]
    for j,(key,tex,rate) in enumerate([('Frame','Tempest',0),('Script','Script',.43),('Heart','Iris',-.8),('First','Tempest',0),('Second','Vector',0)]):
        sample=texture(m,key,maps[tex],'01 Artwork',-800,j*340)
        if rate:
            rot=custom(m,'Independent '+key+' rotation','float a=Clock*Rate*Motion; float2 p=Coord-.5; return float2(cos(a)*p.x-sin(a)*p.y,sin(a)*p.x+cos(a)*p.y)+.5;',args[:2]+[('Rate',scalar(m,key+'Speed',rate,'02 Motion',-1800,j*400),''),('Motion',scalar(m,'Motion',1,'05 Runtime',-1800,j*400+160),'')],-1300,j*400)
            rot.set_editor_property('output_type',ue.CustomMaterialOutputType.CMOT_FLOAT2)
            wire(rot,sample,'UVs')
        args.append((key+'Art',sample,'RGB'))
    for j,(key,c) in enumerate([('Radiance',(1,.24,.018)),('Filament',(1,.82,.38)),('Accent',(.1,.35,1)),('Glass',(.006,.003,.022))]):
        args.append((key,vector(m,key,c,'03 Palette',-700,1300+j*220),''))
    for j,(key,val) in enumerate(dict(Intensity=3.5,InnerGlow=.53,OuterGlow=.48,GlassOpacity=.42,StrokeGain=1.35,ScriptGain=1,HeartGain=1,ChaseSpeed=2.3,Flare=1.2,Visibility=1,Ignition=0,Etch=1,Runes=1,Brightness=1,Mode=0,Merge=1,Feather=.105,Surge=.8).items()):
        args.append((key,scalar(m,key,val,'04 Light' if j<9 else '05 Runtime',-350,j*150),''))
    output(m,custom(m,'Illuminated vellum and moving caustic sparks',"""
float2 p=(Coord-.5)*2;
float r=length(p), a=atan2(p.y,p.x+.00001);
float3 bands=FrameArt+ScriptArt*ScriptGain*Runes+HeartArt*HeartGain;
float front=.64*r+.14*sin(3*a-6*r)+.16;
if(Mode>.5) front=r*.81+.08*cos(12*a)+.09;
if(Mode>1.5) front=.54*r+.21*(1-cos(6*a));
if(Mode>2.5) front=1-max(abs(p.x),abs(p.y));
if(Mode>3.5) front=abs(.48-r)*1.6+.13*(1-cos(6*a+3*r));
if(Mode>4.5) front=abs(p.y+.23*sin(p.x*5));
float w=max(.015,Feather);
float weld=smoothstep(front-w,front+w,lerp(-w,1.01+w,Merge));
float surge=4*weld*(1-weld)*Surge;
float side=smoothstep(-.22,.22,sin(a+Clock*ChaseSpeed*.26-3*r));
bands=lerp(lerp(FirstArt,SecondArt,side)+ScriptArt*Runes*ScriptGain,bands,weld);
float arc=pow(saturate(.5+.5*cos(a*3+Clock*ChaseSpeed-r*3)),12);
float pulse=pow(saturate(1-abs(r-(1-Ignition)) * 6),2)*Ignition;
float brush=saturate(bands.r*StrokeGain*Etch);
float haze=saturate(bands.g*InnerGlow+bands.b*OuterGlow);
float disk=GlassOpacity*(1-smoothstep(.78,.94,r));
float spark=pow(saturate(cos(19*a+Clock*1.7)),36)*pow(saturate(1-abs(r-.953-.017*sin(7*a+Clock*3))*90),2);
float light=surge*(brush+haze)+brush*(.72+arc*Flare)+haze*.45+pulse+spark;
float opacity=saturate(disk+brush+haze*.84+spark+pulse);
float3 tint=lerp(lerp(Radiance.rgb,Accent.rgb,side),Filament.rgb,saturate(.54*brush+.4*arc+.35*Ignition));
float3 col=Glass.rgb+tint*Intensity*Brightness*light*(1+.48*Ignition)/max(.16,opacity);
return float4(col,opacity*saturate(Visibility));
""",args,400,0))

pairs=[
 ('Cyclone','Tempest','Vector',.74,(1,.34,.01),(.38,.06,1)),
 ('Corona','Tempest','Pyre',-.37,(1,.05,.006),(1,.54,.01)),
 ('Rime','Tempest','Frost',.24,(.02,.58,1),(1,.47,.04)),
 ('Crucible','Vector','Pyre',-.58,(.53,.04,1),(1,.07,.01)),
 ('Astrolabe','Vector','Frost',.31,(.21,.018,1),(.01,.77,1)),
 ('Solstice','Pyre','Frost',-.41,(1,.08,.01),(.01,.55,1))]
for i,(name,first,second,rate,c,d) in enumerate(pairs):
    instance(root,'MI_Seal_'+name,m,{'Mode':float(i),'ScriptSpeed':rate,'HeartSpeed':-rate*1.7},{'Radiance':c,'Accent':d,'Filament':(1,.91,.7)},{'Frame':maps[name],'Heart':maps[name+'Heart'],'First':maps[first],'Second':maps[second]})
b,fresh=base('M_Quill')
if fresh:
    mat.set_material_usage(b,ue.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    args=[('Coord',node(b,ue.MaterialExpressionTextureCoordinate,-600,0),''),('Tint',vector(b,'Tint',(1,.32,.03),'Ink',-600,240),''),('Clock',node(b,ue.MaterialExpressionTime,-600,480),'')]
    for i,(key,v) in enumerate(dict(Strength=3,Visibility=1,Softness=8).items()):
        args.append((key,scalar(b,key,v,'Ink',-600,690+i*180),''))
    output(b,custom(b,'Quill with hot spine and falloff',"""
float2 p=abs(Coord-.5)*2;
float d=p.y;
float h=exp(-d*Softness);
float edge=1-smoothstep(.76,1.,p.x);
float core=(1-smoothstep(.055,.21,d))*edge;
return float4(lerp(Tint.rgb,float3(1,.9,.55),core*.52)*Strength*(h+.48*core+.17),Visibility*edge*saturate(core+h*2+.2*exp(-d*3)));
""",args,100,0))
instance(root,'MI_Quill',b,{},{})
ue.log('SEAL_AUTHOR_OK')




