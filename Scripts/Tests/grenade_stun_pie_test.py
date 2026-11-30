"""Networked PIE test of distance-scaled grenade stuns (GDD 7.1): 10 s on the blast point down to 3 s at 2.5 m.

Runs in the full editor in Play As Client mode (dedicated server + 2 clients, the project's PIE default) on Farmstead:
    UnrealEditor.exe Unreal.uproject -ExecCmds="py C:/<repo>/Scripts/Tests/grenade_stun_pie_test.py"

Setup on the SERVER world (teleports along Farmstead's open +X lane), throws ordered on CLIENT 0's soldier (as a
player would), stun read on every world. The server also logs "LogSquadGrenade: Blast (grenade) at X m: ..." per
victim. Writes Saved/Logs/grenade_stun_pie_test.txt. Restores squad.DeployTime afterwards.
"""
import time
import unreal

LOG = unreal.Paths.project_saved_dir() + "Logs/grenade_stun_pie_test.txt"
THROWER_CELL = (39, 5)
MAX_S, MIN_S, RADIUS = 10.0, 3.0, 2.5
# Each throw: aim point as an offset in metres from the centre of cell (46,5), and the cells for soldiers 2-4.
THROWS = [
    ((0.0, 0.0), [(46, 5), (47, 5), (48, 6)]),   # 0 m (kill roll), 1 m, 2.24 m
    ((0.5, 0.0), [(46, 5), (47, 6), (47, 7)]),   # 0.5 m (kill roll), 1.12 m, 2.06 m
    ((0.0, 0.0), [(47, 6), (48, 5), (44, 6)]),   # 1.41 m, 2 m, 2.24 m
]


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


def squad(world, team, squad_id):
    out = [s for s in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Soldier)
           if enum_name(s.get_editor_property("team")) == team and s.get_editor_property("squad_id") == squad_id]
    return sorted(out, key=lambda s: s.get_squad_number())


def say(st, text):
    st["log"].append("[%5.1f] %s" % (time.time() - st["t0"], text))
    unreal.log("STUN_TEST " + text)


def expected(m):
    return MAX_S + (MIN_S - MAX_S) * min(max(m / RADIUS, 0.0), 1.0)


def tick(dt, st):
    try:
        step(st)
    except Exception as e:  # Never leave PIE running.
        st["log"].append("EXCEPTION in step %d: %s" % (st["step"], e))
        st["step"] = 99


def all_worlds_line(st, label):
    server, clients = worlds()
    for tag, w in [("SERVER", server)] + [("CLIENT%d" % i, c) for i, c in enumerate(clients)]:
        parts = []
        for s in squad(w, st["team"], st["squad"]):
            c = s.get_current_cell()
            parts.append("%d(%d,%d) %s stun=%.2f" % (s.get_squad_number(), c.x, c.y,
                                                    enum_name(s.get_health_state()), s.get_stun_remaining()))
        say(st, "%s %s: %s" % (label, tag, " | ".join(parts)))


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
        if not server or len(clients) < 2:
            return
        pc = unreal.GameplayStatics.get_player_controller(clients[0], 0)
        if not isinstance(pc, unreal.SquadPlayerController) or now - st["t"] < 8:
            return
        st["team"] = enum_name(pc.get_editor_property("player_team"))
        st["squad"] = pc.get_editor_property("player_squad_id")
        say(st, "client0 commands %s squad %d" % (st["team"], st["squad"]))
        st["throw"] = 0
        st["step"], st["t"] = 2, now
    elif s == 2:
        # Setup for the next throw on the SERVER, once nobody is stunned (idempotent: teleports are absolute).
        server, _ = worlds()
        srv = squad(server, st["team"], st["squad"])
        if any(x.get_stun_remaining() > 0 for x in srv) and now - st["t"] < 15:
            return
        if st["throw"] >= len(THROWS) or sum(1 for x in srv if not x.is_dead()) < 4:
            st["step"] = 99
            return
        _, cells = THROWS[st["throw"]]
        srv[0].debug_teleport_to(unreal.IntPoint(*THROWER_CELL))
        for x, c in zip(srv[1:], cells):
            ok = x.debug_teleport_to(unreal.IntPoint(*c))
            if not ok:
                say(st, "teleport of soldier %d to %s refused" % (x.get_squad_number(), c))
        st["step"], st["t"] = 3, now
    elif s == 3 and now - st["t"] > 1.5:
        server, clients = worlds()
        grid = unreal.GameplayStatics.get_all_actors_of_class(server, unreal.GridManager)[0]
        centre = grid.cell_to_world(unreal.IntPoint(46, 5))
        (ox, oy), cells = THROWS[st["throw"]]
        aim = unreal.Vector(centre.x + ox * 100.0, centre.y + oy * 100.0, centre.z)
        st["aim"] = aim
        srv = squad(server, st["team"], st["squad"])
        for x in srv[1:]:
            loc = x.get_actor_location()
            m = ((loc.x - aim.x) ** 2 + (loc.y - aim.y) ** 2) ** 0.5 / 100.0
            say(st, "throw %d: soldier %d at %.2f m from the aim point -> expect %.2f s" % (
                st["throw"] + 1, x.get_squad_number(), m, expected(m)))
        thrower = squad(clients[0], st["team"], st["squad"])[0]
        ok = thrower.throw_grenade_at_point(aim)
        say(st, "client0: soldier 1 throw at (%.0f,%.0f) returned %s, status '%s'" % (aim.x, aim.y, ok, thrower.get_status_message()))
        st["peak"] = {}
        st["step"], st["t"] = 4, now
    elif s == 4:
        # Wait for the blast on the server, then sample every world right away and again 1 s later.
        server, _ = worlds()
        srv = squad(server, st["team"], st["squad"])
        if any(x.get_stun_remaining() > 0 or x.is_dead() for x in srv[1:]):
            all_worlds_line(st, "throw %d just after blast" % (st["throw"] + 1))
            st["step"], st["t"] = 5, now
        elif now - st["t"] > 12:
            say(st, "no blast effect seen after 12 s")
            st["throw"] += 1
            st["step"], st["t"] = 2, now
    elif s == 5 and now - st["t"] > 1.0:
        all_worlds_line(st, "throw %d +1 s" % (st["throw"] + 1))
        st["throw"] += 1
        st["step"], st["t"] = 2, now
    elif s == 99:
        unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).editor_request_end_play()
        unreal.SystemLibrary.execute_console_command(None, "squad.DeployTime -1")
        say(st, "done; squad.DeployTime -1 restored")
        with open(LOG, "w") as f:
            f.write("\n".join(st["log"]) + "\n")
        unreal.unregister_slate_post_tick_callback(st["handle"])
        st["step"] = 100


state = {"step": 0, "t0": time.time(), "t": 0.0, "log": [], "handle": None}
state["handle"] = unreal.register_slate_post_tick_callback(lambda dt, st=state: tick(dt, st))
