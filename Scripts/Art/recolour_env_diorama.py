"""
Recolours the cover / environment kit materials (/Game/Environment/Materials/MI_Env_*) to the diorama palette
(GDD §2.2). A quick colour pass ahead of the painted-finish materials. Cosmetic only; re-running is safe.

Run in the editor:  py Scripts/Art/recolour_env_diorama.py
The assets are LFS-locked: `attrib -r Content/Environment/Materials/*.uasset` first.
Materials not listed keep their colours from SourceArt/Environment/FBX/manifest.json.
"""
import unreal

DIR = "/Game/Environment/Materials"

# sRGB hex, from the round 3 diorama mock-ups
PALETTE = {
    "Plaster": "#ddcca6", "PlasterDark": "#c2af88", "Brick": "#a85d44", "BrickDark": "#84452f",
    "Stone": "#a0977f", "StoneDark": "#7f7764", "StoneLight": "#b8af98", "Rubble": "#958a72",
    "Wood": "#8a6440", "WoodDark": "#5c4129", "WoodLight": "#a88458", "WoodPaint": "#6d7a5c",
    "Hay": "#d4b766", "HayDark": "#b39549", "Sandbag": "#b39f72", "Canvas": "#a39469",
    "Leaf": "#6a8a2e", "LeafLight": "#84a03a", "LeafDark": "#4c6a26", "Pine": "#4f7428", "Apple": "#b8432e",
    "Bark": "#6b4a30", "BarkDark": "#503726", "VehiclePaint": "#6b6a4c", "VehicleDark": "#4f4f3a",
    "Rust": "#80492a", "Iron": "#3d3c37",
}


def linear(hexc):
    h = hexc.lstrip("#")
    out = []
    for i in (0, 2, 4):
        c = int(h[i:i + 2], 16) / 255.0
        out.append(((c + 0.055) / 1.055) ** 2.4 if c > 0.04045 else c / 12.92)
    return unreal.LinearColor(out[0], out[1], out[2], 1.0)


done = []
for key, hexc in PALETTE.items():
    path = f"{DIR}/MI_Env_{key}"
    if not unreal.EditorAssetLibrary.does_asset_exist(path):
        continue
    mi = unreal.load_asset(path)
    unreal.MaterialEditingLibrary.set_material_instance_vector_parameter_value(mi, "BaseColor", linear(hexc))
    unreal.MaterialEditingLibrary.update_material_instance(mi)
    unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False)
    done.append(key)
unreal.log("Env recolour: " + ", ".join(done))
