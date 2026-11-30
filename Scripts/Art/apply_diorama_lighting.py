"""
Applies the diorama lighting preset (GDD §2.2, art direction D2 "Painted") to the game maps. Cosmetic only.

Run in the full editor (maps are LFS-locked: `attrib -r Content/Maps/*.umap` first):
  UnrealEditor.exe Unreal.uproject -ExecCmds="py C:/Users/toony/Projects/Unreal/Scripts/Art/apply_diorama_lighting.py"
Set DIORAMA_QUIT=1 to close the editor when done. Re-running is safe: it updates the existing actors in place and
adds one unbound post-process volume ("DioramaPost") per map.

The look: one warm sun from the south-west with wide soft shadows, a cream-tinted sky fill (no blue cast) with a warm
olive lower hemisphere for bounce, a light warm haze, and a gentle warm grade with soft contrast.
"""
import os
import unreal

MAPS = ["/Game/Maps/Farmstead", "/Game/Maps/SmallHouse", "/Game/Maps/StreetBlocks", "/Game/Maps/Main"]
LOG = os.path.join(unreal.Paths.project_saved_dir(), "ArtLog", "diorama_lighting.txt")

SUN = dict(pitch=-42.0, yaw=-35.0, intensity=10.0, color=unreal.Color(r=255, g=238, b=214, a=255), source_angle=8.0, shadow_amount=0.82)
SKY = dict(intensity=2.0, color=unreal.Color(r=255, g=240, b=212, a=255), lower=unreal.LinearColor(0.30, 0.28, 0.16, 1.0))
FOG = dict(density=0.008, falloff=0.2, inscatter=unreal.LinearColor(0.30, 0.30, 0.22, 1.0), start=2500.0)
GRADE = dict(saturation=(1.0, 1.0, 1.0), contrast=(0.97, 0.97, 0.97), gain=(1.01, 1.0, 0.97), shadow_gain=(1.0, 1.0, 0.96),
             bloom=0.3, vignette=0.28, ao=0.65, exposure_bias=0.3)

LES = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
EAS = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
lines = []


def v4(t):
    return unreal.Vector4(t[0], t[1], t[2], 1.0)


def first(actors, cls):
    for a in actors:
        if isinstance(a, cls):
            return a
    return None


def apply_map(path):
    LES.load_level(path)
    actors = EAS.get_all_level_actors()

    sun = first(actors, unreal.DirectionalLight)
    if sun:
        sun.set_actor_rotation(unreal.Rotator(roll=0.0, pitch=SUN["pitch"], yaw=SUN["yaw"]), False)
        c = sun.light_component
        c.set_editor_property("intensity", SUN["intensity"])
        c.set_editor_property("light_color", SUN["color"])
        c.set_editor_property("light_source_angle", SUN["source_angle"])
        c.set_editor_property("use_temperature", False)
        c.set_editor_property("shadow_amount", SUN["shadow_amount"])

    sky = first(actors, unreal.SkyLight)
    if sky:
        c = sky.light_component
        c.set_editor_property("intensity", SKY["intensity"])
        c.set_editor_property("light_color", SKY["color"])
        c.set_editor_property("lower_hemisphere_is_black", False)
        c.set_editor_property("lower_hemisphere_color", SKY["lower"])

    fog = first(actors, unreal.ExponentialHeightFog)
    if fog:
        c = fog.component
        c.set_editor_property("fog_density", FOG["density"])
        c.set_editor_property("fog_height_falloff", FOG["falloff"])
        c.set_editor_property("start_distance", FOG["start"])
        try:
            c.set_editor_property("fog_inscattering_luminance", FOG["inscatter"])
        except Exception:
            c.set_editor_property("fog_inscattering_color", FOG["inscatter"])

    ppv = None
    for a in actors:
        if isinstance(a, unreal.PostProcessVolume) and a.get_actor_label() == "DioramaPost":
            ppv = a
    if ppv is None:
        ppv = EAS.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, 0, 200))
        ppv.set_actor_label("DioramaPost")
    ppv.set_editor_property("unbound", True)
    s = ppv.get_editor_property("settings")
    for name, value in (("color_saturation", v4(GRADE["saturation"])), ("color_contrast", v4(GRADE["contrast"])),
                        ("color_gain", v4(GRADE["gain"])), ("color_gain_shadows", v4(GRADE["shadow_gain"])),
                        ("bloom_intensity", GRADE["bloom"]), ("vignette_intensity", GRADE["vignette"]),
                        ("ambient_occlusion_intensity", GRADE["ao"]), ("auto_exposure_bias", GRADE["exposure_bias"])):
        s.set_editor_property("override_" + name, True)
        s.set_editor_property(name, value)
    ppv.set_editor_property("settings", s)

    if sky:
        sky.light_component.recapture_sky()
    ok = LES.save_current_level()
    lines.append(f"{path}: sun={bool(sun)} sky={bool(sky)} fog={bool(fog)} ppv={ppv.get_name()} saved={ok}")


for m in MAPS:
    try:
        apply_map(m)
    except Exception as e:
        lines.append(f"{m}: FAILED {e}")

os.makedirs(os.path.dirname(LOG), exist_ok=True)
with open(LOG, "w") as f:
    f.write("\n".join(lines) + "\n")
unreal.log("Diorama lighting: " + " | ".join(lines))
if os.environ.get("DIORAMA_QUIT") == "1":
    unreal.SystemLibrary.quit_editor()
