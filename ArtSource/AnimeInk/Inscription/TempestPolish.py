"""Targeted Tempest palette, travelling arcs and Niagara tuning."""
import unreal as ue

assets = ue.get_editor_subsystem(ue.EditorAssetSubsystem)
mat = ue.MaterialEditingLibrary
root = "/Game/VFX/Inscription/"


def save(asset):
    assert assets.save_loaded_asset(asset, only_if_is_dirty=False), asset.get_path_name()


def add_parameter(material, custom, name, value, x, y):
    expressions = mat.get_material_expressions(material)
    existing = next((e for e in expressions if isinstance(e, ue.MaterialExpressionScalarParameter)
                     and str(e.get_editor_property("parameter_name")) == name), None)
    if existing:
        return
    parameter = mat.create_material_expression(material, ue.MaterialExpressionScalarParameter, x, y)
    parameter.set_editor_properties(dict(parameter_name=name, default_value=value, group="Tempest Electricity"))
    inputs = list(custom.get_editor_property("inputs"))
    item = ue.CustomInput()
    item.set_editor_property("input_name", name)
    inputs.append(item)
    custom.set_editor_property("inputs", inputs)
    assert mat.connect_material_expressions(parameter, "", custom, name)


seal = assets.load_asset(root + "M_Inscription")
shader = next(e for e in mat.get_material_expressions(seal)
              if isinstance(e, ue.MaterialExpressionCustom)
              and "Illuminated vellum" in e.get_editor_property("description"))
for i, (name, value) in enumerate((("ElectricalFlow", 0.), ("ElectricalSpeed", 5.5),
                                  ("ElectricalWidth", .19), ("ElectricalFlicker", .65))):
    add_parameter(seal, shader, name, value, -350, 2450+i*160)
code = shader.get_editor_property("code")
if "float electric =" not in code:
    code = code.replace("return float4(col,opacity*saturate(Visibility));", """
// The travelling front follows the existing artwork masks, with angular discharges
// and a second offset wave feeding the inner runes.
float tooth = abs(frac(a*4.1+Clock*2.1)-.5);
float phase = a*1.6 + r*3.8 + Clock*ElectricalSpeed*.36;
float front = 1-smoothstep(ElectricalWidth,ElectricalWidth+.16,
                          abs(frac(phase+tooth*.24)-.5)*2);
float second = pow(saturate(.5+.5*cos(a*7-r*17-Clock*ElectricalSpeed)),14);
float flicker = lerp(1,saturate(.45+.55*sin(floor(Clock*23)+floor(a*10)*3.17)),ElectricalFlicker);
float electric = ElectricalFlow*(brush*(front+second*.7)*flicker+haze*front*.22);
col += Filament.rgb * electric * Intensity * Brightness;
return float4(col,opacity*saturate(Visibility));
""")
    shader.set_editor_property("code", code)
mat.recompile_material(seal)
save(seal)

storm = assets.load_asset(root + "MI_Seal_Tempest")
for name, value in {"ElectricalFlow": 2.1, "ElectricalSpeed": 6.5,
                    "ElectricalWidth": .21, "ElectricalFlicker": .62,
                    "Intensity": 4.1, "GlassOpacity": .15, "OuterGlow": .34}.items():
    mat.set_material_instance_scalar_parameter_value(storm, name, value)
for name, color in {"Radiance": (.015,.28,1), "Filament": (.44,.88,1), "Glass": (.002,.006,.025)}.items():
    mat.set_material_instance_vector_parameter_value(storm, name, ue.LinearColor(*color,1))
mat.update_material_instance(storm)
save(storm)

quill = assets.load_asset(root + "M_Quill")
shader = next(e for e in mat.get_material_expressions(quill) if isinstance(e, ue.MaterialExpressionCustom))
add_parameter(quill, shader, "ElectricFlow", 0., -600, 1350)
code = shader.get_editor_property("code")
if "float charge =" not in code:
    code = code.replace("return float4(lerp(Tint.rgb,float3(1,.9,.55),core*.52)*Strength*(h+.48*core+.17),Visibility*edge*saturate(core+h*2+.2*exp(-d*3)));", """
float charge = saturate(ElectricFlow);
float pulse = pow(saturate(.5+.5*cos(Coord.x*18-Clock*22+sin(Coord.x*47)*.7)),8);
float3 hot = lerp(float3(1,.9,.55),float3(.55,.89,1),charge);
float3 color = lerp(Tint.rgb,hot,core*.52)*Strength*(h+.48*core+.17);
color += hot*core*pulse*ElectricFlow*Strength;
return float4(color,Visibility*edge*saturate(core+h*2+.2*exp(-d*3)));
""")
    assert "float charge =" in code
    shader.set_editor_property("code", code)
mat.recompile_material(quill)
save(quill)

for name in ("NS_BodyLightning", "NS_StylizedLightning"):
    system = assets.load_asset("/Game/MyVFX/Tempest/" + name)
    report = ue.MageNiagaraAuthoring.polish_tempest(system, 1.45, 1.18, 1.28, 1.12)
    ue.log("TEMPEST_TUNING " + name + "\n" + report)
    assert report and "Invalid" not in report
    # GPU emitters may report not ready in a headless commandlet.
    # The subsequent in-editor gameplay test verifies they actually run.
    ue.log("TEMPEST_READY " + str(ue.MageNiagaraAuthoring.compile_system(system)))
    save(system)

ue.log("TEMPEST_POLISH_OK")
