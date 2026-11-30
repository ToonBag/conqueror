"""Builds /Game/Maps/StreetBlocks, the "Street Blocks" map (GDD §10.8): the first 5v5 map.

A 96x96 town. Six blocks of terraced houses round small courtyards, a hotel and a railway station, with streets
between. Houses in a block share party walls, and every party wall has one weakened (C4) cell, so a squad can blow its
way through a block house by house (mouse-holing, GDD §9.4). The map is asymmetric: the Axis hold the hotel (lobby VP,
6 points a minute) near their side, the Allies the station hall (5); the crossroads between them (3) and a courtyard
on each side (2) complete the VPs. One 24x10 deployment zone per team on its own edge (Allies south, Axis north).

The layout is generated below from a few rectangles, in "plan" coordinates: x 0..95 left to right as seen by the
Allied player, y 0..95 from the Allied edge up. The game's view shows world -X to the right of +Y (see Small House),
so plan x becomes grid cell X = 95 - x. Every zone and cell in the GDD is given in grid cells (after the flip).
The full plan is written to Saved/MapAudit/street_blocks_plan.txt (row y = 95 at the top, grid X = 0 on the left).

Plan characters: # wall (AWallCover)  w window (AWindowWallCover "#w#")  B weakened wall (ABreachableWall)
                 s low wall / sandbags (ALowWallCover)  . open ground. Props (cars, trucks, crates) are listed apart.
Walls are built from straight runs as in build_farmhouse_b.py: a wall cell with a wall to its east or west belongs to a
run along X, every other wall cell to a run along Y; X runs own the junction cells and are trimmed to the crossing
wall's face, Y runs are lengthened to meet it.

Run in the full editor (actor spawning in the headless commandlet is unreliable):
    UnrealEditor.exe Unreal.uproject /Game/Maps/Farmstead -ExecCmds="py C:/.../Scripts/Maps/build_street_blocks.py"
The first run starts from Farmstead (lighting, grid, squads, DZs), clears its layout and saves the result as
/Game/Maps/StreetBlocks. Later runs open StreetBlocks, clear everything this script places and rebuild it. It saves
the level, writes Saved/MapAudit/build_street_blocks.txt and quits the editor (unless STREETBLOCKS_STAY=1).
"""
import os

import unreal

MAP = "/Game/Maps/StreetBlocks"
TEMPLATE = "/Game/Maps/Farmstead"
AUDIT_DIR = unreal.Paths.project_saved_dir() + "MapAudit/"
REPORT = AUDIT_DIR + "build_street_blocks.txt"
N = 96
HALF = (N - 1) * 50.0  # cell (X, Y) centre = (X * 100 - HALF, Y * 100 - HALF)
FOLDER = "StreetBlocks"
ACT = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
FLOORS = "/Game/Materials/Floors/"

report = []

# ---------------------------------------------------------------------------------------------------------------
# Plan, in plan coordinates (x left to right for the Allied player).
# ---------------------------------------------------------------------------------------------------------------
P = {}           # (x, y) -> char
EXTERIOR = set()  # wall cells that may get windows (outer and courtyard walls)
PROPS = []       # (class, set of plan cells)
FLOOR_RECTS = []  # (material, x0, y0, x1, y1) inclusive, plan coordinates; later ones draw on top
DOORS = set()


def put(x, y, ch):
    if (x, y) in DOORS and ch != ".":
        return
    P[(x, y)] = ch


def door(x, y):
    DOORS.add((x, y))
    P.pop((x, y), None)


def hline(x0, x1, y, ch="#", gaps=()):
    for x in range(x0, x1 + 1):
        if any(a <= x <= b for a, b in gaps):
            door(x, y)
        else:
            put(x, y, ch)


def vline(x, y0, y1, ch="#", gaps=()):
    for y in range(y0, y1 + 1):
        if any(a <= y <= b for a, b in gaps):
            door(x, y)
        else:
            put(x, y, ch)


def box(x, y, w, h, doors=(), exterior=True):
    for d in doors:
        door(*d)
    for i in range(x, x + w):
        for j in (y, y + h - 1):
            put(i, j, "#")
            if exterior:
                EXTERIOR.add((i, j))
    for j in range(y, y + h):
        for i in (x, x + w - 1):
            put(i, j, "#")
            if exterior:
                EXTERIOR.add((i, j))


def terrace(x, y, w, h):
    """Houses round a courtyard: street doors, courtyard doors, party walls each with one weakened cell."""
    doors = []
    px = x + 3
    while px <= x + w - 3:
        doors += [(px, y), (px, y + h - 1)]
        px += 6
    py = y + 9
    while py < y + h - 6:
        doors += [(x, py), (x + w - 1, py)]
        py += 6
    box(x, y, w, h, doors)
    cx, cy = x + 5, y + 5
    box(cx, cy, w - 10, h - 10, [(x + w // 2, cy), (x + w // 2, y + h - 6), (cx, y + h // 2), (x + w - 6, y + h // 2)])
    px = x + 6
    while px < x + w - 6:
        vline(px, y + 1, y + 4)
        put(px, y + 2, "B")
        vline(px, y + h - 5, y + h - 2)
        put(px, y + h - 3, "B")
        px += 6
    py = y + 6
    while py < y + h - 6:
        hline(x + 1, x + 4, py)
        put(x + 2, py, "B")
        hline(x + w - 5, x + w - 2, py)
        put(x + w - 3, py, "B")
        py += 6
    FLOOR_RECTS.append(("MI_Floor_Planks", x, y, x + w - 1, y + h - 1))
    FLOOR_RECTS.append(("MI_Floor_Grass", cx + 1, cy + 1, cx + w - 12, cy + h - 12))


def prop(cls, x, y, w=1, h=1):
    PROPS.append((cls, {(i, j) for i in range(x, x + w) for j in range(y, y + h)}))


# Six terraced blocks (two rows of four columns, the hotel and station take one each).
for bx, by, bw, bh in [(4, 14, 18, 30), (26, 14, 20, 30), (74, 14, 18, 30), (4, 52, 18, 30), (50, 52, 20, 30), (74, 52, 18, 30)]:
    terrace(bx, by, bw, bh)

# Hotel (Axis side): lobby with the VP, reception desk, two pillars; rooms off corridors behind.
box(26, 52, 20, 30, [(35, 52), (36, 52), (45, 66), (45, 67), (35, 81), (36, 81), (26, 70)])
vline(33, 53, 62, gaps=[(57, 58)])
put(33, 55, "B")
hline(27, 44, 63, gaps=[(29, 30), (35, 36), (41, 42)])
hline(27, 44, 72, gaps=[(30, 31), (40, 41)])
vline(36, 73, 80, gaps=[(76, 77)])
put(36, 79, "B")
put(38, 59, "#")
put(41, 59, "#")
hline(39, 40, 56, "s")
FLOOR_RECTS.append(("MI_Floor_Planks", 26, 52, 45, 81))

# Railway station (Allied side): one big hall, two platforms, ticket offices by the south door, rail bed down the middle.
box(50, 14, 20, 30, [(50, 28), (50, 29), (59, 43), (60, 43), (69, 28), (69, 29), (58, 14), (59, 14)])
vline(55, 17, 40, "s", gaps=[(27, 30)])
vline(64, 17, 40, "s", gaps=[(27, 30)])
hline(51, 54, 22, gaps=[(52, 52)])
hline(65, 68, 22, gaps=[(67, 67)])
FLOOR_RECTS.append(("MI_Floor_Flagstone", 50, 14, 69, 43))
FLOOR_RECTS.append(("MI_Floor_Dirt", 58, 0, 59, 42))
for c in [(57, 20), (57, 36), (62, 24), (62, 38), (52, 34), (67, 34)]:
    prop(unreal.CrateStackCover, *c)
for c in [(53, 40), (66, 18)]:
    prop(unreal.BarrelCover, *c)

# Crossroads: fountain, two wrecked trucks across the street, sandbag barricades in the side streets.
prop(unreal.WellCover, 47, 47)
prop(unreal.TruckCover, 35, 46, 6, 2)
prop(unreal.TruckCover, 56, 48, 6, 2)
hline(22, 25, 48, "s")
hline(70, 73, 47, "s")
prop(unreal.CarCover, 23, 30, 2, 4)
prop(unreal.CarCover, 71, 62, 2, 4)
hline(44, 51, 11, "s", gaps=[(47, 48)])
hline(44, 51, 84, "s", gaps=[(47, 48)])
for c in [(12, 48), (84, 47), (30, 9), (66, 87)]:
    prop(unreal.BarrelCover, *c)


def add_windows():
    """A window every third cell along outer and courtyard walls, where a '#w#' piece fits in one straight run."""
    wall = lambda c: P.get(c) in ("#", "B", "w")
    added = 0
    for (x, y) in sorted(EXTERIOR):
        if P.get((x, y)) != "#" or (x + y) % 3:
            continue
        horiz = [(x - 1, y), (x + 1, y)]
        vert = [(x, y - 1), (x, y + 1)]
        if all(P.get(c) == "#" for c in horiz) and not any(wall(c) for c in vert):
            P[(x, y)] = "w"
            added += 1
        elif all(P.get(c) == "#" for c in vert) and not any(wall(c) for c in horiz) and \
                not any(wall((cx + d, cy)) for cx, cy in vert for d in (-1, 1)):
            P[(x, y)] = "w"
            added += 1
    return added


WINDOWS = add_windows()


def gx(x):
    return N - 1 - x


PLAN = {(gx(x), y): ch for (x, y), ch in P.items()}


def flip_rect(x, y, w, h):
    """Min grid cell of a plan rectangle."""
    return (gx(x + w - 1), y)


# Zones in grid cells: (label, PointName, min cell, size x, size y, points per minute).
VPS = [
    ("VP_CourtyardSW", "Allied Courtyard", flip_rect(10, 26, 6, 6), 6, 6, 2.0),
    ("VP_Station", "Station", flip_rect(56, 31, 8, 8), 8, 8, 5.0),
    ("VP_Crossroads", "Crossroads", flip_rect(44, 44, 8, 8), 8, 8, 3.0),
    ("VP_Hotel", "Hotel", flip_rect(35, 54, 6, 6), 6, 6, 6.0),
    ("VP_CourtyardNE", "Axis Courtyard", flip_rect(80, 64, 6, 6), 6, 6, 2.0),
]
DZ_SIZE = (24, 10)
DZS = {unreal.SquadTeam.ALLIES: flip_rect(36, 1, 24, 10), unreal.SquadTeam.AXIS: flip_rect(36, 85, 24, 10)}
# The level's one squad a side starts in the front row of its DZ; squad.SquadsPerTeam copies more into the DZ.
SQUAD_CELLS = {unreal.SquadTeam.ALLIES: ([(gx(x), 9) for x in (45, 47, 49, 51)], 90.0),
               unreal.SquadTeam.AXIS: ([(gx(x), 86) for x in (45, 47, 49, 51)], -90.0)}
PLAYER_START = (gx(48), 5)

FAMILIES = {"#": "#wB", "s": "s"}
JOINT = {"#": 35.0, "s": 30.0}


def world(x, y, z=0.0):
    return unreal.Vector(x * 100.0 - HALF, y * 100.0 - HALF, z)


def cells(actor):
    return {(c.x, c.y) for c in actor.get_occupied_cells()}


def runs(ch):
    walls = {c for c, k in PLAN.items() if k in FAMILIES[ch]}
    along_x = {c for c in walls if (c[0] - 1, c[1]) in walls or (c[0] + 1, c[1]) in walls}
    out = []
    for axis, group in (("x", along_x), ("y", walls - along_x)):
        lines = {}
        for (x, y) in group:
            line, v = (y, x) if axis == "x" else (x, y)
            lines.setdefault(line, []).append(v)
        for line, vs in sorted(lines.items()):
            vs.sort()
            run = [vs[0]]
            for v in vs[1:]:
                if v != run[-1] + 1:
                    out.append((axis, line, run))
                    run = []
                run.append(v)
            out.append((axis, line, run))
    return out, walls, along_x


def cell_of(axis, line, v):
    return (v, line) if axis == "x" else (line, v)


def end_extension(ch, axis, line, v, step, walls, along_x):
    if axis == "x":
        x, y = cell_of(axis, line, v)
        return -JOINT[ch] if ((x, y - 1) in walls or (x, y + 1) in walls) else 0.0
    nxt = cell_of(axis, line, v + step)
    if nxt in along_x:
        return JOINT[ch]
    if nxt in walls:
        raise RuntimeError("Y run meets another Y run at %s" % (nxt,))
    return 0.0


def split(chars):
    """Pieces of one run: (kind, first index, last index), kind wall / window / breach / low."""
    n = len(chars)

    def starts_window(k):
        return chars[k] == "#" and k + 2 < n and chars[k + 1] == "w" and chars[k + 2] == "#"

    out, i = [], 0
    while i < n:
        c = chars[i]
        if c == "s":
            out.append(("low", i, n - 1))
            break
        if c == "B":
            out.append(("breach", i, i))
            i += 1
        elif starts_window(i):
            j = i + 2
            while j + 2 < n and chars[j + 1] == "w" and chars[j + 2] == "#":
                j += 2
            out.append(("window", i, j))
            i = j + 1
        elif c == "#":
            j = i
            while j + 1 < n and chars[j + 1] == "#" and not starts_window(j + 1):
                j += 1
            out.append(("wall", i, j))
            i = j + 1
        else:
            raise RuntimeError("window without a wall cell either side in run %r" % chars)
    return out


CLASSES = {"wall": unreal.WallCover, "window": unreal.WindowWallCover, "breach": unreal.BreachableWall, "low": unreal.LowWallCover}


def place_piece(kind, axis, line, first, last, ext_lo, ext_hi):
    want = {cell_of(axis, line, v) for v in range(first, last + 1)}
    piece = ACT.spawn_actor_from_class(CLASSES[kind], world(*cell_of(axis, line, first)), unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0))
    if kind == "window":
        piece.set_editor_property("WindowSpacing", 2)
    piece.set_editor_property("Length", last - first + 1)
    piece.set_folder_path(FOLDER + {"low": "/LowWalls", "breach": "/Weakened"}.get(kind, "/Walls"))
    piece.set_actor_label("SB_%s_%s%d_%d-%d" % (kind, axis, line, first, last))
    mid = (first + last) // 2
    yaw = 0.0 if axis == "x" else 90.0
    for d in (0, 1, -1):
        for turn in (yaw, yaw + 180.0):
            cx, cy = cell_of(axis, line, mid + d)
            piece.set_actor_location_and_rotation(world(cx, cy), unreal.Rotator(roll=0.0, pitch=0.0, yaw=turn), False, False)
            if cells(piece) == want:
                lo_is_start = turn == yaw  # Local +X points up the run unless turned round.
                piece.set_editor_property("StartExtension", ext_lo if lo_is_start else ext_hi)
                piece.set_editor_property("EndExtension", ext_hi if lo_is_start else ext_lo)
                return 0
    report.append("MISMATCH %s: %s vs %s" % (piece.get_actor_label(), sorted(cells(piece)), sorted(want)))
    return 1


def build_walls():
    bad = pieces = 0
    for ch in FAMILIES:
        wall_runs, walls, along_x = runs(ch)
        for axis, line, vs in wall_runs:
            lo = end_extension(ch, axis, line, vs[0], -1, walls, along_x)
            hi = end_extension(ch, axis, line, vs[-1], 1, walls, along_x)
            parts = split("".join(PLAN[cell_of(axis, line, v)] for v in vs))
            for k, (kind, i, j) in enumerate(parts):
                bad += place_piece(kind, axis, line, vs[i], vs[j], lo if k == 0 else 0.0, hi if k == len(parts) - 1 else 0.0)
                pieces += 1
    report.append("walls: %d pieces, %d mismatched" % (pieces, bad))
    return bad


def build_props():
    bad = 0
    for cls, plan_cells in PROPS:
        want = {(gx(x), y) for x, y in plan_cells}
        xs, ys = [c[0] for c in want], [c[1] for c in want]
        centre = world((min(xs) + max(xs)) / 2.0, (min(ys) + max(ys)) / 2.0)
        a = ACT.spawn_actor_from_class(cls, centre, unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0))
        a.set_folder_path(FOLDER + "/Props")
        a.set_actor_label("SB_%s_%d_%d" % (cls.__name__, min(xs), min(ys)))
        ok = False
        for yaw in (0.0, 90.0, 180.0, 270.0):
            for dx in (0.0, 0.5, -0.5):
                for dy in (0.0, 0.5, -0.5):
                    loc = world((min(xs) + max(xs)) / 2.0 + dx, (min(ys) + max(ys)) / 2.0 + dy)
                    a.set_actor_location_and_rotation(loc, unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw), False, False)
                    if cells(a) == want:
                        ok = True
                        break
                if ok:
                    break
            if ok:
                break
        if not ok:
            report.append("PROP MISMATCH %s: %s vs %s" % (cls.__name__, sorted(cells(a)), sorted(want)))
            bad += 1
    report.append("props: %d placed, %d mismatched" % (len(PROPS), bad))
    return bad


def build_floors():
    plane = unreal.load_asset("/Engine/BasicShapes/Plane")
    for k, (mat_name, x0, y0, x1, y1) in enumerate(FLOOR_RECTS):
        mat = unreal.load_asset(FLOORS + mat_name)
        if not mat:
            raise RuntimeError("missing %s%s (run Scripts/Materials/build_floor_materials.py)" % (FLOORS, mat_name))
        gx0, gx1 = gx(x1), gx(x0)
        inset = 0.5 if mat_name in ("MI_Floor_Planks", "MI_Floor_Flagstone") else 0.0
        z = 0.3 + 0.3 * k / len(FLOOR_RECTS) + (0.4 if mat_name == "MI_Floor_Grass" else 0.0)
        a = ACT.spawn_actor_from_class(unreal.StaticMeshActor, world((gx0 + gx1) / 2.0, (y0 + y1) / 2.0, z), unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0))
        smc = a.static_mesh_component
        smc.set_static_mesh(plane)
        smc.set_material(0, mat)
        smc.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        smc.set_editor_property("cast_shadow", False)
        a.set_actor_scale3d(unreal.Vector(gx1 - gx0 + 1 - 2 * inset, y1 - y0 + 1 - 2 * inset, 1.0))
        a.set_folder_path(FOLDER + "/Floors")
        a.set_actor_label("SB_floor_%s_%d_%d" % (mat_name[9:], gx0, y0))
    report.append("floors: %d planes" % len(FLOOR_RECTS))


def zone_centre(mn, sx, sy):
    return world(mn[0] + (sx - 1) / 2.0, mn[1] + (sy - 1) / 2.0)


def build_zones(actors):
    bad = 0
    for label, name, mn, sx, sy, ppm in VPS:
        vp = ACT.spawn_actor_from_class(unreal.VictoryPoint, zone_centre(mn, sx, sy), unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0))
        vp.set_actor_label(label)
        vp.set_folder_path(FOLDER + "/Zones")
        vp.set_editor_property("SizeX", sx)
        vp.set_editor_property("SizeY", sy)
        vp.set_editor_property("PointName", unreal.Text(name))
        vp.set_editor_property("PointsPerMinute", ppm)
        vp.set_actor_location(zone_centre(mn, sx, sy), False, False)
        got = vp.get_min_cell()
        if (got.x, got.y) != mn:
            report.append("VP %s min cell %s, wanted %s" % (label, (got.x, got.y), mn))
            bad += 1
        report.append("VP %-16s %-17s cells %d-%d x %d-%d, %g pts/min" % (label, name, mn[0], mn[0] + sx - 1, mn[1], mn[1] + sy - 1, ppm))
    dzs = [a for a in actors if isinstance(a, unreal.DeploymentZone)]
    for dz in dzs:
        team = dz.get_editor_property("Team")
        mn = DZS[team]
        dz.set_editor_property("SizeX", DZ_SIZE[0])
        dz.set_editor_property("SizeY", DZ_SIZE[1])
        dz.set_actor_location(zone_centre(mn, *DZ_SIZE), False, False)
        dz.set_folder_path(FOLDER + "/Zones")
        got = dz.get_min_cell()
        if (got.x, got.y) != mn:
            report.append("DZ %s min cell %s, wanted %s" % (team, (got.x, got.y), mn))
            bad += 1
        report.append("DZ %s cells %d-%d x %d-%d" % (team, mn[0], mn[0] + DZ_SIZE[0] - 1, mn[1], mn[1] + DZ_SIZE[1] - 1))
    if len(dzs) != 2:
        report.append("expected 2 DeploymentZones, found %d" % len(dzs))
        bad += 1
    return bad


def place_squads(actors):
    bad = 0
    soldiers = sorted([a for a in actors if isinstance(a, unreal.Soldier)], key=lambda a: (a.get_editor_property("SquadIndex"), a.get_actor_label()))
    used = {t: 0 for t in SQUAD_CELLS}
    for s in soldiers:
        team = s.get_editor_property("Team")
        spots, yaw = SQUAD_CELLS[team]
        if used[team] >= len(spots):
            report.append("extra soldier %s left where it is" % s.get_actor_label())
            bad += 1
            continue
        z = s.get_actor_location().z
        s.set_actor_location_and_rotation(world(*spots[used[team]], z), unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw), False, False)
        used[team] += 1
    report.append("soldiers placed: %s" % {str(t): n for t, n in used.items()})
    for a in actors:
        if isinstance(a, unreal.PlayerStart):
            a.set_actor_location_and_rotation(world(*PLAYER_START, a.get_actor_location().z), unreal.Rotator(roll=0.0, pitch=0.0, yaw=90.0), False, False)
    return bad


def clear(actors):
    removed = 0
    for a in actors:
        folder = str(a.get_folder_path())
        if isinstance(a, (unreal.CoverActor, unreal.VictoryPoint)) or (
                isinstance(a, unreal.StaticMeshActor) and folder.startswith(("Farmstead/", FOLDER + "/"))):
            ACT.destroy_actor(a)
            removed += 1
    report.append("cleared %d actors" % removed)


def audit(world_obj):
    """Every plan cell is covered by exactly the right kind of piece, and nothing else is."""
    want = {c: {"w": "#"}.get(ch, ch) for c, ch in PLAN.items()}
    for _, plan_cells in PROPS:
        for x, y in plan_cells:
            want[(gx(x), y)] = "p"
    kind = {unreal.WallCover: "#", unreal.WindowWallCover: "#", unreal.BreachableWall: "B", unreal.LowWallCover: "s"}
    got = {}
    for a in unreal.GameplayStatics.get_all_actors_of_class(world_obj, unreal.CoverActor):
        ch = next((v for k, v in kind.items() if type(a) is k), "p" if isinstance(a, unreal.PropCover) else "?")
        for c in cells(a):
            if c in got:
                report.append("OVERLAP at %s" % (c,))
            got[c] = ch
    diff = [(c, want.get(c), got.get(c)) for c in set(want) | set(got) if want.get(c) != got.get(c)]
    for d in sorted(diff, key=lambda t: t[0])[:60]:
        report.append("AUDIT %s want %r got %r" % d)
    report.append("audit: %d cells, %d differences" % (len(want), len(diff)))
    return len(diff)


def write_plan():
    pc = {}
    for _, plan_cells in PROPS:
        for x, y in plan_cells:
            pc[(gx(x), y)] = "p"
    zones = {}
    for _, _, mn, sx, sy, _ in VPS:
        for i in range(sx):
            for j in range(sy):
                zones[(mn[0] + i, mn[1] + j)] = "v"
    lines = []
    for y in range(N - 1, -1, -1):
        lines.append("".join(PLAN.get((x, y)) or pc.get((x, y)) or zones.get((x, y), ".") for x in range(N)) + "  y=%d" % y)
    open(AUDIT_DIR + "street_blocks_plan.txt", "w").write("\n".join(lines) + "\n")


def main():
    os.makedirs(AUDIT_DIR, exist_ok=True)
    write_plan()
    report.append("plan: %d wall/cover cells, %d windows, %d weakened cells" % (len(PLAN), WINDOWS, sum(1 for v in PLAN.values() if v == "B")))
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
    first = not unreal.EditorAssetLibrary.does_asset_exist(MAP)
    current = ues.get_editor_world().get_path_name().split(".")[0]
    want_open = TEMPLATE if first else MAP
    if current != want_open:
        report.append("ABORT: start the editor on %s (got %s)" % (want_open, current))
        return
    actors = ACT.get_all_level_actors()
    clear(actors)
    grid = next(a for a in ACT.get_all_level_actors() if isinstance(a, unreal.GridManager))
    grid.set_actor_location(unreal.Vector(0, 0, 0), False, False)
    grid.set_editor_property("GridSizeX", N)
    grid.set_editor_property("GridSizeY", N)
    grid.set_editor_property("MatchTimeLimit", 0.0)  # the default 20 minutes
    cobbles = unreal.load_asset(FLOORS + "MI_Floor_Flagstone")
    if cobbles:
        grid.set_editor_property("GroundMaterial", cobbles)
    actors = ACT.get_all_level_actors()
    bad = build_walls()
    bad += build_props()
    build_floors()
    bad += build_zones(actors)
    bad += place_squads(actors)
    w = ues.get_editor_world()
    bad += audit(w)
    if bad:
        report.append("NOT SAVED: %d problems" % bad)
        return
    if first:
        ok = unreal.EditorLoadingAndSavingUtils.save_map(w, MAP)
    else:
        path = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir() + "Maps/StreetBlocks.umap")
        if os.path.exists(path):
            os.chmod(path, 0o666)  # Git LFS checks lockable maps out read-only.
        ok = les.save_current_level()
    report.append(("saved %s" if ok else "SAVE FAILED for %s") % MAP)


try:
    main()
except Exception as e:  # Report instead of leaving the editor open with no output.
    import traceback
    report.append("ERROR %r\n%s" % (e, traceback.format_exc()))
os.makedirs(os.path.dirname(REPORT), exist_ok=True)
open(REPORT, "w").write("\n".join(report) + "\n")
if os.environ.get("STREETBLOCKS_STAY") != "1":
    unreal.SystemLibrary.quit_editor()
