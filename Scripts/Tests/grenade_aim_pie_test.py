"""Networked PIE test of the grenade aim facing (GDD 7, 13): while Alt is held the selected soldiers face the aim.

Runs in the full editor in Play As Client mode (dedicated server + 2 clients, the project's PIE default):
    UnrealEditor.exe Unreal.uproject -ExecCmds="py C:/<repo>/Scripts/Tests/grenade_aim_pie_test.py"

The aim orders are sent from a CLIENT world's soldier (AimGrenadeAt / StopGrenadeAim, what the controller sends
while Alt is held); stuns are set up on the SERVER world. Every world's yaw is compared with the aim.
Writes Saved/Logs/grenade_aim_pie_test.txt and ends with PASS or FAIL. Restores squad.DeployTime.
"""
import math
import time
import unreal

LOG = unreal.Paths.project_saved_dir() + "Logs/grenade_aim_pie_test.txt"
DEPLOY_TIME = 12
TOLERANCE = 12.0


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


def find_soldier(world, team, squad_id, number):
    for s in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Soldier):
        if enum_name(s.get_editor_property("team")) == team and s.get_editor_property("squad_id") == squad_id \
                and s.get_squad_number() == number:
            return s
    return None


def yaw_delta(a, b):
    return abs((a - b + 180.0) % 360.0 - 180.0)


def say(st, text):
    st["log"].append("[%5.1f] %s" % (time.time() - st["t0"], text))
    unreal.log("GRENADE_AIM_TEST " + text)


def check(st, label, expect_yaw, expect_aiming):
    """Every world's yaw against expect_yaw (None = don't care) and the server's aim flag."""
    server, clients = worlds()
    ok = True
    for tag, w in [("SERVER", server)] + [("CLIENT%d" % i, c) for i, c in enumerate(clients)]:
        s = find_soldier(w, st["team"], st["squad"], 1)
        if not s:
            say(st, "  %s: soldier missing" % tag)
            ok = False
            continue
        yaw = s.get_actor_rotation().yaw
        line = "  %s yaw=%7.1f" % (tag, yaw)
        if expect_yaw is not None:
            d = yaw_delta(yaw, expect_yaw)
            line += " (want %.1f, off %.1f)" % (expect_yaw, d)
            ok = ok and d <= TOLERANCE
        if tag == "SERVER":
            aiming = s.is_aiming_grenade()
            line += " aiming=%s (want %s)" % (aiming, expect_aiming)
            ok = ok and aiming == expect_aiming
        say(st, line)
    say(st, "%s %s" % ("ok  " if ok else "FAIL", label))
    st["fails"] += 0 if ok else 1


def aim_point(st, angle_deg):
    """A point 4 m from the client's soldier at angle_deg (world yaw)."""
    loc = st["soldier"].get_actor_location()
    a = math.radians(angle_deg)
    return unreal.Vector(loc.x + 400.0 * math.cos(a), loc.y + 400.0 * math.sin(a), loc.z)


def tick(dt, st):
    try:
        step(st)
    except Exception as e:  # A broken step must not leave PIE running forever.
        st["log"].append("EXCEPTION in step %d: %s" % (st["step"], e))
        st["fails"] += 1
        st["step"] = 99


def step(st):
    now = time.time()
    s = st["step"]
    if s == 0:
        if unreal.EditorLevelLibrary.get_editor_world() is None or now - st["t0"] < 15:
            return
        unreal.SystemLibrary.execute_console_command(None, "squad.DeployTime %d" % DEPLOY_TIME)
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
        if not isinstance(pc, unreal.SquadPlayerController):
            return
        st["team"], st["squad"] = enum_name(pc.get_editor_property("player_team")), pc.get_editor_property("player_squad_id")
        st["soldier"] = find_soldier(clients[0], st["team"], st["squad"], 1)
        if not st["soldier"] or enum_name(unreal.GameplayStatics.get_game_state(server).get_phase()) != "DEPLOYMENT":
            return
        st["start_yaw"] = st["soldier"].get_actor_rotation().yaw
        # Pre-deployment: the aim is refused (GDD 10.7).
        st["soldier"].aim_grenade_at(aim_point(st, st["start_yaw"] + 120.0))
        say(st, "client0 (%s squad %d): aim at +120 deg during pre-deployment" % (st["team"], st["squad"]))
        st["step"], st["t"] = 2, now
    elif s == 2 and now - st["t"] > 2:
        check(st, "deployment-locked soldier does not turn", st["start_yaw"], False)
        st["step"], st["t"] = 3, now
    elif s == 3:
        server, _ = worlds()
        if enum_name(unreal.GameplayStatics.get_game_state(server).get_phase()) == "COMBAT" and now - st["t"] > 1:
            st["aim1"] = st["start_yaw"] + 90.0
            st["soldier"].aim_grenade_at(aim_point(st, st["aim1"]))
            say(st, "combat: client0 aims at +90 deg (Alt held)")
            st["step"], st["t"] = 4, now
        elif now - st["t"] > 40:
            say(st, "TIMEOUT waiting for combat")
            st["fails"] += 1
            st["step"] = 99
    elif s == 4 and now - st["t"] > 2.5:
        check(st, "soldier faces the aim on every world", st["aim1"], True)
        st["aim2"] = st["start_yaw"] - 60.0
        st["soldier"].aim_grenade_at(aim_point(st, st["aim2"]))
        say(st, "client0 moves the cursor: aim at -60 deg")
        st["step"], st["t"] = 5, now
    elif s == 5 and now - st["t"] > 2.5:
        check(st, "soldier follows the new aim on every world", st["aim2"], True)
        st["soldier"].stop_grenade_aim()
        say(st, "client0 releases Alt")
        st["step"], st["t"] = 6, now
    elif s == 6 and now - st["t"] > 2:
        check(st, "after release the soldier keeps looking at the aim", st["aim2"], False)
        server, _ = worlds()
        find_soldier(server, st["team"], st["squad"], 1).debug_stun(2.0)
        st["soldier"].aim_grenade_at(aim_point(st, st["start_yaw"] + 150.0))
        say(st, "server stuns soldier 1 for 2 s; client0 aims at +150 deg")
        st["step"], st["t"] = 7, now
    elif s == 7 and now - st["t"] > 1.5:
        check(st, "stunned soldier does not turn to the aim", st["aim2"], False)
        st["step"], st["t"] = 8, now
    elif s == 8 and now - st["t"] > 3:
        st["soldier"].aim_grenade_at(aim_point(st, st["start_yaw"] + 150.0))
        say(st, "stun over: client0 aims at +150 deg again")
        st["step"], st["t"] = 9, now
    elif s == 9 and now - st["t"] > 2.5:
        check(st, "soldier turns again once the stun is over", st["start_yaw"] + 150.0, True)
        st["soldier"].stop_grenade_aim()
        st["step"] = 99
    elif s == 99:
        unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).editor_request_end_play()
        unreal.SystemLibrary.execute_console_command(None, "squad.DeployTime -1")
        say(st, "done; squad.DeployTime -1 restored")
        say(st, "RESULT: %s (%d failed checks)" % ("PASS" if st["fails"] == 0 else "FAIL", st["fails"]))
        with open(LOG, "w") as f:
            f.write("\n".join(st["log"]) + "\n")
        unreal.unregister_slate_post_tick_callback(st["handle"])
        st["step"] = 100


state = {"step": 0, "t0": time.time(), "t": 0.0, "log": [], "handle": None, "fails": 0}
state["handle"] = unreal.register_slate_post_tick_callback(lambda dt, st=state: tick(dt, st))
unreal.log("GRENADE_AIM_TEST registered")
