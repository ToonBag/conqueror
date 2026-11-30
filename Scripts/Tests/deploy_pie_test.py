"""Networked PIE test of pre-deployment (GDD 10.7): supply hand-out, fitting, DZ lock, queued moves out of the DZ, READY and the hand-over.

Runs in the full editor in Play As Client mode (dedicated server + 2 clients, the project's PIE default):
    UnrealEditor.exe Unreal.uproject -ExecCmds="py C:/Users/toony/Projects/Unreal/Scripts/Tests/deploy_pie_test.py"
or from the editor console:  py "C:/Users/toony/Projects/Unreal/Scripts/Tests/deploy_pie_test.py"

Orders go through a CLIENT world's player controller (as a player would); results are read on every world.
Writes Saved/Logs/deploy_pie_test.txt. Restores squad.DeployTime afterwards.
"""
import time
import unreal

LOG = unreal.Paths.project_saved_dir() + "Logs/deploy_pie_test.txt"
DEPLOY_TIME = 45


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


def tick(dt, st):
    try:
        step(st)
    except Exception as e:  # Keep going: a broken step must not leave PIE running forever.
        st["log"].append("EXCEPTION in step %d: %s" % (st["step"], e))
        st["step"] = 99


def say(st, text):
    st["log"].append("[%5.1f] %s" % (time.time() - st["t0"], text))
    unreal.log("DEPLOY_TEST " + text)


def dump(st, label):
    server, clients = worlds()
    pc0 = st["pc"]
    team, squad = st["team"], st["squad"]
    say(st, "--- %s" % label)
    for tag, w in [("SERVER", server)] + [("CLIENT%d" % i, c) for i, c in enumerate(clients)]:
        gs = unreal.GameplayStatics.get_game_state(w)
        pc = unreal.GameplayStatics.get_player_controller(w, 0) if tag != "SERVER" else None
        line = "%s phase=%s left=%.1f" % (tag, enum_name(gs.get_phase()), gs.get_deployment_time_left())
        if pc:
            line += " team=%s squad=%d %s" % (enum_name(pc.get_editor_property("player_team")),
                                              pc.get_editor_property("player_squad_id"), pc.get_supply_summary())
            line += " deploy_moves=%s" % pc.get_deploy_move_summary()
        say(st, line)
        for s in squad_soldiers(w, team, squad):
            c = s.get_current_cell()
            say(st, "    %s%d (%d,%d) moving=%s %s %s" % (team[:2], s.get_squad_number(), c.x, c.y, s.is_moving(), s.get_kit_summary(), s.get_status_message()))
    crates = [p for p in unreal.GameplayStatics.get_all_actors_of_class(server, unreal.LootPile) if p.get_editor_property("supply_crate")]
    say(st, "    supply crates on server: %d" % len(crates))


def step(st):
    now = time.time()
    s = st["step"]
    if s == 0:
        if unreal.EditorLevelLibrary.get_editor_world() is None or now - st["t0"] < 15:
            return
        unreal.SystemLibrary.execute_console_command(None, "squad.DeployTime %d" % DEPLOY_TIME)
        unreal.SystemLibrary.execute_console_command(None, "squad.SquadsPerTeam 2")  # 2 squads: the pool has an SMG (0.6 x 2)
        unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).editor_request_begin_play()
        say(st, "PIE requested")
        st["step"], st["t"] = 1, now
    elif s == 1:
        server, clients = worlds()
        if now - st["t"] > 90:
            say(st, "TIMEOUT waiting for PIE")
            st["step"] = 99
            return
        if not server or len(clients) < 2:
            return
        gs = unreal.GameplayStatics.get_game_state(server)
        pc = unreal.GameplayStatics.get_player_controller(clients[0], 0)
        if not isinstance(pc, unreal.SquadPlayerController) or enum_name(gs.get_phase()) != "DEPLOYMENT" \
                or pc.get_supply_summary() == "no plan":
            return
        st["pc"], st["team"], st["squad"] = pc, enum_name(pc.get_editor_property("player_team")), pc.get_editor_property("player_squad_id")
        dump(st, "start of pre-deployment")
        # CO hands out to its own squad (client 0 is its team's only player, so its CO).
        for item in (unreal.SupplyItem.SUBMACHINE_GUN, unreal.SupplyItem.AMMO_PACK, unreal.SupplyItem.AMMO_PACK, unreal.SupplyItem.GRENADE):
            pc.assign_supply(item, st["squad"], 1)
        say(st, "client0: assigned SMG, 2 ammo packs, 1 grenade to own squad")
        st["step"], st["t"] = 2, now
    elif s == 2 and now - st["t"] > 3:
        dump(st, "after hand-out")
        sold = squad_soldiers(st["pc"].get_world(), st["team"], st["squad"])
        st["pc"].fit_supply(sold[1], unreal.SupplyItem.SUBMACHINE_GUN, 1)
        st["pc"].fit_supply(sold[2], unreal.SupplyItem.AMMO_PACK, 1)
        say(st, "client0: fitted SMG on soldier 2, ammo pack on soldier 3")
        st["step"], st["t"] = 3, now
    elif s == 3 and now - st["t"] > 3:
        dump(st, "after fitting")
        sold = squad_soldiers(st["pc"].get_world(), st["team"], st["squad"])
        c = sold[0].get_current_cell()
        target = unreal.IntPoint(c.x, c.y + 14 if st["team"] == "ALLIES" else c.y - 14)
        ok = sold[0].move_to_cell(target)
        c2 = sold[1].get_current_cell()
        target2 = unreal.IntPoint(c2.x, c2.y + 14 if st["team"] == "ALLIES" else c2.y - 14)
        ok2 = sold[1].move_to_cell(target2)
        st["start1"], st["target1"] = c, target
        say(st, "client0: soldiers 1 and 2 ordered outside the DZ: 1 (%d,%d)->(%d,%d) %s, 2 (%d,%d)->(%d,%d) %s" % (
            c.x, c.y, target.x, target.y, ok, c2.x, c2.y, target2.x, target2.y, ok2))
        st["step"], st["t"] = 4, now
    elif s == 4 and now - st["t"] > 3:
        dump(st, "after queuing moves out of the DZ (expect deploy_moves 1 and 2 on client0, none on client1, nobody moving)")
        sold = squad_soldiers(st["pc"].get_world(), st["team"], st["squad"])
        ok = sold[1].order_stop()
        say(st, "client0: Stop on soldier 2 (cancels its queued move) returned %s" % ok)
        st["step"], st["t"] = 41, now
    elif s == 41 and now - st["t"] > 3:
        dump(st, "after Stop on soldier 2 (expect deploy_moves only 1 on client0)")
        _, clients = worlds()
        for c in clients:
            unreal.GameplayStatics.get_player_controller(c, 0).set_deploy_ready(True)
        say(st, "both clients pressed READY")
        st["step"], st["t"] = 5, now
    elif s == 5 and now - st["t"] > 2:
        dump(st, "after READY (expect left <= 10)")
        st["step"], st["t"] = 6, now
    elif s == 6:
        server, _ = worlds()
        gs = unreal.GameplayStatics.get_game_state(server)
        if enum_name(gs.get_phase()) == "COMBAT" and now - st["t"] > 2:
            time.sleep(0)
            st["step"], st["t"] = 7, now
        elif now - st["t"] > 30:
            say(st, "TIMEOUT waiting for combat")
            st["step"] = 99
    elif s == 7 and now - st["t"] > 2:
        dump(st, "combat (stash auto-fitted, crate placed; soldier 1 leaving the DZ, deploy_moves none)")
        st["step"], st["t"] = 8, now
    elif s == 8 and now - st["t"] > 4:
        server, clients = worlds()
        for tag, w in [("SERVER", server)] + [("CLIENT%d" % i, c) for i, c in enumerate(clients)]:
            s1 = squad_soldiers(w, st["team"], st["squad"])[0]
            c, a, t = s1.get_current_cell(), st["start1"], st["target1"]
            say(st, "%s soldier 1 now (%d,%d), moved %d cells toward (%d,%d) from (%d,%d): %s" % (
                tag, c.x, c.y, abs(c.y - a.y), t.x, t.y, a.x, a.y, "PASS" if abs(c.y - a.y) >= 3 else "FAIL"))
        st["step"] = 99
    elif s == 99:
        unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).editor_request_end_play()
        unreal.SystemLibrary.execute_console_command(None, "squad.DeployTime -1")
        unreal.SystemLibrary.execute_console_command(None, "squad.SquadsPerTeam 1")
        say(st, "done; squad.DeployTime -1 and squad.SquadsPerTeam 1 restored")
        with open(LOG, "w") as f:
            f.write("\n".join(st["log"]) + "\n")
        unreal.unregister_slate_post_tick_callback(st["handle"])
        st["step"] = 100


state = {"step": 0, "t0": time.time(), "t": 0.0, "log": [], "handle": None}
state["handle"] = unreal.register_slate_post_tick_callback(lambda dt, st=state: tick(dt, st))
unreal.log("DEPLOY_TEST registered")
