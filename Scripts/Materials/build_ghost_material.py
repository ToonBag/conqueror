"""
Builds /Game/Materials/M_EnemyGhost: the look of an enemy soldier's last-seen ghost (GDD §9.3, ASoldierGhost).

Run in the full editor:
    UnrealEditor.exe Unreal.uproject -ExecCmds="py C:/.../Scripts/Materials/build_ghost_material.py"

Unlit and masked with dithered opacity, so it reads as a faint, desaturated see-through copy of the soldier and
fades smoothly. Every look value comes from the component's custom primitive data (no MIDs):
    0 Opacity (dithered, 0..1), 1-3 Color (linear RGB)
The colour is shaded by the face normal (lighter on top, darker underneath) and brightened at the silhouette
(fresnel), so the low-poly shape still reads. Usage flags for skeletal meshes are set, so it renders on the
posed copy of the soldier in packaged builds too. Re-running rebuilds it in place. Writes a line to
Saved/Logs/build_ghost_material.txt.
"""
import os
import unreal

PATH = "/Game/Materials"
NAME = "M_EnemyGhost"
FULL = PATH + "/" + NAME

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def expr(mat, cls, x, y):
    return mel.create_material_expression(mat, cls, x, y)


def build():
    if eal.does_asset_exist(FULL):
        mat = eal.load_asset(FULL)
        mel.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(NAME, PATH, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("opacity_mask_clip_value", 0.5)
    mat.set_editor_property("two_sided", False)
    mat.set_editor_property("used_with_skeletal_mesh", True)
    mat.set_editor_property("used_with_static_lighting", False)

    opacity = expr(mat, unreal.MaterialExpressionScalarParameter, -900, 400)
    opacity.set_editor_property("parameter_name", "Opacity")
    opacity.set_editor_property("default_value", 0.55)
    opacity.set_editor_property("use_custom_primitive_data", True)
    opacity.set_editor_property("primitive_data_index", 0)

    color = expr(mat, unreal.MaterialExpressionVectorParameter, -900, -150)
    color.set_editor_property("parameter_name", "Color")
    color.set_editor_property("default_value", unreal.LinearColor(0.32, 0.36, 0.4, 1.0))
    color.set_editor_property("use_custom_primitive_data", True)
    color.set_editor_property("primitive_data_index", 1)

    # Facet shade: 0.55 underneath, 1.1 on top.
    normal = expr(mat, unreal.MaterialExpressionVertexNormalWS, -900, 0)
    light_dir = expr(mat, unreal.MaterialExpressionConstant3Vector, -900, 60)
    light_dir.set_editor_property("constant", unreal.LinearColor(0.33, 0.22, 0.92, 0.0))
    dot = expr(mat, unreal.MaterialExpressionDotProduct, -650, 20)
    mel.connect_material_expressions(normal, "", dot, "A")
    mel.connect_material_expressions(light_dir, "", dot, "B")
    half = expr(mat, unreal.MaterialExpressionConstantBiasScale, -480, 20)  # (x + 1) * 0.5
    half.set_editor_property("bias", 1.0)
    half.set_editor_property("scale", 0.5)
    mel.connect_material_expressions(dot, "", half, "")
    shade = expr(mat, unreal.MaterialExpressionLinearInterpolate, -300, 20)
    shade.set_editor_property("const_a", 0.55)
    shade.set_editor_property("const_b", 1.1)
    mel.connect_material_expressions(half, "", shade, "Alpha")

    # Silhouette glow: + up to 0.6 at grazing angles.
    fresnel = expr(mat, unreal.MaterialExpressionFresnel, -480, 200)
    fresnel.set_editor_property("exponent", 3.0)
    rim = expr(mat, unreal.MaterialExpressionMultiply, -300, 200)
    mel.connect_material_expressions(fresnel, "", rim, "A")
    rim.set_editor_property("const_b", 0.6)
    lit = expr(mat, unreal.MaterialExpressionAdd, -150, 100)
    mel.connect_material_expressions(shade, "", lit, "A")
    mel.connect_material_expressions(rim, "", lit, "B")
    out = expr(mat, unreal.MaterialExpressionMultiply, 0, 0)
    mel.connect_material_expressions(color, "", out, "A")
    mel.connect_material_expressions(lit, "", out, "B")

    dither = expr(mat, unreal.MaterialExpressionMaterialFunctionCall, -480, 400)
    dither.set_editor_property("material_function", unreal.load_asset(
        "/Engine/Functions/Engine_MaterialFunctions02/Utility/DitherTemporalAA.DitherTemporalAA"))
    pins = [str(n) for n in mel.get_material_expression_input_names(dither)]
    mel.connect_material_expressions(opacity, "", dither, pins[0] if pins else "Alpha Threshold")

    mel.connect_material_property(out, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.connect_material_property(dither, "", unreal.MaterialProperty.MP_OPACITY_MASK)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    msg = "%s: %d expressions, dither inputs %s, skeletal %s" % (
        FULL, mel.get_num_material_expressions(mat), pins, mat.get_editor_property("used_with_skeletal_mesh"))
    unreal.log(msg)
    with open(os.path.join(unreal.Paths.project_saved_dir(), "Logs", "build_ghost_material.txt"), "w") as f:
        f.write(msg + "\n")


build()
