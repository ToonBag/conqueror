"""Networked PIE test of last-seen enemy ghosts (GDD 9.3): an enemy walks out of sight; client 0 must show a ghost
at the last seen pose that holds ~1 s, fades and disappears, while the real soldier stays hidden.

Runs in the full editor in Play As Client mode (dedicated server + 2 clients, the project's PIE default):
    UnrealEditor.exe Unreal.uproject -ExecCmds="py C:/.../Scripts/Tests/ghost_pie_test.py"

Setup on the SERVER world (debug teleports, hold fire so nobody shoots, bots off); the result is read on the CLIENT
worlds. Builds M_EnemyGhost first if it is missing. Writes Saved/Logs/ghost_pie_test.txt and a client screenshot
(HighResShot) while the ghost shows. Restores squad.Bot / squad.DeployTime afterwards.
"""
import os
import time
import unreal

SAVED = unreal.Paths.project_saved_dir()
LOG = SAVED + "Logs/ghost_pie_test.txt"
HERE = os.path.join(unreal.Paths.project_dir(), "Scripts")

if not unreal.EditorAssetLibrary.does_asset_exist("/Game/Materials/M_EnemyGhost"):
    exec(open(os.path.join(HERE, "Materials", "build_ghost_material.py")).read())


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


def same(world, ref):
    """The copy of soldier ref (another world's) in world."""
    for s in soldiers(world):
        if s.get_name() == ref.get_name():
            return s
    return None


def hidden(actor):
    try:
        return actor.get_editor_property("hidden")
    except Exception:
        return "?"


def ghosts(world):
    return list(unreal.GameplayStatics.get_all_actors_of_class(world, unreal.SoldierGhost))


def say(st, text):
    st["log"].append("[%6.2f] %s" % (time.time() - st["t0"], text))
    unreal.log("GHOST_TEST " + text)


def tick(dt, st):
    try:
        step(st)
    except Exception as e:
        say(st, "EXCEPTION in step %s: %s" % (st["step"], e))
        st["step"] = 99


def step(st):
    now = time.time()
    s = st["step"]
    if s == 0:
        if unreal.EditorLevelLibrary.get_editor_world() is None or now - st["t0"] < 15:
            return
        for cmd in ("squad.Bot 0", "squad.DeployTime 0", "squad.SquadsPerTeam 1"):
            unreal.SystemLibrary.execute_console_command(None, cmd)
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
        team = enum_name(pc.get_editor_property("player_team"))
        mine = sorted([x for x in soldiers(server) if enum_name(x.get_editor_property("team")) == team],
                      key=lambda x: x.get_name())
        enemy = sorted([x for x in soldiers(server) if enum_name(x.get_editor_property("team")) != team],
                       key=lambda x: x.get_name())
        say(st, "client0 team %s: %d own, %d enemy soldiers on server" % (team, len(mine), len(enemy)))
        for x in soldiers(server):
            x.order_hold_fire(True)
        st.update(client=clients[0], server=server, mine=mine, enemy=enemy, viewer=mine[0], target=enemy[0])
        # Gather the viewer's team on its first soldier's cell neighbours, so one spot decides sight.
        c = mine[0].get_current_cell()
        for i, x in enumerate(mine[1:]):
            x.debug_teleport_to(unreal.IntPoint(c.x + 1 + i, c.y))
        # The other enemies far out of the way: the far corner of the target's side.
        st["cands"] = [unreal.IntPoint(c.x + dx, c.y + dy) for dy in range(-16, 17, 2) for dx in range(-16, 17, 2)
                       if 36 <= dx * dx + dy * dy <= 256]
        st["seen"], st["hidden"] = [], []
        st["step"], st["t"], st["i"] = 2, now, 0
    elif s == 2:
        # Probe sight cell by cell: teleport the target, give the server ~0.35 s to spot it.
        if now - st["t"] < 0.35:
            return
        tgt = st["target"]
        if st["i"] > 0:
            cell = st["cands"][st["i"] - 1]
            if tgt.get_current_cell() == cell:
                (st["seen"] if tgt.is_spotted_by_enemy() else st["hidden"]).append(cell)
        if st["i"] >= len(st["cands"]):
            pick(st)
            return
        tgt.debug_teleport_to(st["cands"][st["i"]])
        st["i"] += 1
        st["t"] = now
    elif s == 3:
        if now - st["t"] > 2.5:  # Client has drawn the target in view.
            ct = same(st["client"], st["target"])
            say(st, "target at %s: server spotted=%s, client hidden=%s" % (
                st["v"], st["target"].is_spotted_by_enemy(), hidden(ct)))
            ok = st["target"].move_to_cell(st["h"])
            say(st, "server: target walks %s -> %s (move returned %s)" % (st["v"], st["h"], ok))
            st["step"], st["t"], st["g0"], st["shot"] = 4, now, None, False
    elif s == 4:
        ct = same(st["client"], st["target"])
        gs = ghosts(st["client"])
        if gs and st["g0"] is None:
            st["g0"] = now
            # Centre client 0's RTS camera on the ghost for the screenshot.
            cam = unreal.GameplayStatics.get_player_controller(st["client"], 0).get_view_target()
            loc, gl = cam.get_actor_location(), gs[0].get_actor_location()
            cam.set_actor_location(unreal.Vector(gl.x, gl.y, loc.z), False, False)
            say(st, "GHOST appeared on client0 at %s (real soldier hidden=%s, actor at %s)" % (
                gs[0].get_actor_location(), hidden(ct), ct.get_actor_location()))
        for g in gs:
            say(st, "  ghost age %.2f opacity %.3f at %s; real hidden=%s at %s" % (
                g.get_age(), g.get_current_opacity(), g.get_actor_location(), hidden(ct), ct.get_actor_location()))
        if st["g0"] is not None and not st["shot"] and now - st["g0"] > 0.3:
            unreal.SystemLibrary.execute_console_command(st["client"], "HighResShot 1")
            st["shot"] = True
            say(st, "client0 HighResShot taken")
        if st["g0"] is not None and not gs:
            say(st, "GHOST gone after %.2f s; client1 ghosts: %d; server ghosts: %d" % (
                now - st["g0"], len(ghosts(worlds()[1][1])), len(ghosts(st["server"]))))
            st["step"] = 99
        elif now - st["t"] > 10:
            say(st, "TIMEOUT: ghost %s" % ("never appeared" if st["g0"] is None else "never faded"))
            st["step"] = 99
    elif s == 99:
        unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).editor_request_end_play()
        for cmd in ("squad.Bot 1", "squad.DeployTime -1"):
            unreal.SystemLibrary.execute_console_command(None, cmd)
        say(st, "done; squad.Bot 1, squad.DeployTime -1 restored")
        with open(LOG, "w") as f:
            f.write("\n".join(st["log"]) + "\n")
        unreal.unregister_slate_post_tick_callback(st["handle"])
        st["step"] = 100


def pick(st):
    """A seen cell with a hidden cell 3-6 cells away: the walk crosses out of sight."""
    say(st, "probe: %d seen, %d hidden cells" % (len(st["seen"]), len(st["hidden"])))
    best = None
    for v in st["seen"]:
        for h in st["hidden"]:
            d = abs(v.x - h.x) + abs(v.y - h.y)
            if 3 <= d <= 6 and (best is None or d < best[0]):
                best = (d, v, h)
    if not best:
        say(st, "no seen/hidden pair found")
        st["step"] = 99
        return
    _, st["v"], st["h"] = best
    st["target"].debug_teleport_to(st["v"])
    st["step"], st["t"] = 3, time.time()


state = {"step": 0, "t0": time.time(), "t": 0.0, "log": [], "handle": None}
state["handle"] = unreal.register_slate_post_tick_callback(lambda dt, st=state: tick(dt, st))
unreal.log("GHOST_TEST registered")
