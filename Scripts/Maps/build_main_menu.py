"""Builds /Game/Maps/MainMenu, the main menu / lobby map (GDD §3.1).

The backdrop is Farmstead's diorama (its cover, floors and diorama lighting) with everything that plays a match taken
out (soldiers, VPs, deployment zones, loot), a "MenuCamera" looking over the farmhouse, and ASquadMenuGameMode as the
level's game mode, so the menu runs no match: ASquadMenuPlayerController shows the lobby hub and sways the camera.

Run in the full editor, started on Farmstead (actor deletion in the headless commandlet is unreliable):
    UnrealEditor.exe Unreal.uproject /Game/Maps/Farmstead -ExecCmds="py C:/.../Scripts/Maps/build_main_menu.py"
It saves the result as /Game/Maps/MainMenu (Farmstead on disk is untouched), writes Saved/MapAudit/build_main_menu.txt
and quits the editor (unless MAINMENU_STAY=1). Re-running rebuilds MainMenu from Farmstead's current state.
"""
import os

import unreal

MAP = "/Game/Maps/MainMenu"
TEMPLATE = "/Game/Maps/Farmstead"
REPORT = unreal.Paths.project_saved_dir() + "MapAudit/build_main_menu.txt"
ACT = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
report = []

# Classes that belong to a match, not to the backdrop.
REMOVE = ["Soldier", "VictoryPoint", "DeploymentZone", "GridZoneActor", "LootPile", "SquadBot", "TacticalPlan", "C4Charge", "Grenade"]


def main():
    ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
    world = ues.get_editor_world()
    current = world.get_path_name().split(".")[0]
    if current != TEMPLATE:
        report.append("ABORT: start the editor on %s (got %s)" % (TEMPLATE, current))
        return
    classes = [getattr(unreal, n) for n in REMOVE if hasattr(unreal, n)]
    removed = 0
    for actor in ACT.get_all_level_actors():
        if any(isinstance(actor, c) for c in classes):
            ACT.destroy_actor(actor)
            removed += 1
    report.append("removed %d match actors" % removed)

    # Look over the middle of the grid from the south-west, high enough to take in the farmhouse.
    grid = next((a for a in ACT.get_all_level_actors() if isinstance(a, unreal.GridManager)), None)
    centre = unreal.Vector(0, 0, 0)
    if grid:
        loc = grid.get_actor_location()
        sx = grid.get_editor_property("GridSizeX")
        sy = grid.get_editor_property("GridSizeY")
        centre = unreal.Vector(loc.x, loc.y, 0.0)  # The GridManager sits at the grid's centre.
        report.append("grid %dx%d at %s, centre %s" % (sx, sy, loc, centre))
    for actor in ACT.get_all_level_actors():
        if isinstance(actor, unreal.CameraActor) and actor.actor_has_tag("MenuCamera"):
            ACT.destroy_actor(actor)
    eye = unreal.Vector(centre.x - 1500.0, centre.y - 1700.0, 1250.0)
    target = unreal.Vector(centre.x + 200.0, centre.y + 300.0, 0.0)
    rot = unreal.MathLibrary.find_look_at_rotation(eye, target)
    cam = ACT.spawn_actor_from_class(unreal.CameraActor, eye, rot)
    cam.set_actor_label("MenuCamera")
    cam.tags = ["MenuCamera"]
    comp = cam.get_component_by_class(unreal.CameraComponent)
    comp.set_editor_property("field_of_view", 50.0)
    comp.set_editor_property("constrain_aspect_ratio", False)
    report.append("MenuCamera at %s rot %s" % (eye, rot))

    settings = world.get_world_settings()
    settings.set_editor_property("default_game_mode", unreal.SquadMenuGameMode)
    report.append("game mode override: SquadMenuGameMode")

    path = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir() + "Maps/MainMenu.umap")
    if os.path.exists(path):
        os.chmod(path, 0o666)  # Git LFS checks lockable maps out read-only.
    ok = unreal.EditorLoadingAndSavingUtils.save_map(world, MAP)
    report.append(("saved %s" if ok else "SAVE FAILED for %s") % MAP)


try:
    main()
except Exception as e:  # Report instead of leaving the editor open with no output.
    import traceback
    report.append("ERROR %r\n%s" % (e, traceback.format_exc()))
os.makedirs(os.path.dirname(REPORT), exist_ok=True)
open(REPORT, "w").write("\n".join(report) + "\n")
if os.environ.get("MAINMENU_STAY") != "1":
    unreal.SystemLibrary.quit_editor()
