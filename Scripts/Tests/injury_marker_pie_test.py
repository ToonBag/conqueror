"""Networked PIE test of the injury marker (GDD 13, 13.4): red cross + bleed-out timer over injured friendlies.

Runs in the full editor in Play As Client mode (dedicated server + 2 clients, the project's PIE default):
    UnrealEditor.exe Unreal.uproject -ExecCmds="py C:/<project>/Scripts/Tests/injury_marker_pie_test.py"

Injures soldiers 1 and 3 of client 0's squad and soldier 1 of the enemy squad on the SERVER world, logs the
replicated bleed-out timer on every world and takes a HighResShot from each client (client 0 should show two
markers over its own soldiers and none over the enemy). Writes Saved/Logs/injury_marker_pie_test.txt and
restores squad.DeployTime.
"""
import time
import unreal

LOG = unreal.Paths.project_saved_dir() + "Logs/injury_marker_pie_test.txt"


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


def say(st, text):
    st["log"].append("[%5.1f] %s" % (time.time() - st["t0"], text))
    unreal.log("INJURY_MARKER_TEST " + text)


def dump(st, label):
    server, clients = worlds()
    say(st, "--- %s" % label)
    for tag, w in [("SERVER", server)] + [("CLIENT%d" % i, c) for i, c in enumerate(clients)]:
        for team, squad in ((st["team"], st["squad"]), (st["enemy"], st["enemy_squad"])):
            for s in squad_soldiers(w, team, squad):
                if s.is_injured():
                    say(st, "  %s %s%d injured bleed=%.1f paused=%s" % (
                        tag, team[:2], s.get_squad_number(), s.get_bleed_out_remaining(), s.is_bleed_out_paused()))


def tick(dt, st):
    try:
        step(st)
    except Exception as e:  # A broken step must not leave PIE running forever.
        st["log"].append("EXCEPTION in step %d: %s" % (st["step"], e))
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
            st["step"] = 99
            return
        if not server or len(clients) < 2:
            return
        pcs = [unreal.GameplayStatics.get_player_controller(c, 0) for c in clients]
        if not all(isinstance(p, unreal.SquadPlayerController) for p in pcs) or now - st["t"] < 8:
            return
        st["team"] = enum_name(pcs[0].get_editor_property("player_team"))
        st["squad"] = pcs[0].get_editor_property("player_squad_id")
        st["enemy"] = enum_name(pcs[1].get_editor_property("player_team"))
        st["enemy_squad"] = pcs[1].get_editor_property("player_squad_id")
        say(st, "client0 %s squad %d, client1 %s squad %d" % (st["team"], st["squad"], st["enemy"], st["enemy_squad"]))
        own = squad_soldiers(server, st["team"], st["squad"])
        foe = squad_soldiers(server, st["enemy"], st["enemy_squad"])
        for sold in (own[0], own[2], foe[0]):
            if not sold.is_injured():  # Idempotent: a second DebugInjure kills.
                sold.debug_injure()
        say(st, "server: injured %s1, %s3 and %s1" % (st["team"][:2], st["team"][:2], st["enemy"][:2]))
        st["step"], st["t"] = 2, now
    elif s == 2 and now - st["t"] > 3:
        dump(st, "3 s after injuring")
        _, clients = worlds()
        for c in clients:
            unreal.SystemLibrary.execute_console_command(c, "HighResShot 1")
        say(st, "HighResShot on both clients")
        st["step"], st["t"] = 3, now
    elif s == 3 and now - st["t"] > 5:
        dump(st, "8 s after injuring (timer counting down on clients)")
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
