"""Networked PIE test: a soldier lying prone at a window spots an approaching enemy first (GDD 9.3).

Runs in the full editor on Farmstead in Play As Client mode (dedicated server + 2 clients, the project's PIE default):
    UnrealEditor.exe Unreal.uproject Farmstead -ExecCmds="py C:/.../Scripts/Tests/window_peek_pie_test.py"

Setup on the SERVER world with the debug hooks (other soldiers killed, A and B teleported); A's stance and facing are
ordered from client 0's world, B's hold-fire from client 1's, as players would. B (standing) then walks the line out
from the window towards it in teleport steps; at each step the test records who sees whom on the server and the
replicated spotted flags on every world. Writes Saved/Logs/window_peek_pie_test.txt and restores the cvars it sets.
"""
import time
import unreal

LOG = unreal.Paths.project_saved_dir() + "Logs/window_peek_pie_test.txt"
DISTANCES = [24, 18, 14, 12, 11, 10, 8, 6, 4, 3]  # B's distance from A (cells) along the line out of the window
STEP_WAIT = 1.2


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


def soldiers(world):
    return list(unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Soldier))


def same(world, s):
    """The copy of soldier s (from another world) in this world."""
    for o in soldiers(world):
        if o.get_editor_property("team") == s.get_editor_property("team") and \
                o.get_editor_property("squad_id") == s.get_editor_property("squad_id") and \
                o.get_squad_number() == s.get_squad_number():
            return o
    return None


def cover_at(grid, cell):
    r = grid.get_cover_type_at(cell)
    if isinstance(r, tuple):
        return enum_name(r[0]), bool(r[1])
    return enum_name(r), False


def find_window(grid):
    """A window cell with open ground on both sides across the wall and a clear run of open cells outwards."""
    nx, ny = grid.get_editor_property("grid_size_x"), grid.get_editor_property("grid_size_y")
    best = None
    for x in range(2, nx - 2):
        for y in range(2, ny - 2):
            t, full = cover_at(grid, unreal.IntPoint(x, y))
            if t != "WINDOW" or full:
                continue
            for d in [(1, 0), (-1, 0), (0, 1), (0, -1)]:
                inside = unreal.IntPoint(x + d[0], y + d[1])
                if cover_at(grid, inside)[0] != "NONE":
                    continue
                run = 0
                for k in range(1, 26):
                    c = unreal.IntPoint(x - d[0] * k, y - d[1] * k)
                    if not grid.is_in_bounds(c) or cover_at(grid, c)[0] != "NONE":
                        break
                    run = k
                if run >= 12 and (best is None or run > best[2]):
                    best = ((x, y), d, run)
    return best


def say(st, text):
    st["log"].append("[%5.1f] %s" % (time.time() - st["t0"], text))
    unreal.log("WINDOW_PEEK_TEST " + text)


def tick(dt, st):
    try:
        step(st)
    except Exception as e:  # A broken step must not leave PIE running forever.
        st["log"].append("EXCEPTION in step %d: %s" % (st["step"], e))
        st["step"] = 98


def record(st, label):
    server, clients = worlds()
    a, b = st["a"], st["b"]
    sa, sb = same(server, a), same(server, b)
    ca, cb = sa.get_current_cell(), sb.get_current_cell()
    dist = ((ca.x - cb.x) ** 2 + (ca.y - cb.y) ** 2) ** 0.5
    line = "%s A=(%d,%d) B=(%d,%d) dist=%.1f | SERVER A_sees_B=%s B_sees_A=%s A.stance=%s A.peek=%s A.spotted=%s B.spotted=%s A.ammo=%s A.status='%s' A.dead=%s B.dead=%s B.health=%s" % (
        label, ca.x, ca.y, cb.x, cb.y, dist, sa.can_see_soldier(sb), sb.can_see_soldier(sa), enum_name(sa.get_stance()), sa.is_peeking_through_window(),
        sa.is_spotted_by_enemy(), sb.is_spotted_by_enemy(), sa.get_magazine_ammo(), sa.get_status_message(),
        sa.is_dead(), sb.is_dead(), enum_name(sb.get_health_state()))
    for i, c in enumerate(clients):
        xa, xb = same(c, a), same(c, b)
        line += " | CLIENT%d A.peek=%s A.spotted=%s B.spotted=%s" % (
            i, xa.is_peeking_through_window(), xa.is_spotted_by_enemy(), xb.is_spotted_by_enemy())
    say(st, line)
    return dist, sa.can_see_soldier(sb), sb.can_see_soldier(sa)


def step(st):
    now = time.time()
    s = st["step"]
    if s == 0:
        if unreal.EditorLevelLibrary.get_editor_world() is None or now - st["t0"] < 15:
            return
        for cmd in ["squad.DeployTime 0", "squad.Bot 0", "squad.MinPlayers 2"]:
            unreal.SystemLibrary.execute_console_command(None, cmd)
        unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).editor_request_begin_play()
        say(st, "PIE requested")
        st["step"], st["t"] = 1, now
    elif s == 1:
        server, clients = worlds()
        if server is None or len(clients) < 2 or now - st["t"] < 8:
            if now - st["t"] > 90:
                say(st, "PIE never came up")
                st["step"] = 98
            return
        pcs = [unreal.GameplayStatics.get_player_controller(c, 0) for c in clients]
        if not all(isinstance(p, unreal.SquadPlayerController) for p in pcs):
            return
        st["pcs"] = pcs
        grid = unreal.GameplayStatics.get_actor_of_class(server, unreal.GridManager)
        found = find_window(grid)
        if not found:
            say(st, "No usable window on this map")
            st["step"] = 98
            return
        (wx, wy), d, run = found
        st["window"], st["dir"], st["run"] = (wx, wy), d, run
        # One soldier per team, picked on the server (the controllers' team / squad aren't replicated to clients).
        all_s = soldiers(server)
        teams = sorted(set(enum_name(x.get_editor_property("team")) for x in all_s))
        say(st, "window=(%d,%d) inside dir=%s clear run=%d  teams=%s" % (wx, wy, d, run, teams))
        a = sorted([x for x in all_s if enum_name(x.get_editor_property("team")) == teams[0]],
                   key=lambda x: (x.get_editor_property("squad_id"), x.get_squad_number()))
        b = sorted([x for x in all_s if enum_name(x.get_editor_property("team")) == teams[1]],
                   key=lambda x: (x.get_editor_property("squad_id"), x.get_squad_number()))
        st["a"], st["b"] = a[0], b[0]
        for x in all_s:
            if x not in (st["a"], st["b"]) and not x.is_dead():
                x.debug_kill()
        st["a"].debug_teleport_to(unreal.IntPoint(wx + d[0], wy + d[1]))
        k0 = min(DISTANCES[0] - 1, run)
        st["b"].debug_teleport_to(unreal.IntPoint(wx - d[0] * k0, wy - d[1] * k0))
        st["step"], st["t"] = 2, now
    elif s == 2:
        if now - st["t"] < 1.5:
            return
        _, clients = worlds()
        wx, wy = st["window"]
        # Player orders from the clients. Each is sent from both clients' copies: the server only accepts the owner's.
        for c in clients:
            ca, cb = same(c, st["a"]), same(c, st["b"])
            ca.order_stance(unreal.SoldierStance.PRONE)
            ca.face_cell(unreal.IntPoint(wx, wy))
            cb.order_hold_fire(True)
        say(st, "client orders: A prone + face window; B hold fire")
        st["step"], st["t"], st["i"] = 3, now, 0
    elif s == 3:
        if now - st["t"] < 3.0:
            return
        record(st, "baseline")
        st["step"], st["t"] = 4, now
    elif s == 4:
        if now - st["t"] < STEP_WAIT:
            return
        i = st["i"]
        dists = [x for x in DISTANCES if x - 1 <= st["run"]]
        if i > 0:
            dist, a_sees, b_sees = record(st, "B at %d" % dists[i - 1])
            if a_sees and st.get("a_first") is None:
                st["a_first"] = dist
            if b_sees and st.get("b_first") is None:
                st["b_first"] = dist
        if i >= len(dists):
            st["step"] = 5
            return
        wx, wy = st["window"]
        d = st["dir"]
        k = dists[i] - 1  # A is one cell inside the window
        server, _ = worlds()
        same(server, st["b"]).debug_teleport_to(unreal.IntPoint(wx - d[0] * k, wy - d[1] * k))
        st["i"], st["t"] = i + 1, now
    elif s == 5:
        a_first, b_first = st.get("a_first"), st.get("b_first")
        say(st, "RESULT: A (prone at window) first sees B at %s m; B (standing) first sees A at %s m -> %s" % (
            a_first, b_first, "PASS" if a_first and (b_first is None or a_first > b_first) else "FAIL"))
        # Crouching ends the peek's concealment (braced on the sill): B should see A again from afar.
        _, clients = worlds()
        for c in clients:
            same(c, st["a"]).order_stance(unreal.SoldierStance.CROUCHED)
        same(worlds()[0], st["b"]).debug_teleport_to(unreal.IntPoint(
            st["window"][0] - st["dir"][0] * min(17, st["run"]), st["window"][1] - st["dir"][1] * min(17, st["run"])))
        st["step"], st["t"] = 6, now
    elif s == 6:
        if now - st["t"] < 2.5:
            return
        record(st, "A crouched, B far")
        st["step"] = 98
    elif s == 98:
        unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).editor_request_end_play()
        for cmd in ["squad.DeployTime 180", "squad.Bot 1", "squad.MinPlayers 1"]:
            unreal.SystemLibrary.execute_console_command(None, cmd)
        with open(LOG, "w") as f:
            f.write("\n".join(st["log"]) + "\n")
        unreal.log("WINDOW_PEEK_TEST done, log at " + LOG)
        unreal.unregister_slate_post_tick_callback(st["handle"])
        st["step"] = 99


_state = {"step": 0, "t0": time.time(), "log": []}
_state["handle"] = unreal.register_slate_post_tick_callback(lambda dt, st=_state: tick(dt, st))
