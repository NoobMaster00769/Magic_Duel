"""Offline UE 5.8 authoring. Updates copied Chosen graphs and creates the meteor materials. Leaves source packs intact."""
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
forge=root+'/23_MeteorForge'
def build(name,code,parameters,ring=False):
    m,new=create(forge,'M_'+name,ue.Material,ue.MaterialFactoryNew())
    if new:
        m.set_editor_property('shading_model',ue.MaterialShadingModel.MSM_UNLIT)
        if ring:
            m.set_editor_property('blend_mode',ue.BlendMode.BLEND_TRANSLUCENT)
            m.set_editor_property('two_sided',True)
        args=[('UV',node(m,ue.MaterialExpressionTextureCoordinate,-700,-300),'')]
        if not ring:
            args.extend([('N',node(m,ue.MaterialExpressionPixelNormalWS,-700,-500),''),('Eye',node(m,ue.MaterialExpressionCameraVectorWS,-700,-700),'')])
        for i,(key,value) in enumerate(parameters.items()):
            maker=vector if isinstance(value,tuple) else scalar
            args.append((key,maker(m,key,value,'Forge',-700,200*i),''))
        fx=custom(m,name,code,args,-320,0)
        if ring:
            fx.set_editor_property('output_type',ue.CustomMaterialOutputType.CMOT_FLOAT4)
            for rgb,prop in [(True,ue.MaterialProperty.MP_EMISSIVE_COLOR),(False,ue.MaterialProperty.MP_OPACITY)]:
                mask=node(m,ue.MaterialExpressionComponentMask,-120,0 if rgb else 220)
                mask.set_editor_properties(dict(r=rgb,g=rgb,b=rgb,a=not rgb))
                wire(fx,mask,'')
                require(mat.connect_material_property(mask,'',prop),name)
        else:require(mat.connect_material_property(fx,'',ue.MaterialProperty.MP_EMISSIVE_COLOR),name)
        mat.recompile_material(m)
        save(m)
    mi,new=create(forge,'MI_'+name,ue.MaterialInstanceConstant,ue.MaterialInstanceConstantFactoryNew())
    if new:
        mat.set_material_instance_parent(mi,m)
        mat.update_material_instance(mi)
        save(mi)
build('ForgeBasalt',"""
float lit=dot(N,normalize(float3(.36,-.42,.82)));
float3 stone=lerp(Shadow.rgb,Face.rgb,step(.12,lit));
stone=lerp(stone,Sun.rgb,step(.74,lit));
float2 p=UV*Cells;
float2 cell=floor(p);
float first=10, second=10;
for(int i=-1;i<=1;i++)for(int j=-1;j<=1;j++){
 float2 q=cell+float2(i,j);
 float2 h=frac(sin(float2(dot(q,float2(127.1,311.7)),dot(q,float2(269.5,183.3))))*43758.54);
 float d=length(q+.15+.7*h-p);
 second=min(second,max(first,d)); first=min(first,d);
}
float seam=second-first;
float heat=1-smoothstep(Width,Width+.017,seam);
float3 lava=lerp(Ember.rgb,Core.rgb,1-smoothstep(.0,Width*.55,seam));
float rim=abs(dot(N,Eye));
return lerp(Ink.rgb,lerp(stone,lava*Heat,heat),smoothstep(Border,Border+.03,rim));
""",dict(Shadow=(.016,.009,.036),Face=(.11,.048,.071),Sun=(.37,.11,.054),Ink=(.003,.004,.012),Ember=(1,.045,.002),Core=(1,.61,.09),Heat=3.2,Cells=5.,Width=.075,Border=.21))
build('ForgeWarning',"""
float2 q=(UV-.5)*2;
float r=length(q),a=atan2(q.y,q.x+.0001);
float w=abs(r-.94);
float ring=1-smoothstep(.011,.019,w);
float inner=1-smoothstep(.012,.028,abs(r-(.91-.82*Progress)));
float slash=step(.87,cos(a*8))*(1-smoothstep(.055,.09,abs(r-.86)));
float mark=max(max(ring,slash),inner*.8);
return float4(lerp(Shadow.rgb,Fire.rgb*(1+Progress),mark),saturate(mark+step(r,.94)*.19));
""",dict(Progress=0.,Shadow=(.042,.002,.008),Fire=(1,.18,.014)),True)
build('ForgeTail',"""
float t=UV.x;
float x=UV.y*2-1;
float phase=Progress*Speed-t*13.;
float u=x+.09*sin(phase)*t+.05*sin(phase*1.7+4.*x);
float tongue=t+.18*sin(14.*u+phase*.28)+.07*sin(27.*u-phase*.38);
float edge=abs(u)+tongue*.76+.2*t;
float stroke=1-smoothstep(.79,.82,edge);
float3 color=lerp(Ink.rgb,Red.rgb,1-smoothstep(.70,.74,edge));
color=lerp(color,Gold.rgb,1-smoothstep(.48,.51,edge));
color=lerp(color,Flash.rgb,1-smoothstep(.23,.25,edge));
return float4(color*Power,stroke*smoothstep(.0,.08,t)*(1-smoothstep(.84,.99,t)));
""",dict(Progress=0.,Speed=29.,Power=1.7,Ink=(.047,.004,.021),Red=(.95,.035,.004),Gold=(1,.31,.01),Flash=(1,.85,.44)),True)
for path in assets.list_assets(root+'/Base'):
    if '/M_' not in path:continue
    m=assets.load_asset(path)
    if not isinstance(m,ue.Material):continue
    for exp in mat.get_material_expressions(m):
        if isinstance(exp,ue.MaterialExpressionCustom):
            label=exp.get_editor_property('description')
            if label.startswith('Woodblock'):exp.set_editor_property('code',(source/'Pigment.ush').read_text())
            if label.startswith('Preserve fades'):exp.set_editor_property('code',(source/'Coverage.ush').read_text())
        if isinstance(exp,ue.MaterialExpressionScalarParameter) and str(exp.get_editor_property('parameter_name'))=='Print EdgeWeight':
            exp.set_editor_property('default_value',.73)
    op=ue.MaterialProperty.MP_OPACITY
    alpha=mat.get_material_property_input_node(m,op)
    if isinstance(alpha,ue.MaterialExpressionCustom):
        x,y=mat.get_material_expression_node_position(alpha)
        density=scalar(m,'Print Density',1.,'01 Ink and pigment',x,y+260)
        mult=node(m,ue.MaterialExpressionMultiply,x+320,y)
        wire(alpha,mult,'A')
        wire(density,mult,'B')
        require(mat.connect_material_property(mult,'',op),'Opacity')
    mat.recompile_material(m)
    save(m)
    ue.log('RESTYLED '+path)
for path in assets.list_assets(root,recursive=True):
    if 'aura/' not in path.lower() or '/MI_' not in path:continue
    mi=assets.load_asset(path)
    if assets.get_metadata_tag(mi,'Airy'):continue
    if 'Print Density' in map(str,mat.get_scalar_parameter_names(mi)):
        mat.set_material_instance_scalar_parameter_value(mi,'Print Density',.42)
        mat.update_material_instance(mi)
        assets.set_metadata_tag(mi,'Airy','yes')
        save(mi)
collection=assets.load_asset(root+'/DA_SpellArtwork')
if not assets.get_metadata_tag(collection,'ForgePass'):
    spells=list(collection.get_editor_property('spells'))
    for i,entry in enumerate(spells,1):
        if entry.get_editor_property('travel'):
            scale={1:.17,9:.72,11:.32,12:.88,13:.63,15:.67,19:.73,22:.58,23:.46,25:.21}.get(i,1.)
            entry.set_editor_property('travel_scale',scale)
        else:
            scale={2:.46,3:.34,4:.35,5:.46,6:.65,7:.38,8:.57,10:.83,14:.63,16:.63,17:.46,18:.85,20:1.,21:.62,24:.35,26:.74,27:.65,28:.63}.get(i,1.)
            entry.set_editor_property('burst_scale',scale)
    spells[22].set_editor_property('burst',spells[19].get_editor_property('burst'))
    spells[22].set_editor_property('burst_scale',.91)
    collection.set_editor_property('spells',spells)
    auras=collection.get_editor_property('auras')
    for mask in list(auras.keys()):
        aura=auras[mask]
        aura.set_editor_property('scale',{1:.19,2:.145,4:.18,8:.18}.get(mask,.145))
        auras[mask]=aura
    collection.set_editor_property('auras',auras)
    assets.set_metadata_tag(collection,'ForgePass','yes')
    save(collection)
ue.log('FORGE_COMPLETE')
