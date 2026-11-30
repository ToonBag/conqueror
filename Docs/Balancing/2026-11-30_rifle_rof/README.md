# Rifle fire rate and spread (2026-11-30, GDD v0.83)

**Question:** playtesters found the M1 Garand and Gewehr 43 fire too fast and are too accurate. Slow them down and
widen their spread per weapon (`UWeaponData` in `DA_M1Garand` / `DA_Gewehr43`), keeping the two rifles equal.

All runs: `AIMatchBatch.ps1`, Farmstead, 4 squads a side, bots only, projectile combat (the default), seeds
5001-5020, each run once with Allies south and once swapped, so **40 matches per row**. Trials before the asset
edit used `-Tuning` (`squad.TuningOverrides`). `base.md` / `final.md` are `analyze_match_stats.py` summaries;
`data/` keeps every match summary. Tables below come from `compare_trials.py` and a per-shot script over the
`_shots.csv` logs (rifle rounds only).

## Changed (both rifles alike)

| | Before | After |
|---|---|---|
| Fire rate | Garand 40 / G43 38 rounds/min (1.5 / 1.58 s) | **28 / 27** rounds/min (2.14 / 2.22 s) |
| Aim time (new target, after reload) | 0.4 s | **0.8 s** |
| Spread (`SpreadMrad`, §16.3) | 16 mrad | **20 mrad** |

The small Garand/G43 fire-rate gap is kept (same ratio as before; the G43 keeps its larger magazine and faster
reload). Machine guns and SMGs are unchanged.

## Results

| trial | Al-Ax | rifle rds | median gap s (Garand / G43) | hit% | 0-5 m | 5-15 m | 15-30 m | 30+ m | in cover | rds per hit | half deaths s |
|---|---|---|---|---|---|---|---|---|---|---|---|
| base | 17-22 | 7066 | 1.70 / 1.77 | 27 | 97% | 57% | 19% | 12% | 16% | 3.7 | 63 |
| rof: 28 rpm, aim 0.8 s | 23-17 | 5761 | 2.17 / 2.20 | 33 | 97% | 58% | 22% | 12% | 20% | 3.0 | 66 |
| spread: 22 mrad | 18-22 | 8658 | 1.70 / 1.80 | 22 | 95% | 41% | 14% | 7% | 14% | 4.5 | 69 |
| both (22 mrad) | 23-17 | 6557 | 2.17 / 2.20 | 28 | 95% | 46% | 15% | 7% | 17% | 3.5 | 69 |
| **final** (assets: 28/27 rpm, 0.8 s, 20 mrad) | 22-18 | 6476 | 2.20 / 2.26 | 29 | 96% | 51% | 16% | 8% | 19% | 3.4 | 73 |

Calm shooters only (no stress), at unhurt targets, hit rate open / in cover:

| trial | shots | all | 0-5 m | 5-15 m | 15-30 m | 30+ m |
|---|---|---|---|---|---|---|
| base | 2985 | 33% | 100% / 94% | 68% / 52% | 31% / 20% | 16% / 12% |
| final | 3556 | 32% | 97% / 92% | 63% / 45% | 22% / 16% | 10% / 6% |

Stress and pace (`compare_trials.py`):

| trial | t/o | 1st death s | half deaths s | rds/soldier | reached 33 | reached 66 | stressed shots | grenades/match |
|---|---|---|---|---|---|---|---|---|
| base | 1 | 22 | 63 | 5.5 | 55% | 26% | 37% | 6.5 |
| final | 0 | 25 | 73 | 5.1 | 44% | 18% | 25% | 12.6 |

## Findings

1. **Rate of fire works as set:** time between shots at one target goes from 1.7 to 2.2 s (the setting plus
   stress), and 8% fewer rifle rounds are fired per match (each soldier 5.1 instead of 5.5).
2. **Slowing fire alone made rifles *more* accurate overall** (27 → 33% of rounds hit). Fewer rounds mean fewer
   near misses, so fewer soldiers get stressed (stressed shots 37 → 26%) and calm shooters aim better. Rounds per
   hit fell from 3.7 to 3.0. The rate cut slows how fast fire lands, not how well it lands.
3. **Spread is what lowers accuracy.** At equal stress, 20 mrad cuts hits at 15-30 m from 31% to 22% in the open
   and 20% to 16% in cover, and beyond 30 m from 16% to 10%. Close in (under 5 m) nearly everything still hits:
   the body fills the spread there.
4. **Together:** the overall hit rate ends about where it started (27 → 29%) because of finding 2, but each soldier
   fires fewer, slower, less precise rounds: fights last a little longer (half of all deaths at 73 s instead of
   63 s), stress is lower, and bots throw more grenades (6.5 → 12.6 a match) as rifle fire settles fights less.
5. **Rifles stay equal:** Allies-Axis 22-18, south-north 22-18 (both within chance of even), no timeouts. The
   0.8 s aim time is the same for both, so the first-shot edge found in `2026-11-25_faction_balance` stays gone.

## Interaction with the cover-model change (accuracy-tuning, GDD v0.83 on its branch)

The sibling change lowers hit chances against soldiers in cover in the general model (a new 40 cm aim error at
the target added to the spread when the target has cover; braced shooters no longer get ×0.6 spread; hay lets
fewer rounds through). It targets about 10% when both soldiers are braced at 7 m, measured with the old 16 mrad.

- The two **stack**. Close in, the 40 cm cover term dominates, so 20 mrad changes the 7 m cover-vs-cover figure
  little (16 mrad at 7 m is 11 cm, 20 mrad 14 cm, both small next to 40 cm). Beyond about 15 m the weapon spread
  takes over, so long-range fire at covered targets drops below what either change gives alone.
- That is why spread went up only to 20 mrad here (22 was tried; it costs another 4-5 points at 5-30 m).
- Fire rate and aim time are independent of the cover model.
- **After both are merged,** re-run this batch (`base` vs combined) and the duel firing range
  (`Scripts/CombatModeDemo.ps1 -Parts duel`) and check long-range hits on covered targets aren't near zero.

## Not covered

- Bot matches set their own pace (2026-11-25 tempo review): whether 2.2 s between shots *feels* right needs a
  human playtest.
- Machine guns still use 16 mrad and SMGs their own values (GDD §16.6).
