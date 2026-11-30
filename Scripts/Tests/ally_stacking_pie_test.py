"""Networked PIE test of allies sharing squares, stacked-fire stress and the grenade range ring (GDD v0.86).

Runs in the full editor in Play As Client mode (dedicated server + 2 clients, the project's PIE default) on Farmstead:
    UnrealEditor.exe Unreal.uproject -ExecCmds="py C:/<repo>/Scripts/Tests/ally_stacking_pie_test.py"

Setup on the SERVER world (teleports along Farmstead's open +X lane at Y=5); orders from CLIENT 0 (as a player);
results read on every world:
  1. Soldier 3 is ordered onto soldier 2's square (42,5): accepted, both end up there, spread apart (§10.2).
  2. Soldier 1 walks (38,5) -> (46,5) straight through that square (allies don't block).
  3. An enemy (client 1's soldier 1, holding fire) is put at (49,5); the stacked pair fires at it and gains stacked-fire
     stress, the unstacked soldiers 1 and 4 (also firing) don't (§8.2).
  4. Client 0 selects soldier 2 and a screenshot of the editor window is left for the grenade range ring (§13).
Writes Saved/Logs/ally_stacking_pie_test.txt. Restores squad.DeployTime afterwards.
"""
import time
import unreal

LOG = unreal.Paths.project_saved_dir() + "Logs/ally_stacking_pie_test.txt"
SETUP = [(38, 5), (42, 5), (44, 7), (44, 3)]
STACK = (42, 5)
WALK_TO = (46, 5)
ENEMY_CELL = (49, 5)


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
    unreal.log("STACK_TEST " + text)


def tick(dt, st):
    try:
        step(st)
    except Exception as e:  # Never leave PIE running.
        st["log"].append("EXCEPTION in step %d: %s" % (st["step"], e))
        st["step"] = 99


def all_worlds(st, label, team, squad_id):
    server, clients = worlds()
    for tag, w in [("SERVER", server)] + [("CLIENT%d" % i, c) for i, c in enumerate(clients)]:
        parts = []
        for s in squad(w, team, squad_id):
            c = s.get_current_cell()
            o = s.get_stack_offset()
            parts.append("%d(%d,%d) stack=%d off=(%.0f,%.0f) stress=%.1f %s" % (
                s.get_squad_number(), c.x, c.y, s.get_cell_stack_count(), o.x, o.y, s.get_stress(),
                enum_name(s.get_health_state())))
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
        pc0 = unreal.GameplayStatics.get_player_controller(clients[0], 0)
        pc1 = unreal.GameplayStatics.get_player_controller(clients[1], 0)
        if not isinstance(pc0, unreal.SquadPlayerController) or not isinstance(pc1, unreal.SquadPlayerController) or now - st["t"] < 8:
            return
        st["team"] = enum_name(pc0.get_editor_property("player_team"))
        st["squad"] = pc0.get_editor_property("player_squad_id")
        st["eteam"] = enum_name(pc1.get_editor_property("player_team"))
        st["esquad"] = pc1.get_editor_property("player_squad_id")
        say(st, "client0 commands %s squad %d; client1 %s squad %d" % (st["team"], st["squad"], st["eteam"], st["esquad"]))
        # Setup on the server (idempotent: teleports are absolute). The enemy waits far away, holding fire.
        srv = squad(server, st["team"], st["squad"])
        for x, c in zip(srv, SETUP):
            if not x.debug_teleport_to(unreal.IntPoint(*c)):
                say(st, "teleport of soldier %d to %s refused" % (x.get_squad_number(), c))
        for e in squad(server, st["eteam"], st["esquad"]):
            e.order_hold_fire(True)
        st["step"], st["t"] = 2, now
    elif s == 2 and now - st["t"] > 1.5:
        server, clients = worlds()
        all_worlds(st, "after setup", st["team"], st["squad"])
        s3 = squad(clients[0], st["team"], st["squad"])[2]
        ok = s3.move_to_cell(unreal.IntPoint(*STACK))
        say(st, "client0: soldier 3 move onto soldier 2's square %s returned %s, status '%s'" % (STACK, ok, s3.get_status_message()))
        st["step"], st["t"] = 3, now
    elif s == 3:
        server, _ = worlds()
        s3 = squad(server, st["team"], st["squad"])[2]
        c = s3.get_current_cell()
        if (c.x, c.y) == STACK and not s3.is_moving() or now - st["t"] > 8:
            say(st, "server: soldier 3 at (%d,%d) moving=%s after %.1f s" % (c.x, c.y, s3.is_moving(), now - st["t"]))
            st["step"], st["t"] = 4, now
    elif s == 4 and now - st["t"] > 1.0:
        server, clients = worlds()
        all_worlds(st, "stacked", st["team"], st["squad"])
        s1 = squad(clients[0], st["team"], st["squad"])[0]
        ok = s1.move_to_cell(unreal.IntPoint(*WALK_TO))
        say(st, "client0: soldier 1 move %s -> %s (through %s) returned %s" % (SETUP[0], WALK_TO, STACK, ok))
        st["visited"] = []
        st["step"], st["t"] = 5, now
    elif s == 5:
        server, _ = worlds()
        s1 = squad(server, st["team"], st["squad"])[0]
        c = s1.get_current_cell()
        if not st["visited"] or st["visited"][-1] != (c.x, c.y):
            st["visited"].append((c.x, c.y))
        if (c.x, c.y) == WALK_TO and not s1.is_moving() or now - st["t"] > 12:
            say(st, "server: soldier 1 cells %s; passed through %s: %s; arrived %s in %.1f s" % (
                st["visited"], STACK, STACK in st["visited"], (c.x, c.y) == WALK_TO, now - st["t"]))
            # Clear the firing lane: soldier 1 goes beside the lane, then bring the enemy in.
            srv = squad(server, st["team"], st["squad"])
            srv[0].debug_teleport_to(unreal.IntPoint(44, 7))
            enemy = squad(server, st["eteam"], st["esquad"])[0]
            say(st, "enemy teleport to %s: %s" % (ENEMY_CELL, enemy.debug_teleport_to(unreal.IntPoint(*ENEMY_CELL))))
            st["step"], st["t"] = 6, now
    elif s == 6 and now - st["t"] > 1.0:
        server, clients = worlds()
        all_worlds(st, "before fire", st["team"], st["squad"])
        enemy_c0 = squad(clients[0], st["eteam"], st["esquad"])[0]
        mine = squad(clients[0], st["team"], st["squad"])
        for x in mine:
            say(st, "client0: soldier %d attack -> %s" % (x.get_squad_number(), x.order_attack(enemy_c0)))
        st["samples"] = 0
        st["step"], st["t"] = 7, now
    elif s == 7 and now - st["t"] > 1.5 * (st["samples"] + 1):
        st["samples"] += 1
        all_worlds(st, "firing +%.1f s" % (now - st["t"]), st["team"], st["squad"])
        server, _ = worlds()
        enemy = squad(server, st["eteam"], st["esquad"])[0]
        say(st, "server: enemy %s" % enum_name(enemy.get_health_state()))
        if st["samples"] >= 6:
            st["step"], st["t"] = 8, now
    elif s == 8:
        server, clients = worlds()
        pc0 = unreal.GameplayStatics.get_player_controller(clients[0], 0)
        mine = squad(clients[0], st["team"], st["squad"])
        pc0.select_soldier(mine[1])
        pawn = pc0.get_controlled_pawn()
        if pawn:
            loc = mine[1].get_actor_location()
            pawn.set_actor_location(unreal.Vector(loc.x, loc.y, pawn.get_actor_location().z), False, True)
            arm = pawn.get_component_by_class(unreal.SpringArmComponent)
            if arm:
                arm.set_editor_property("target_arm_length", 3200.0)  # Zoomed out so the 10 m ring fits.
        say(st, "client0 selected soldier 2 (grenades %d); selected=%s" % (
            mine[1].get_grenades(), [x.get_squad_number() for x in pc0.get_selected_soldiers()]))
        st["step"], st["t"] = 9, now
    elif s == 9 and now - st["t"] > 2.0:
        # Leave the ring on screen for a screenshot taken from outside (PrintWindow on the editor window).
        with open(unreal.Paths.project_saved_dir() + "Logs/ally_stacking_ready.txt", "w") as f:
            f.write("ready\n")
        say(st, "ready for screenshot")
        st["step"], st["t"] = 10, now
    elif s == 10 and now - st["t"] > 12.0:
        st["step"] = 99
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
