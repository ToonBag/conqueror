"""Networked PIE test of the stance keys (GDD 13): X toggles prone, C toggles crouch, the other key switches straight over.

Runs in the full editor in Play As Client mode (dedicated server + 2 clients, the project's PIE default):
    UnrealEditor.exe Unreal.uproject -ExecCmds="py <repo>/Scripts/Tests/stance_keys_pie_test.py"
or from the editor console:  py "<repo>/Scripts/Tests/stance_keys_pie_test.py"

Keys are pressed through a CLIENT world's player controller (PressStanceKey, the function X / C call); stances are read
on every world. Writes Saved/Logs/stance_keys_pie_test.txt. Restores squad.DeployTime afterwards.
"""
import time
import unreal

LOG = unreal.Paths.project_saved_dir() + "Logs/stance_keys_pie_test.txt"
PRONE, CROUCHED = unreal.SoldierStance.PRONE, unreal.SoldierStance.CROUCHED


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
    unreal.log("STANCE_TEST " + text)


def stances(world, st):
    return [enum_name(s.get_stance()) for s in squad_soldiers(world, st["team"], st["squad"])]


# (label, which soldiers to select: None = all, else squad numbers, key, expected stance of every soldier 1-4)
STEPS = [
    ("all: C", None, CROUCHED, ["CROUCHED"] * 4),
    ("all: C again", None, CROUCHED, ["STANDING"] * 4),
    ("all: X", None, PRONE, ["PRONE"] * 4),
    ("all: C while prone", None, CROUCHED, ["CROUCHED"] * 4),
    ("all: X while crouched", None, PRONE, ["PRONE"] * 4),
    ("all: X again", None, PRONE, ["STANDING"] * 4),
    ("soldier 1: X", [1], PRONE, ["PRONE", "STANDING", "STANDING", "STANDING"]),
    ("all (mixed): X", None, PRONE, ["PRONE"] * 4),
    ("soldier 2: C", [2], CROUCHED, ["PRONE", "CROUCHED", "PRONE", "PRONE"]),
    ("all (mixed): C", None, CROUCHED, ["CROUCHED"] * 4),
    ("all: C to stand", None, CROUCHED, ["STANDING"] * 4),
]


def check(st, label, expected):
    server, clients = worlds()
    ok = True
    for tag, w in [("SERVER", server)] + [("CLIENT%d" % i, c) for i, c in enumerate(clients)]:
        got = stances(w, st)
        good = got == expected
        ok &= good
        say(st, "    %-7s %s %s" % (tag, " ".join(got), "ok" if good else "EXPECTED " + " ".join(expected)))
    st["fails"] += 0 if ok else 1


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
        if not isinstance(pc, unreal.SquadPlayerController):
            return
        team, squad = enum_name(pc.get_editor_property("player_team")), pc.get_editor_property("player_squad_id")
        if team == "NONE" or len(squad_soldiers(clients[0], team, squad)) < 4 or len(squad_soldiers(server, team, squad)) < 4:
            return
        st["pc"], st["team"], st["squad"] = pc, team, squad
        say(st, "client0 commands %s squad %d" % (team, squad))
        st["step"], st["t"], st["i"] = 2, now + 3, 0
    elif s == 2 and now - st["t"] > 3:
        # Check the previous key press, then press the next one.
        if st["i"] > 0:
            label, _, _, expected = STEPS[st["i"] - 1]
            check(st, label, expected)
        if st["i"] == len(STEPS):
            st["step"] = 99
            return
        label, pick, key, _ = STEPS[st["i"]]
        pc = st["pc"]
        sold = squad_soldiers(pc.get_world(), st["team"], st["squad"])
        if pick is None:
            pc.select_all()
        else:
            pc.select_soldier(sold[pick[0] - 1])
        pc.press_stance_key(key)
        say(st, "client0 presses %s (%s)" % ("X" if key == PRONE else "C", label))
        st["i"] += 1
        st["t"] = now
    elif s == 99:
        unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).editor_request_end_play()
        unreal.SystemLibrary.execute_console_command(None, "squad.DeployTime -1")
        say(st, "RESULT %s (%d failing checks); squad.DeployTime -1 restored" % ("PASS" if st["fails"] == 0 else "FAIL", st["fails"]))
        with open(LOG, "w") as f:
            f.write("\n".join(st["log"]) + "\n")
        unreal.unregister_slate_post_tick_callback(st["handle"])
        st["step"] = 100


state = {"step": 0, "t0": time.time(), "t": 0.0, "log": [], "handle": None, "fails": 0, "i": 0}
state["handle"] = unreal.register_slate_post_tick_callback(lambda dt, st=state: tick(dt, st))
unreal.log("STANCE_TEST registered")
