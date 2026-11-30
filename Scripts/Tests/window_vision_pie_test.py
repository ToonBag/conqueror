"""Networked PIE test of the wide view out of a window (GDD 9.3, UCoverData::WindowViewHalfAngle).

Small House, Play As Client (dedicated server + 2 clients, the project's PIE default):
    UnrealEditor.exe Unreal.uproject /Game/Maps/SmallHouse -ExecCmds="py C:/.../Scripts/Tests/window_vision_pie_test.py"

Client 0's soldier 1 stands right behind the bedroom window (33,15) (inside cell (32,15)); its squad-mates are killed
so only it can spot. The four enemy soldiers stand outside at growing angles from straight out (from the window cell):
  E1 (40,15)  0 deg     E2 (37,18) 37 deg     E3 (35,21) 72 deg     E4 (34,22) 82 deg (beyond the 80 deg view)
The test runs twice: WindowViewHalfAngle 0 (the old narrow view, "before") and the default 80 ("after"), and logs which
enemies are spotted on the server and on each client. HighResShot from client 0 each time (vision cone held on screen
with squad.VisionFlashDebug 1). Writes Saved/Logs/window_vision_pie_test.txt and restores the cvars.
"""
import time
import unreal

LOG = unreal.Paths.project_saved_dir() + "Logs/window_vision_pie_test.txt"
WINDOW_INSIDE = (32, 15)
AWAY = (30, 15)
ENEMY_CELLS = [(40, 15), (37, 18), (35, 21), (34, 22)]
EXPECT_AFTER = [True, True, True, False]


def enum_name(v):
    return str(v).split(".")[-1].split(":")[0].strip("<> ")


def ip(c):
    return unreal.IntPoint(c[0], c[1])


def worlds():
    server, clients = None, []
    for w in unreal.EditorLevelLibrary.get_pie_worlds(True):
        if unreal.SystemLibrary.is_dedicated_server(w):
            server = w
        else:
            clients.append(w)
    return server, clients


def soldiers(world, team=None, squad_id=None, other_team=False):
    out = []
    for s in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Soldier):
        t = enum_name(s.get_editor_property("team"))
        if team is not None and ((t == team) == other_team):
            continue
        if squad_id is not None and s.get_editor_property("squad_id") != squad_id:
            continue
        out.append(s)
    return sorted(out, key=lambda s: (enum_name(s.get_editor_property("team")), s.get_squad_number()))


def say(st, text):
    st["log"].append("[%5.1f] %s" % (time.time() - st["t0"], text))
    unreal.log("WINDOW_TEST " + text)


def cvar(cmd):
    unreal.SystemLibrary.execute_console_command(None, cmd)


def set_half_angle(deg):
    unreal.get_default_object(unreal.CoverData).set_editor_property("window_view_half_angle", float(deg))


def mine_on(world, st):
    return soldiers(world, st["team"], st["squad"])


def enemies_on(world, st):
    return soldiers(world, st["team"], other_team=True)


def report(st, label, expect):
    server, clients = worlds()
    say(st, "--- %s (WindowViewHalfAngle %.0f)" % (label, unreal.get_default_object(unreal.CoverData).get_editor_property("window_view_half_angle")))
    ok = True
    for tag, w in [("SERVER", server)] + [("CLIENT%d" % i, c) for i, c in enumerate(clients)]:
        me = mine_on(w, st)[0]
        c = me.get_current_cell()
        line = "%s me (%d,%d) yaw=%.0f lean=%s |" % (tag, c.x, c.y, me.get_actor_rotation().yaw, enum_name(me.get_leaning_cover_type()))
        for i, e in enumerate(enemies_on(w, st)):
            ec = e.get_current_cell()
            seen = e.is_spotted_by_enemy()
            line += " E%d(%d,%d)=%s" % (i + 1, ec.x, ec.y, "SEEN" if seen else "hidden")
            if expect is not None and seen != expect[i]:
                ok = False
        say(st, line)
    if expect is not None:
        say(st, "RESULT %s: %s" % (label, "PASS" if ok else "FAIL"))
    return ok


def shot(st, label):
    _, clients = worlds()
    cvar_world = clients[0]
    unreal.SystemLibrary.execute_console_command(cvar_world, "HighResShot 1")
    say(st, "HighResShot (%s) on CLIENT0" % label)


def tick(dt, st):
    try:
        step(st)
    except Exception as e:  # Keep going: a broken step must not leave PIE running forever.
        st["log"].append("EXCEPTION in step %d: %s" % (st["step"], e))
        st["step"] = 99


def step(st):
    now = time.time()
    s = st["step"]
    el = now - st["t"]
    if s == 0:
        if unreal.EditorLevelLibrary.get_editor_world() is None or now - st["t0"] < 15:
            return
        for c in ["squad.Bot 0", "squad.DeployTime 0", "squad.VisionFlashDebug 1"]:
            cvar(c)
        set_half_angle(0)
        unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).editor_request_begin_play()
        say(st, "PIE requested (Bot 0, DeployTime 0, VisionFlashDebug 1, WindowViewHalfAngle 0)")
        st["step"], st["t"] = 1, now
    elif s == 1:
        server, clients = worlds()
        if server is None or not clients:
            return
        pc = unreal.GameplayStatics.get_player_controller(clients[0], 0)
        gs = unreal.GameplayStatics.get_game_state(server)
        if not isinstance(pc, unreal.SquadPlayerController) or gs is None or enum_name(gs.get_phase()) != "COMBAT" or el < 6:
            if el > 60:
                say(st, "TIMEOUT waiting for combat")
                st["step"] = 99
            return
        st["team"] = enum_name(pc.get_editor_property("player_team"))
        st["squad"] = pc.get_editor_property("player_squad_id")
        say(st, "client0 team=%s squad=%d" % (st["team"], st["squad"]))
        # Server-side scenario set-up.
        mine = mine_on(server, st)
        enemies = enemies_on(server, st)
        say(st, "server: %d own, %d enemy soldiers" % (len(mine), len(enemies)))
        for sol in mine + enemies:
            sol.order_hold_fire(True)
        say(st, "teleport me: %s" % mine[0].debug_teleport_to(ip(WINDOW_INSIDE)))
        for sol in mine[1:]:
            if not sol.is_dead():
                sol.debug_kill()
        for sol, cell in zip(enemies, ENEMY_CELLS):
            say(st, "teleport enemy %d -> %s: %s" % (sol.get_squad_number(), cell, sol.debug_teleport_to(ip(cell))))
        for sol in enemies[len(ENEMY_CELLS):]:
            if not sol.is_dead():
                sol.debug_kill()
        st["step"], st["t"] = 2, now
    elif s == 2 and el > 1.5:
        # Orders from the client, as a player would: face out of the window.
        _, clients = worlds()
        me = mine_on(clients[0], st)[0]
        say(st, "client order FaceCell(40,15): %s" % me.face_cell(ip((40, 15))))
        # Client camera over the window, looking out (+X).
        pawn = unreal.GameplayStatics.get_player_controller(clients[0], 0).get_controlled_pawn()
        server, _ = worlds()
        grid = unreal.GameplayStatics.get_all_actors_of_class(server, unreal.GridManager)[0]
        pawn.set_actor_location(grid.cell_to_world(ip((35, 16))), False, False)
        pawn.set_actor_rotation(unreal.Rotator(0, 0, 0), False)
        st["step"], st["t"] = 3, now
    elif s == 3 and el > 4:
        st["before_ok"] = report(st, "BEFORE", [True, False, False, False])
        shot(st, "before")
        st["step"], st["t"] = 4, now
    elif s == 4 and el > 2:
        set_half_angle(80)
        # Walk off and back so the client's vision cone flashes again with the new view.
        _, clients = worlds()
        me = mine_on(clients[0], st)[0]
        say(st, "client order MoveToCell%s: %s" % (AWAY, me.move_to_cell(ip(AWAY))))
        st["step"], st["t"] = 5, now
    elif s == 5 and el > 3:
        _, clients = worlds()
        me = mine_on(clients[0], st)[0]
        say(st, "client order MoveToCell%s: %s" % (WINDOW_INSIDE, me.move_to_cell(ip(WINDOW_INSIDE))))
        st["step"], st["t"] = 6, now
    elif s == 6 and el > 3:
        _, clients = worlds()
        me = mine_on(clients[0], st)[0]
        say(st, "client order FaceCell(40,15): %s" % me.face_cell(ip((40, 15))))
        st["step"], st["t"] = 7, now
    elif s == 7 and el > 4:
        st["after_ok"] = report(st, "AFTER", EXPECT_AFTER)
        shot(st, "after")
        st["step"], st["t"] = 8, now
    elif s == 8 and el > 2:
        report(st, "AFTER (repeat)", EXPECT_AFTER)
        st["step"] = 99
    elif s == 99:
        unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).editor_request_end_play()
        for c in ["squad.Bot 1", "squad.DeployTime -1", "squad.VisionFlashDebug 0"]:
            cvar(c)
        set_half_angle(80)
        say(st, "done; cvars and WindowViewHalfAngle restored. BEFORE=%s AFTER=%s" % (st.get("before_ok"), st.get("after_ok")))
        with open(LOG, "w") as f:
            f.write("\n".join(st["log"]) + "\n")
        unreal.unregister_slate_post_tick_callback(st["handle"])
        st["step"] = 100


state = {"step": 0, "t0": time.time(), "t": 0.0, "log": [], "handle": None}
state["handle"] = unreal.register_slate_post_tick_callback(lambda dt, st=state: tick(dt, st))
unreal.log("WINDOW_TEST registered")
