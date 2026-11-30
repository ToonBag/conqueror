"""Networked PIE test: clicks go through walls (GDD 13, v0.83).

Runs in the full editor in Play As Client mode (dedicated server + 2 clients, the project's PIE default) on Farmstead:
    UnrealEditor.exe Unreal.uproject /Game/Maps/Farmstead -ExecCmds="py C:/<repo>/Scripts/Tests/click_through_walls_pie_test.py"

Client 0's soldier 1 stands against a full wall (the B keep's breachable wall). The client camera looks across the wall
so the wall hides the squares behind it on screen. Move: to the square right behind the wall. Grenade (never over a
full wall, GDD 7): the soldier is put inside past the wall and throws at that hidden square. The test resolves those squares' screen positions the way a click
does (ASquadPlayerController::GetMapTargetAt, the mouse handling's own code) and gives the grenade and move orders
from the client with what it returned. Results are read on the server and every client.
Writes Saved/Logs/click_through_walls_pie_test.txt. Restores squad.DeployTime afterwards.
"""
import math
import time
import unreal

LOG = unreal.Paths.project_saved_dir() + "Logs/click_through_walls_pie_test.txt"
WALL = (32, 28)  # Farmstead B keep breachable wall (full height).
WALL_TOP = 260.0


def enum_name(v):
    return str(v).split(".")[-1].split(":")[0].strip("<> ")


def worlds():
    server, clients = None, []
    for w in unreal.EditorLevelLibrary.get_pie_worlds(True):
        if unreal.SystemLibrary.is_dedicated_server(w):
            server = w
        else:
            clients.append(w)
    return server, clients


def grid_of(world):
    g = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.GridManager)
    return g[0] if g else None


def squad_soldiers(world, team, squad_id):
    out = [s for s in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Soldier)
           if enum_name(s.get_editor_property("team")) == team and s.get_editor_property("squad_id") == squad_id]
    return sorted(out, key=lambda s: s.get_squad_number())


def say(st, text):
    st["log"].append("[%5.1f] %s" % (time.time() - st["t0"], text))
    unreal.log("CLICKWALL_TEST " + text)


def cell_str(c):
    return "(%d,%d)" % (c.x, c.y)


def dump(st, label):
    server, clients = worlds()
    say(st, "--- %s" % label)
    for tag, w in [("SERVER", server)] + [("CLIENT%d" % i, c) for i, c in enumerate(clients)]:
        for s in squad_soldiers(w, st["team"], st["squad"])[:1]:
            say(st, "    %s soldier1 cell=%s dest=%s grenades=%d released=%d status='%s'" % (
                tag, cell_str(s.get_current_cell()), cell_str(s.get_destination_cell()), s.get_grenades(),
                s.get_grenades_released(), s.get_status_message()))
        nades = unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Grenade)
        for n in nades:
            say(st, "    %s grenade at %s" % (tag, n.get_actor_location()))


def aim_camera(st):
    """Client camera on the soldier's side of the wall, looking across it at the squares behind."""
    pc = st["pc"]
    pawn = pc.get_controlled_pawn()
    grid = st["cgrid"]
    stand = grid.cell_to_world(st["stand"])
    behind = grid.cell_to_world(st["move_target"])
    yaw = math.degrees(math.atan2(behind.y - stand.y, behind.x - stand.x))
    pawn.set_actor_location(unreal.Vector(behind.x, behind.y, pawn.get_actor_location().z), False, True)
    pawn.set_actor_rotation(unreal.Rotator(0.0, 0.0, yaw), True)  # Rotator(roll, pitch, yaw)


def occlusion_height(st, cell):
    """Height above the floor at which the camera->square ray crosses the wall's cell centre line (< wall top = hidden)."""
    grid = st["cgrid"]
    cam = unreal.GameplayStatics.get_player_camera_manager(st["cworld"], 0).get_camera_location()
    tgt = grid.cell_to_world(cell)
    wall = grid.cell_to_world(unreal.IntPoint(*WALL))
    d_total = math.hypot(cam.x - tgt.x, cam.y - tgt.y)
    d_wall = math.hypot(wall.x - tgt.x, wall.y - tgt.y)
    return (cam.z - tgt.z) * d_wall / max(d_total, 1.0)


def resolve(st, cell, grenade):
    pc, grid = st["pc"], st["cgrid"]
    screen = pc.project_world_location_to_screen(grid.cell_to_world(cell), False)
    if isinstance(screen, tuple):
        screen = screen[-1]
    res = pc.get_map_target_at(screen, grenade)
    say(st, "client0 resolve %s screen=(%.0f,%.0f) grenade=%s -> %s; ray over wall at %.0f cm (wall %d cm)" % (
        cell_str(cell), screen.x, screen.y, grenade, res, occlusion_height(st, cell), WALL_TOP))
    if res is None:
        return None, None, None
    if len(res) == 4:
        ok, out_cell, out_point, soldier = res
        if not ok:
            return None, None, None
    else:
        out_cell, out_point, soldier = res
    return out_cell, out_point, soldier


def step(st):
    now = time.time()
    s = st["step"]
    if s == 0:
        if unreal.EditorLevelLibrary.get_editor_world() is None or now - st["t0"] < 15:
            return
        unreal.SystemLibrary.execute_console_command(None, "squad.DeployTime 0")
        unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).editor_request_begin_play()
        say(st, "PIE requested")
        st["step"], st["t"] = 1, now
    elif s == 1:
        server, clients = worlds()
        if now - st["t"] > 120:
            say(st, "TIMEOUT waiting for PIE")
            st["step"] = 99
            return
        if not server or len(clients) < 1:
            return
        pc = unreal.GameplayStatics.get_player_controller(clients[0], 0)
        if not isinstance(pc, unreal.SquadPlayerController) or not grid_of(clients[0]) or not pc.get_controlled_pawn():
            return
        team, squad = enum_name(pc.get_editor_property("player_team")), pc.get_editor_property("player_squad_id")
        if team == "NONE" or not squad_soldiers(clients[0], team, squad) or now - st["t"] < 8:
            return
        st.update(pc=pc, cworld=clients[0], cgrid=grid_of(clients[0]), team=team, squad=squad)
        # Which side of the wall to stand on: the B keep wall's face cell from each neighbour.
        walls = unreal.GameplayStatics.get_all_actors_of_class(server, unreal.BreachableWall)
        for dx, dy in ((0, -1), (0, 1), (-1, 0), (1, 0)):
            stand = unreal.IntPoint(WALL[0] + dx, WALL[1] + dy)
            for w in walls:
                r = w.get_face_cell_for(stand)
                wc = r[-1] if isinstance(r, tuple) else r
                if r and wc is not None and (wc.x, wc.y) == WALL:
                    st["stand"] = stand
                    st["move_target"] = unreal.IntPoint(WALL[0] - dx, WALL[1] - dy)
                    st["nade_target"] = st["move_target"]
                    st["thrower"] = unreal.IntPoint(WALL[0] - 3 * dx, WALL[1] - 3 * dy)
                    break
            if "stand" in st:
                break
        if "stand" not in st:
            say(st, "no stand cell found beside wall %s" % (WALL,))
            st["step"] = 99
            return
        say(st, "client0 team=%s squad=%d; stand %s, move target %s, grenade target %s" % (
            team, squad, cell_str(st["stand"]), cell_str(st["move_target"]), cell_str(st["nade_target"])))
        srv1 = squad_soldiers(server, team, squad)[0]
        if srv1.get_current_cell() != st["stand"]:
            srv1.debug_teleport_to(st["stand"])
        st["step"], st["t"] = 2, now
    elif s == 2 and now - st["t"] > 3:
        dump(st, "soldier 1 against the wall")
        sold = squad_soldiers(st["cworld"], st["team"], st["squad"])
        st["pc"].select_soldier(sold[0])
        aim_camera(st)
        st["step"], st["t"] = 3, now
    elif s == 3 and now - st["t"] > 1:
        aim_camera(st)
        # A selected soldier's own square must still resolve to it (selection keeps working).
        _, _, own_soldier = resolve(st, st["stand"], False)
        say(st, "%s own square -> soldier %s" % ("PASS" if own_soldier else "FAIL",
                                               own_soldier.get_squad_number() if own_soldier else None))
        cell, point, soldier = resolve(st, st["move_target"], False)
        if cell is None or (cell.x, cell.y) != (st["move_target"].x, st["move_target"].y) or soldier:
            say(st, "FAIL move target resolved to %s (expected %s)" % (cell, cell_str(st["move_target"])))
        else:
            say(st, "PASS move target behind the wall resolves to %s" % cell_str(cell))
            st["pc"].order_move_selected(cell)
            say(st, "client0: move order to %s" % cell_str(cell))
        st["step"], st["t"] = 4, now
    elif s == 4 and now - st["t"] > 2:
        dump(st, "2 s after move order")
        st["step"], st["t"] = 5, now
    elif s == 5 and now - st["t"] > 12:
        dump(st, "14 s after move order")
        # Grenade: the thrower stands inside, past the wall; the player aims at the floor hidden behind the wall.
        server, _ = worlds()
        squad_soldiers(server, st["team"], st["squad"])[0].debug_teleport_to(st["thrower"])
        say(st, "server: soldier 1 teleported to %s, inside past the wall" % cell_str(st["thrower"]))
        st["step"], st["t"] = 6, now
    elif s == 6 and now - st["t"] > 3:
        aim_camera(st)
        cell, point, soldier = resolve(st, st["nade_target"], True)
        if cell is None or (cell.x, cell.y) != (st["nade_target"].x, st["nade_target"].y) or soldier:
            say(st, "FAIL grenade target resolved to %s (expected %s)" % (cell, cell_str(st["nade_target"])))
        else:
            say(st, "PASS grenade target behind the wall resolves to %s" % cell_str(cell))
            st["pc"].order_grenade_selected(point)
            say(st, "client0: grenade order at %s" % point)
        st["step"], st["t"] = 7, now
    elif s == 7 and now - st["t"] > 1:
        dump(st, "1 s after grenade order")
        st["step"], st["t"] = 8, now
    elif s == 8 and now - st["t"] > 5:
        dump(st, "6 s after grenade order")
        st["step"] = 99
    elif s == 99:
        unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).editor_request_end_play()
        unreal.SystemLibrary.execute_console_command(None, "squad.DeployTime -1")
        say(st, "done; squad.DeployTime -1 restored")
        with open(LOG, "w") as f:
            f.write("\n".join(st["log"]) + "\n")
        unreal.unregister_slate_post_tick_callback(st["handle"])
        st["step"] = 100


def tick(dt, st):
    try:
        step(st)
    except Exception as e:  # Keep going: a broken step must not leave PIE running forever.
        st["log"].append("EXCEPTION in step %d: %s" % (st["step"], e))
        st["step"] = 99


state = {"step": 0, "t0": time.time(), "t": 0.0, "log": [], "handle": None}
state["handle"] = unreal.register_slate_post_tick_callback(lambda dt, st=state: tick(dt, st))
