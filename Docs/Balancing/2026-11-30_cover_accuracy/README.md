# Cover against cover: accuracy (2026-11-30, GDD v0.83)

**Question (playtest):** at 7 tiles, with the shooter and the target both in cover, the HUD showed about 50% and
rounds hit about that often. It should be about **10%**.

**Answer:** projectile combat (GDD §16) let cover hide only the body. A braced soldier's head and shoulders stay
above the cover, and at 7 m a 16 mrad rifle (11 cm one-sigma) hits that patch most of the time. Resting the rifle on
cover made the shooter *more* accurate (×0.6). Three data changes plus one new term in `UBallisticsData` bring
cover against cover to **9-15% at 4-7 m and 3-8% beyond**. The shown chance still matches the real hit rate, and fire
at soldiers in the open is unchanged.

## What changed (`UBallisticsData`, C++ defaults; GDD §16.1, §16.3, §16.4)

| Value | Before | After | Why |
|---|---|---|---|
| `CoveredTargetAimErrorCm` (new) | - | **40 cm** | Target in grid cover against the shooter (§9.2: hay, low wall, window, wall edge, tree): a one-sigma aim error of 40 cm at the target is added to the spread (in quadrature). It is a size at the target, not an angle, so cover protects at short range too (at 7 m it is 57 mrad, at 30 m 13 mrad). Half when the target's back is to the cover. |
| `CoveredTargetSpreadMultiplier` (new) | - | 1 | Multiplies the angular spread against covered targets. Not needed with the aim error; kept for tuning. |
| `BracedSpreadMultiplier` | 0.6 | **1.0** | Shooter-in-cover penalty: the rest steadies the rifle but the soldier keeps its head down, so braced fire is no better than standing. |
| `HayPassThroughChance` | 0.7 | **0.5** | With 70%, rounds through the bale hit the hidden body and hay protected far less than a low wall. Hay now gives ~15% at 7 m against ~8% for walls (with rolls, hay is the weaker cover too: 30% vs 50%). |
| `EstimateSamples` | 32 | **64** | At 10% the 32-sample estimate moved in 3-point steps (9.4% / 12.5%). Now it moves in 1.6-point steps. |

Per-weapon spread (`UWeaponData::SpreadMrad`) and rate of fire are left to the rifle tuning (separate change). A
wider rifle spread lowers these numbers a little, mostly beyond 10 m: close in, the 40 cm aim error dominates.

## Firing range: target braced behind cover (`squad.DemoCombat duel`)

New demo part: Allied 1 (M1 Garand) fires at Axis 1, braced behind hay, a low wall or a window. The shooter is
braced behind the same kind of cover (a copy of the target's cover cell, put one cell in front of it on the server
grid), standing in the open, or prone in the open. Stress held at 0. Dedicated server, headless:
`Scripts/CombatModeDemo.ps1 -Parts duel -Rounds 70 [-Tuning "Prop=Value;..."]`.

Each cell: hit rate **before → after** (mean shown chance after, in brackets), %. After = 3 runs pooled (210 rounds
per cell; seeds 5151, 5353, 7777). Before = 70 rounds. `-` = no lane on Farmstead, or (hay, before) no data: that
run was still in pre-deployment, which the demo now skips.

| Cover | Shooter | 4 m | 7 m | 10 m | 15 m | 20 m | 30 m | 40 m |
|---|---|---|---|---|---|---|---|---|
| Low wall | braced | 100 → **15** (16) | 77 → **9** (9) | 79 → **6** (6) | 53 → **5** (5) | 36 → **3** (5) | 14 → **5** (3) | 4 → **1** (2) |
| Low wall | standing | - → **6** (10) | 60 → **4** (7) | 27 → **6** (6) | 11 → **7** (5) | 6 → **3** (5) | 1 → **1** (3) | 3 → **2** (2) |
| Low wall | prone | - → **7** (6) | 91 → **6** (6) | 61 → **8** (6) | 27 → **5** (5) | 23 → **4** (5) | 11 → **3** (5) | 3 → **2** (3) |
| Window | braced | 100 → **15** (16) | 76 → **8** (9) | 77 → **8** (6) | 50 → **6** (5) | 31 → **4** (5) | - | - |
| Window | standing | 97 → **10** (11) | 66 → **7** (8) | 36 → **7** (6) | 10 → **4** (5) | 9 → **3** (5) | - | - |
| Window | prone | - | 87 → **5** (6) | 61 → **6** (6) | 21 → **7** (5) | 20 → **4** (5) | - | - |
| Hay | braced | - → **16** (20) | - → **16** (17) | - → **15** (14) | - → **11** (12) | - → **8** (10) | - | - |
| Hay | standing | - → **18** (17) | - → **12** (15) | - → **15** (14) | - → **10** (11) | - → **6** (9) | - | - |
| Hay | prone | - → **21** (21) | - → **16** (17) | - → **14** (15) | - → **10** (14) | - → **12** (12) | - | - |

- **The playtest case** (both braced behind a wall or window, 7 m): 77% → **8-9%**, shown **9%**.
- Shown vs actual: within about 3 points everywhere except hay, where the estimate is 1-4 points high.
- Cover protection is now nearly flat with range (about 5% from 10 to 40 m behind a wall), much as the flat
  reductions of §9.1 are with rolls (low wall: 35% at short range, 15% mid, 0% long).
- Targets in the open use no new term: the 2026-11-23 firing-range numbers for open targets still apply.

Sweep that chose the values (7 m, both braced, low wall / window, 70 rounds each): braced ×0.8 + 30 cm: 19% / 19%;
×0.8 + 40 cm: 13% / 14%; ×1.0 + 35 cm: 17% / 16%; ×0.8 + 30 cm with the head 10 cm above cover (was 18): 11% / 17%;
×1.0 + 45 cm: 9% / 1%. Baseline: 77% / 76%.

## AI matches (`AIMatchBatch.ps1`, 20 × 4v4, Farmstead, seeds 6001-6020, projectile)

| | Before | After |
|---|---|---|
| Results | Allies 11 - Axis 9, all by annihilation | Allies 9 - Axis 11, 19 annihilation + 1 on points |
| Mean length | 2.5 min | 2.6 min |
| Half the deaths by | 69 s | 68 s |
| Rounds fired / hit | 3642 / 28.1% | 4198 / 23.9% |
| Shown vs actual | 28.3% / 28.1% | 24.0% / 23.9% |
| Shots per rifle kill | 8.3 | 9.4 |
| Hit rate, target behind a wall edge (leaning out) | 22.1% | **6.9%** |
| Hit rate, target behind a low wall | 19.1% | **7.5%** |
| Hit rate, target at a tree | 7.3% | 4.8% |
| Hit rate, target in no cover | 33.8% | 31.6% |
| Hit rate at 0-5 m | 95.3% | 73.5% |

Matches still end as quickly: 69% of shots are at soldiers in no cover, mostly walking, and those hit as before.
Bots fire 15% more rounds. Full summaries are in `data/bots_*_summary.md`, firing-range trials in
`data/duel_*_trials.csv`.

## Watch / not done

- A shooter in the open now does no better against a braced soldier than one in cover (4-7% at 7 m against a low
  wall). Flanking still works: cover only counts within 60° of its direction (§9.2).
- Cover duels at range are now slow. Bots don't yet use grenades or flanking more to make up for it.
- The estimate is worked out on every machine from replicated state (cell, facing, stance, grid cover), and the new
  term uses only those. The new numbers were measured on dedicated-server processes (firing range and bot
  matches). A connected client's HUD readout was not checked.
