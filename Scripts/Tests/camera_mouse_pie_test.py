"""Networked PIE test of the mouse camera controls and the command wheel key (GDD 13, 13.2).

    Right mouse held + dragged  -> camera pans, no right click
    Middle mouse held + dragged -> camera turns
    Quick right click on an injured ally -> context menu (camera still)
    Left Ctrl held, let go on the Ping slice -> Ping (the team's plan gains one on client and server)
    Left Ctrl tap               -> Ping (skipped when frames are too slow for a press under 0.25 s)
    Left Ctrl + Left click on a downed ally (cursor in the wheel's centre) -> a selected soldier drags it, every world

Runs in the full editor in Play As Client mode (dedicated server + 2 clients, the project's PIE default):
    UnrealEditor.exe Unreal.uproject -ExecCmds="py <repo>/Scripts/Tests/camera_mouse_pie_test.py"
        -ini:EditorPerProjectUserSettings:[/Script/UnrealEd.EditorPerformanceSettings]:bThrottleCPUWhenNotForeground=False
The -ini switch keeps a background editor from throttling to ~3 fps; at that rate (or on a loaded machine) no Ctrl tap
can be shorter than the 0.25 s Ping limit, and the tap check is skipped.

Buttons go in through ASquadPlayerController::DebugInputKey on CLIENT 0 (the same input path a real press takes); the
cursor is moved with set_mouse_location, which moves the real OS cursor over client 0's window for a few seconds.
Setup (injure / teleport) happens on the SERVER world. Writes Saved/Logs/camera_mouse_pie_test.txt and restores
squad.DeployTime.
"""
import math
import time
import unreal

LOG = unreal.Paths.project_saved_dir() + "Logs/camera_mouse_pie_test.txt"


def key(name):
    k = unreal.Key()
    k.import_text(name)
    return k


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


def squad_soldiers(world, team, squad_id):
    out = [s for s in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Soldier)
           if enum_name(s.get_editor_property("team")) == team and s.get_editor_property("squad_id") == squad_id]
    return sorted(out, key=lambda s: s.get_squad_number())


def server_pc_for(server, client_pc):
    name = client_pc.player_state.get_player_name() if client_pc.player_state else ""
    for pc in unreal.GameplayStatics.get_all_actors_of_class(server, unreal.SquadPlayerController):
        if pc.player_state and pc.player_state.get_player_name() == name:
            return pc
    return None


def say(st, text):
    st["log"].append("[%5.1f] %s" % (time.time() - st["t0"], text))
    unreal.log("CAMMOUSE_TEST " + text)


def check(st, label, ok, detail=""):
    say(st, "  %-4s %s %s" % ("ok" if ok else "FAIL", label, detail))
    if not ok:
        st["fails"] += 1


def press(st, name, down):
    st["pc"].debug_input_key(key(name), down)


def warp(st, x, y):
    st["pc"].set_mouse_location(int(x), int(y))


def cam_state(st):
    cam = st["pc"].get_controlled_pawn()
    loc = cam.get_actor_location()
    return loc, cam.get_actor_rotation().yaw


def scenario(st):
    """A generator: yields the seconds to wait before its next step."""
    pc = st["pc"]
    vx, vy = st["viewport"]
    cx, cy = vx * 0.5, vy * 0.45
    server, clients = worlds()

    # ---- 1. Right drag pans the camera; it is not a right click.
    warp(st, cx, cy)
    yield 0.3
    loc0, yaw0 = cam_state(st)
    say(st, "mouse at %s, camera %s yaw %.1f" % (pc.get_mouse_position(), loc0, yaw0))
    warp(st, cx, cy)
    press(st, "RightMouseButton", True)
    yield 0.1
    for i in range(1, 9):
        warp(st, cx + 25 * i, cy + 10 * i)
        yield 0.05
    press(st, "RightMouseButton", False)
    yield 0.5
    loc1, yaw1 = cam_state(st)
    moved = math.hypot(loc1.x - loc0.x, loc1.y - loc0.y)
    check(st, "right drag pans the camera", moved > 150, "(moved %.0f cm)" % moved)
    check(st, "right drag keeps the yaw", abs(yaw1 - yaw0) < 0.5, "(yaw %.1f -> %.1f)" % (yaw0, yaw1))
    check(st, "right drag opens no context menu", not pc.is_context_menu_open())

    # ---- 2. Middle drag turns the camera (0.3 deg / px: 150 px = 45 deg) and leaves it in place.
    warp(st, cx, cy)
    yield 0.3
    loc0, yaw0 = cam_state(st)
    press(st, "MiddleMouseButton", True)
    yield 0.1
    for i in range(1, 7):
        warp(st, cx + 25 * i, cy)
        yield 0.05
    press(st, "MiddleMouseButton", False)
    yield 0.5
    loc1, yaw1 = cam_state(st)
    turned = (yaw1 - yaw0 + 540.0) % 360.0 - 180.0
    check(st, "middle drag turns the camera", 30.0 < turned < 60.0, "(turned %.1f deg)" % turned)
    check(st, "middle drag does not pan", math.hypot(loc1.x - loc0.x, loc1.y - loc0.y) < 5.0)

    # ---- 3. A quick right click on an injured ally opens the context menu, camera still.
    team, squad = st["team"], st["squad"]
    s_srv = squad_soldiers(server, team, squad)
    if not s_srv[1].is_injured():
        s_srv[1].debug_injure()
    yield 1.5
    s_cli = squad_soldiers(clients[0], team, squad)
    # Bring the camera over the injured soldier so it is on screen.
    cam = pc.get_controlled_pawn()
    target = s_cli[1].get_actor_location()
    cam.set_actor_location(unreal.Vector(target.x, target.y, cam.get_actor_location().z), False, False)
    yield 1.0
    screen = pc.project_world_location_to_screen(target, False)
    sx, sy = (screen.x, screen.y) if hasattr(screen, "x") else (screen[0], screen[1])
    warp(st, sx, sy)
    yield 0.2
    loc0, _ = cam_state(st)
    warp(st, sx, sy)
    press(st, "RightMouseButton", True)
    yield 0.05
    warp(st, sx, sy)
    press(st, "RightMouseButton", False)
    yield 0.4
    loc1, _ = cam_state(st)
    check(st, "quick right click on injured ally opens the context menu", pc.is_context_menu_open(),
          "(soldier 2 at screen %.0f,%.0f; mouse %s)" % (sx, sy, pc.get_mouse_position()))
    check(st, "quick right click does not pan", math.hypot(loc1.x - loc0.x, loc1.y - loc0.y) < 5.0)
    pc.close_context_menu()
    yield 0.6  # Ping rate limit.

    # ---- 4a. Hold Left Ctrl, move onto the Ping slice, let go: a ping on the client and the server.
    # Slice 1 (Ping) covers 50 deg clockwise from the top whether the wheel has 4, 9 or 10 slices.
    spc = server_pc_for(server, pc)
    before = (pc.get_ping_count(), spc.get_ping_count() if spc else -2)
    warp(st, cx, cy)
    yield 0.2
    warp(st, cx, cy)
    press(st, "LeftControl", True)
    yield 0.5
    for i in range(1, 4):
        warp(st, cx + 50 * i * 0.766, cy - 50 * i * 0.643)
        yield 0.1
    yield 0.3
    press(st, "LeftControl", False)
    for _ in range(12):  # Up to 3 s for the ping to replicate back to the client (slow frames + lag emulation).
        yield 0.25
        if pc.get_ping_count() > before[0]:
            break
    after = (pc.get_ping_count(), spc.get_ping_count() if spc else -2)
    check(st, "Left Ctrl wheel: let go on Ping pings (client)", after[0] == before[0] + 1, "(pings %d -> %d)" % (before[0], after[0]))
    check(st, "Left Ctrl wheel: let go on Ping pings (server)", after[1] == before[1] + 1, "(pings %d -> %d)" % (before[1], after[1]))

    # ---- 4b. A Left Ctrl tap pings too, but only when frames are short enough for a press under 0.25 s.
    t = time.time()
    yield 0.0
    frame = time.time() - t
    if frame > 0.1:
        say(st, "  SKIP Left Ctrl tap pings (frames take %.2f s here: no press can be shorter than 0.25 s)" % frame)
    else:
        before = after
        warp(st, cx, cy)
        yield 0.6  # Ping rate limit.
        warp(st, cx, cy)
        press(st, "LeftControl", True)
        yield 0.0
        press(st, "LeftControl", False)
        yield 1.0
        after = (pc.get_ping_count(), spc.get_ping_count() if spc else -2)
        check(st, "Left Ctrl tap pings (client)", after[0] == before[0] + 1, "(pings %d -> %d)" % (before[0], after[0]))
        check(st, "Left Ctrl tap pings (server)", after[1] == before[1] + 1, "(pings %d -> %d)" % (before[1], after[1]))

    # ---- 5. Ctrl + Left click on the downed ally (wheel's centre) starts a drag, on every world.
    grid = unreal.GameplayStatics.get_actor_of_class(server, unreal.GridManager)
    cell = grid.world_to_cell(s_srv[1].get_actor_location())
    placed = False
    if s_srv[0].get_distance_to(s_srv[1]) > 110.0:
        for dx, dy in [(1, 0), (-1, 0), (0, 1), (0, -1)]:
            if s_srv[0].debug_teleport_to(unreal.IntPoint(cell.x + dx, cell.y + dy)):
                placed = True
                break
    else:
        placed = True
    say(st, "soldier 1 next to soldier 2 at %s: %s" % (cell, placed))
    yield 2.0
    s_cli = squad_soldiers(clients[0], team, squad)
    pc.select_soldier(s_cli[0])
    pings0 = pc.get_ping_count()
    target = s_cli[1].get_actor_location()
    screen = pc.project_world_location_to_screen(target, False)
    sx, sy = (screen.x, screen.y) if hasattr(screen, "x") else (screen[0], screen[1])
    warp(st, sx, sy)
    yield 0.2
    warp(st, sx, sy)
    press(st, "LeftControl", True)
    yield 0.4  # Longer than a tap: the wheel is open.
    warp(st, sx, sy)
    press(st, "LeftMouseButton", True)
    yield 0.05
    press(st, "LeftMouseButton", False)
    yield 0.05
    press(st, "LeftControl", False)
    yield 1.5
    for tag, w in [("SERVER", server)] + [("CLIENT%d" % i, c) for i, c in enumerate(clients)]:
        ss = squad_soldiers(w, team, squad)
        check(st, "Ctrl + Left click drags the downed ally (%s)" % tag, ss[1].is_being_dragged())
    # Pings expire after 6 s, so the count may fall; it must not rise.
    check(st, "Ctrl + Left click sent no ping", pc.get_ping_count() <= pings0, "(pings %d -> %d)" % (pings0, pc.get_ping_count()))


def tick(dt, st):
    try:
        step(st)
    except Exception as e:  # Keep going: a broken step must not leave PIE running forever.
        st["log"].append("EXCEPTION in step %d: %s" % (st["step"], e))
        st["fails"] += 1
        st["step"] = 99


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
        if now - st["t"] > 90:
            say(st, "TIMEOUT waiting for PIE")
            st["fails"] += 1
            st["step"] = 99
            return
        if not server or len(clients) < 2:
            return
        pc = unreal.GameplayStatics.get_player_controller(clients[0], 0)
        if not isinstance(pc, unreal.SquadPlayerController) or not pc.get_controlled_pawn():
            return
        team, squad = enum_name(pc.get_editor_property("player_team")), pc.get_editor_property("player_squad_id")
        if team == "NONE" or len(squad_soldiers(clients[0], team, squad)) < 4 or len(squad_soldiers(server, team, squad)) < 4:
            return
        st["pc"], st["team"], st["squad"] = pc, team, squad
        st["viewport"] = pc.get_viewport_size()
        say(st, "client0 commands %s squad %d, viewport %s" % (team, squad, st["viewport"]))
        st["gen"] = scenario(st)
        st["step"], st["t"] = 2, now + 3.0
    elif s == 2:
        if now < st["t"]:
            return
        try:
            st["t"] = now + next(st["gen"])
        except StopIteration:
            st["step"] = 99
    elif s == 99:
        unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).editor_request_end_play()
        unreal.SystemLibrary.execute_console_command(None, "squad.DeployTime -1")
        say(st, "RESULT %s (%d failing checks); squad.DeployTime -1 restored" % ("PASS" if st["fails"] == 0 else "FAIL", st["fails"]))
        with open(LOG, "w") as f:
            f.write("\n".join(st["log"]) + "\n")
        unreal.unregister_slate_post_tick_callback(st["handle"])
        st["step"] = 100


state = {"step": 0, "t0": time.time(), "t": 0.0, "log": [], "handle": None, "fails": 0}
state["handle"] = unreal.register_slate_post_tick_callback(lambda dt, st=state: tick(dt, st))
unreal.log("CAMMOUSE_TEST registered")
