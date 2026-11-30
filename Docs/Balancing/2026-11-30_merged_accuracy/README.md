# Cover accuracy + slower rifles together (2026-11-30, GDD v0.83)

**Question:** two v0.83 changes both lower hit chances, and each was measured without the other:

- **Cover accuracy** (`2026-11-30_cover_accuracy`): a 40 cm aim error at covered targets, braced spread ×1 (was
  ×0.6), hay lets fewer rounds through. Target: about 10% when both soldiers are braced in cover 7 m apart.
- **Rifle fire rate and spread** (`2026-11-30_rifle_rof`): M1 Garand / Gewehr 43 at 28 / 27 rounds a minute, 0.8 s
  aim time, 20 mrad spread (was 16).

The rifle review asked for a re-run once both were merged, to check that the playtest case stays near 10% and
that long-range fire at covered targets isn't near zero.

**Answer:** both hold. With both changes, braced against braced at 7 m is **8% behind a low wall and 10% behind a
window**, with **9%** shown. Long-range fire at covered targets drops a little further, to **5-7%**, which isn't near
zero. The shown chance still matches the real hit rate, the rifles stay even, and the median match length doesn't
change. No values were changed in this review.

All runs on the merged `small-house-map` build (commit c7fcfa2), dedicated-server processes, projectile combat.

## Firing range: target braced behind cover (`Scripts/CombatModeDemo.ps1 -Parts duel -Rounds 70`)

Seeds 5151, 5353 and 7777 pooled (210 rounds a cell), the same as the cover review. Hit rate %, with the mean
shown chance in brackets. The cover review's numbers (16 mrad rifles) are in its README for comparison.

| Target | Shooter | 4 m | 7 m | 10 m | 15 m | 20 m | 30 m | 40 m |
|---|---|---|---|---|---|---|---|---|
| Low wall | braced | 18 (17) | **8 (9)** | 7 (6) | 5 (5) | 6 (5) | 5 (2) | 1 (2) |
| Low wall | standing | 9 (11) | 3 (8) | 6 (6) | 5 (5) | 3 (5) | 1 (2) | 1 (2) |
| Low wall | prone | 9 (6) | 5 (6) | 7 (6) | 5 (5) | 4 (5) | 4 (5) | 3 (2) |
| Window | braced | 17 (17) | **10 (9)** | 8 (6) | 8 (5) | 5 (5) | - | - |
| Window | standing | 13 (12) | 10 (8) | 4 (6) | 4 (5) | 3 (5) | - | - |
| Window | prone | 6 (6) | 5 (6) | 6 (6) | 7 (5) | 7 (5) | - | - |
| Hay | braced | 23 (19) | 18 (16) | 12 (15) | 10 (11) | 6 (8) | - | - |
| Hay | standing | 18 (19) | 15 (15) | 15 (12) | 11 (11) | 8 (9) | - | - |
| Hay | prone | 20 (20) | 14 (18) | 18 (14) | 15 (14) | 10 (11) | - | - |

- **The playtest case** (both braced behind a wall or window, 7 m): 8% / 10%, shown 9%. That's the same as the cover
  review measured with 16 mrad rifles (8-9%). As predicted, the 40 cm cover term dominates at 7 m, so the wider
  rifle spread barely changes it.
- Within about 3 points of the review everywhere. 210 rounds a cell gives roughly ±3 points at 10%, so the two
  can't be told apart at this sample size.

## AI matches (`AIMatchBatch.ps1`, Farmstead, 4v4, bots only)

Rifle rounds only, from the `_shots.csv` logs. "Covered target" means any grid cover against the shooter.

| Trial | Matches | Rifle rounds | Hit | Shown | 0-5 m | 5-15 m | 15-30 m | 30+ m | Covered target | Covered, 5-15 m | Covered, 15+ m | Open target |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Neither change (rifle review base, seeds 5001-20 ×2) | 40 | 7066 | 27% | 27% | 97% | 57% | 19% | 12% | 16% | 41% | 11% | 31% |
| Rifles only (rifle review final) | 40 | 6476 | 29% | 31% | 96% | 51% | 16% | 8% | 19% | 40% | 10% | 34% |
| Cover only (cover review, seeds 6001-20) | 20 | 4198 | 24% | 24% | 77% | 48% | 17% | 11% | 7% | 11% | 6% | 32% |
| **Both, seeds 5001-20 ×2** | 40 | 7252 | 25% | 26% | 84% | 41% | 13% | 8% | **9%** | 15% | **7%** | 33% |
| **Both, seeds 6001-20** | 20 | 3452 | 27% | 27% | 82% | 43% | 13% | 8% | **8%** | 13% | **5%** | 35% |

Pace and stress (`Scripts/Tests/compare_trials.py`, seeds 5001-5020, each run once with Allies south and once
swapped):

| Trial | Allies-Axis | South-north | Timeouts | Median length | 1st death s | Half deaths s | Rounds/soldier | Stressed shots | Grenades/match |
|---|---|---|---|---|---|---|---|---|---|
| Neither change | 17-22 | 19-20 | 1 | 2.4 min | 22 | 63 | 5.5 | 37% | 6.5 |
| Rifles only | 22-18 | 22-18 | 0 | 2.6 min | 25 | 73 | 5.1 | 25% | 12.6 |
| **Both** | 17-21 | 21-17 | 2 | 2.5 min | 23 | 68 | 5.7 | 27% | 13.1 |

## Findings

1. **The changes stack as the rifle review predicted.** Hits on covered targets fall from 16% (neither) to 8-9%
   (both). Close in, that comes from the cover term (5-15 m: 41% → 13-15%). At 15 m and beyond, the wider spread
   adds to it (11% → 5-7%, against 6% with the cover change alone and 10% with the rifle change alone).
2. **Long range at covered targets is not near zero:** 5-7% in matches, and 1-5% on the firing range at 30-40 m
   behind a low wall. That's the same as the cover review measured with 16 mrad rifles.
3. **Fire at soldiers in the open is unchanged** (31-35% in every trial). Most fire in these matches is at soldiers
   walking in the open, so the overall hit rate only moves from 27% to 25-27%.
4. **The shown chance matches the real hit rate** within a point overall, and within about 3 points per cell on
   the firing range.
5. **Rifles stay even and the pace holds.** Allies-Axis 17-21 and south-north 21-17 are both within chance of
   even. The median match takes 2.5 min, the same as the baselines. The two timeouts (seeds 5006 and 5014,
   ended 213-131 and 138-217 on points) are 40-minute stalemates. The baseline had one too (seed 5020), and they
   pull the mean length (4.4 min) well above the median.
6. **Close fights lose some lethality:** 0-5 m hits fall from 96-97% to 82-84%, almost all of it from the cover
   change (77% on its own). Point-blank fire at a soldier braced behind cover now misses about 1 round in 5.

## Watch

- With both cover and rifle fire weaker, two of 40 matches stalled until the time limit, against one in the
  baseline. That's within chance at 40 matches. If stalemates keep showing up, bots need to flank or use grenades
  more against dug-in squads. Bots already throw twice as many grenades (6.5 → 13 a match).
- How the rifles feel (2.2 s between aimed shots, 9% across 7 m of cover) still needs a human playtest.

Data: `data/bots_5k`, `data/bots_5k_swap`, `data/bots_6k` (match summaries) and `data/duel` (firing-range trials).
The per-shot logs stay in `Saved/MatchStats/merged*`.
