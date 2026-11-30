# Street Blocks, first 5v5 bot batches (2026-11-30, GDD v0.84)

First look at the new 5v5 map **Street Blocks** (GDD §10.8): is either side of this asymmetric map clearly stronger
for the play-test bots? The question is not answered by these bots in full (see *Limits*).

## Runs

`Scripts/AIMatchBatch.ps1 -Map /Game/Maps/StreetBlocks -SquadsPerTeam 5 -PointsTimeLimit 1200` (projectile
combat, no pre-deployment, 20-minute points limit), seeds 5001-5020, then the same with `-SwapSides` (each faction
starts in the other's DZ), seeds 5101-5120. Tables: `normal.md`, `swap.md`. Records: `data/` (JSON only; the shot
and track CSVs were left out to keep the folder small).

## Results

| Run | South side (station) | North side (hotel) |
| --- | --- | --- |
| Normal: Allies south | Allies 13 | Axis 7 |
| Swapped: Axis south | Axis 10 | Allies 10 |
| **Both** | **23** | **17** |

By faction it is also Allies 23, Axis 17. Neither 23-17 split is significant at 40 matches (a fair coin gives
23 or more of 40 about 21% of the time), so there is **no clear side or faction edge** yet.

- Every match ended in **annihilation**, after 2.9 minutes on average; none reached the 20-minute points decision,
  so the VP values (hotel 6, station 5, ...) haven't had a chance to matter.
- About 82% of shots were at soldiers in the open; only 2-3% at soldiers behind windows. Bots walk the streets
  and fight there; they don't hold rooms or use C4, so the terraces' weakened party walls were never blown.
- Crossroads changed hands most (62 and 73 captures over 20 matches), the hotel next (42 / 48).

## Limits

The play-test bot (GDD §11.1) was written for open maps. On Street Blocks it treats buildings as cover to lean on,
not as rooms to hold, and never mouse-holes. So this batch checks that the map works end to end for 5v5 (40
soldiers, 24x10 DZs, five VPs) and shows no gross bias, but the hotel-against-station balance needs human
playtests, or bots that clear rooms and use C4.

## Next

- Playtest with people, 5v5 or smaller (`LocalMultiplayer.ps1 -Map /Game/Maps/StreetBlocks`).
- Re-run these batches after any change to the hotel, station or VP values, and when bots learn to use buildings.
