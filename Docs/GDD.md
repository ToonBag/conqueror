# SQUAD COMMAND

**World War II Real-Time Strategy — Game Design Document**
Version 0.86 | Unreal Engine 5.8.4 | Steam Multiplayer

> **Changelog (v0.86):** **Allies share squares** (§10.2). Soldiers of the same team no longer block each other: they walk through one another and a player can send one onto a square an ally stands on, or heading to. Enemies still block. Allies sharing a square stand a little apart inside it (45 cm, side by side along cover they lean on, otherwise round the square centre; model, click shape and hit spheres alike), so each can still be seen, clicked and hit. Squares picked automatically (bots, a grenade step-back, a medic walking over, formation fallbacks, the squad-limit clamp, spawning) still keep to empty squares. **Stacked fire is stressful** (§8.2, _provisional_): each round fired from a square shared with allies adds **10 stress** to the shooter and to every ally on that square (×0.3 for submachine guns, by the weapon's `StressScale`; `StackedFireStressPerShot` in `DA_SoldierTuning`), so two soldiers stacked to snipe pin themselves in seconds. **Grenade range ring** (§7, §13): a faint dashed amber ring on the ground round each selected soldier with grenades marks its **10 m** throw range from the centre of its square, a little stronger while Alt is held to aim. For now it is always on (it may become a training aid); `squad.GrenadeRangeRing 0` hides it.

> **Changelog (v0.85):** **Squad rank chevrons** (§13). Your own soldiers can be told apart again: each carries its squad number as **1–4 rank chevrons** (stacked, pointing down, like sleeve stripes) just above its head, about as wide as the head, white with a dark outline (gold while selected, like its squad-bar card), drawn on the HUD so they stay crisp at any zoom and show through trees; the status line over your own soldiers sits a little higher to make room. The destination square of a move order carries the moving soldier's chevrons **painted flat on the floor**, pointing down the screen like the ones over the head whichever way the camera faces (they turn with the camera); they are part of the ground, so a soldier standing on the square covers them, and they stay steady while the square blinks. A move queued during pre-deployment (§10.7) shows the same floor chevrons on its outlined square. Each squad-bar card shows the soldier's chevrons beside its number badge so the marks and the 1–4 keys can be matched. Chevrons are for your own squad only: allied and enemy soldiers still show only their commander's rank and name. **Fix:** on a client the destination square disappeared the frame after the click, before the order had been to the server and back; it now waits for the move to start (up to 1.5 s, after which a refused order's square goes).

> **Changelog (v0.84):** New map **Street Blocks** (§10.8; `/Game/Maps/StreetBlocks`), the first map made for **5v5**. A 96x96 town of six terraced blocks round small courtyards, a hotel and a railway station, with streets between; over a third of the map is indoors. Houses in a block share party walls and every party wall has one **weakened cell** (§9.4), so a squad can blow its way through a block with C4 instead of crossing the street. It is **asymmetric**: the Axis hold the hotel (lobby VP, **6** points a minute) on their side, the Allies the station hall (**5**); the crossroads between them (**3**) and one courtyard on each side (**2**) complete the VPs. **Maps need not be symmetric** (§10): one side may hold the stronger ground, as long as the other has something to win with; a map's VP values are tuned with bot batches until both sides win about equally often. **Deployment zone size is set per map** (§10.4): still one DZ per team, 8x8 unless the map says otherwise; Street Blocks uses **24x10** for 20 soldiers. Added to the lobby map pool and the cook list. Built by `Scripts/Maps/build_street_blocks.py`.

> **Changelog (v0.83):** **Queued moves out of the DZ during pre-deployment** (§10.7). A move order to a cell outside your DZ while the phase runs is no longer refused: the server queues it and the soldier stays where it is. Its route and destination show as a pale dashed ghost line and square with the soldier number (to its own player only). A new order replaces it (a move inside the DZ, or another cell outside it); Stop cancels it. When the phase ends every soldier with a queued move sets off for it at once, as one group order (squad limit §4.3 applied). Bot squads still wait in the DZ. **Stance keys** (§13). X toggles prone and C toggles crouch for the selected soldiers, each going back to standing when pressed again; pressing the other key while prone or crouched switches straight to that stance. This replaces C cycling Standing → Crouched → Prone. With a mixed selection the key sends everyone to its stance, and only stands them up when all of those able to change are already in it. **No numbers on soldiers in the world** (§13). Soldiers no longer carry their squad number (1–4) above their heads, for allies and enemies alike: soldiers you don't command show only their commander's rank and name (and their status line), your own soldiers only their status line. The destination cell of a move order flashes red without a number, the big minimap no longer writes numbers beside your soldiers, and status lines that named another soldier by number now read DRAGGING, MEDKIT (with seconds left), TO CASUALTY and MEDIC COMING. A soldier holding fire keeps its red **HOLD** tag (the number that also turned red is gone). Soldiers are still numbered 1–4 for the selection hotkeys, and the squad bar cards keep their numbers so the keys can be learned there. **Injury marker** (§5.1, §13, §13.4; no gameplay change). An injured soldier on your team (yours or an ally's) now shows a medical symbol, a red cross on white in a small glass panel, above it on the battlefield, with the seconds left before it bleeds out beside it: white, red in the last 10 s (the cross pulses), teal while a medic is treating it and the timer is paused. Enemies never see it. Drawn by each client from the replicated bleed-out timer, never on the dedicated server. **Grenade stuns scale with distance** (§5.1, §7.1, §7.2). A grenade stun now lasts from **10 s** for a soldier on the blast point (a direct hit) down to **3 s** at the edge of the stun radius (2.5 m), linear in distance: about 7.2 s at 1 m, 5.8 s at 1.5 m, 4.4 s at 2 m. This replaces the fixed 7 s (within 1 m, surviving the 10% kill roll) and 5 s (within 2.5 m). The kill zone and kill chance are unchanged; a soldier who survives the kill roll is stunned by the same rule. C4 uses the same 10 s to 3 s over its own 4 m stun radius. Tuning: `GrenadeStunMaxDuration` / `GrenadeStunMinDuration` in `DA_SoldierTuning` (replacing `GrenadeCloseStunDuration` / `GrenadeStunDuration`). The squad-bar card and soldier label already count the stun down from its real length. **Clicks go through walls** (§13; playtest feedback). The cursor now picks the grid square on the ground under it, looking through full walls, window walls, low cover, hay, trees and props: a move, face order or grenade can be aimed at a square behind a wall without turning the camera. Only soldiers catch the cursor (selecting, attacking, dragging), and the cursor still goes through selected soldiers to what is behind them. Pointing at the foot of a wall picks the wall's own square (a move there is refused), and a grenade aimed there lands just past it as before. This reverses v0.69's *the cursor stops at full walls*: hiding the squares behind walls only made players rotate the camera. **Soldiers face the grenade aim** (§7, §13). While the player holds **Alt** to aim a grenade, every selected soldier turns to face the aimed point and keeps facing it while Alt is held, following the cursor as it moves: before the throw, the player sees which way it will go. The aim takes priority over an attack target (firing pauses, the target is kept and fire resumes once Alt is released and the soldier turns back) but not over a throw under way. Walking soldiers keep walking, looking at the aim. On release a soldier standing still with no target keeps looking that way. No turning while stunned, injured, dragging, being dragged or in pre-deployment (§10.7). Server-authoritative: the client sends an aim order only when the aimed square (or the selection) changes, at most 10 times a second, and one release order. **In-match menu** (§13, §13.4). Esc, when there is nothing else for it to cancel (context menu, command wheel or live drawing, tactical map, loot menu, a debug click tool), opens a menu over the dimmed battlefield: **Return to game**, **Settings** and **Quit**. The match keeps running (multiplayer: nothing pauses) and the battlefield takes no clicks or keys while it is open. Settings is the same video / audio / camera panel as the main menu's SETTINGS tab (§3.4.2). Quit first warns that the match goes on without you and a bot takes command of your squad for the rest of it (the existing rule, §4.1 / v0.48), then offers **Leave to main menu** or **Quit to desktop**. Esc goes back from Settings or the warning to the menu, and closes the menu from there. **Camera speed** setting (§3.4.2): 0.5–2.0×, scales camera panning (keys and screen edge) and rotating. **Last-seen ghosts** (§9.3). An enemy soldier that drops out of your team's sight no longer vanishes on the spot: a see-through, desaturated ghost of it stays at the position and pose you last saw for 1 s, then fades out over 0.5 s. The ghost never moves and can't be targeted; seeing the enemy again replaces it with the real soldier. Purely visual, drawn by each client (timings in `USoldierVisualData`). **Wider view out of windows** (§9.3). A soldier right behind a window (on the cell just inside it, standing still, standing or crouched) now looks out as if from the open cell just outside, over everything outside within **80°** of straight out (`UCoverData::WindowViewHalfAngle`, 0 = old behaviour), and is seen from there (sight stays symmetrical). Before, sight lines from its own cell centre had to stay inside the 1 m window cell: only about ±18°. Facing doesn't matter; prone soldiers still can't see out (below the sill). The vision cone widens to match when the soldier faces the window. Grenade blast exposure is unchanged. **Prone at a window spots first** (§9.3, playtest feedback). A soldier lying prone against a window used to see nothing out of it (its 40 cm eyes are below the 90 cm sill), so an enemy walking up outside always came into view before it saw them. Now a soldier lying prone by choice, still and leaning on an adjacent window, peeks over the sill: it sees out through that window from **100 cm** and is **concealed**, spotted by enemies only within **10 m** while it sees out to the full 40 m (the one exception to symmetrical sight). It can't fire from the peek ("CROUCH TO FIRE"); crouching braces it on the sill as before and ends the concealment. With projectile combat its head shows over the sill. Tuning `UCoverData::WindowPeekSightHeight` / `WindowPeekConcealedRange`. Test: `Scripts/Tests/window_peek_pie_test.py` (Play As Client). **Smooth walking** (§10.2). Walking soldiers no longer freeze for a moment at every cell: the server used to stand a soldier still for one tick at each cell centre before starting the next step, and clients chased each 20 Hz update and then waited for the next one. Now the server carries the soldier straight on into the next step, and clients dead-reckon the soldier along its known path between updates, smoothing out corrections. No change to speeds or pathing. Debug: `squad.MoveTrace 1` logs every moving soldier's position each frame on that machine, and `squad.MoveTestShuttle N` walks the local player's soldier 1 back and forth from the client. **Cover protects much more against projectile fire** (§16.1, §16.3, §16.4, §9.1, §5.3; playtest: two soldiers in cover 7 m apart hit each other about half the time). A target in cover against the shooter (§9.2) now adds a one-sigma **aim error of 40 cm** at the target to the shooter's spread (half with its back to the cover), so only a small, bobbing piece of it shows and it is hard to hit at any range. Firing **braced** no longer narrows the spread (×1, was ×0.6): the soldier keeps its head down. Hay lets **50%** of rounds through (was 70%). The hit chance shown uses **64** sample rounds (was 32). Two soldiers braced behind walls or windows 7 m apart now hit 8-9% of the time (was 77%), 3-8% beyond 10 m; hay gives 11-16%. Fire at soldiers in the open is unchanged. Review: `Docs/Balancing/2026-11-30_cover_accuracy/`. **Slower, less precise rifles** (§6, §16.3). Playtesters found the M1 Garand and Gewehr 43 fired too fast and hit too often. Both now fire **28 / 27 rounds/min** (2.1 / 2.2 s between aimed shots, was 40 / 38), take **0.8 s** to aim at a new target or after reloading (was 0.4 s), and have **20 mrad** spread with projectile combat (was 16; machine guns keep 16). The rifles stay equal (same aim time and spread, the same small fire-rate gap). In 40 + 40 bot matches calm shooters hit 22% instead of 31% of rounds at 15-30 m and 10% instead of 16% beyond 30 m; close in nearly every round still hits. Fewer rounds also mean less stress, so the overall hit rate stays about the same (29% against 27%), fights last a little longer and the two sides stay even (22-18). Review: `Docs/Balancing/2026-11-30_rifle_rof/`. **Mouse camera, wheel on Left Ctrl** (§13, §13.2; playtest feedback). Hold the Right Mouse Button and drag to pan (the ground follows the cursor) and hold the Middle Mouse Button and drag sideways to rotate; W/A/S/D, screen edge and Q/E still work. A right press that travels less than 8 pixels is still a Right Click (acting on release). The command wheel moves from the middle mouse button to **Left Ctrl** (hold for the wheel, tap to Ping); a left click while the cursor is in the wheel centre counts as Ctrl + Left Click, so dragging a downed ally still works.

> **Changelog (v0.82):** **Map choice when queuing** (§3.1, §3.4.1). The PLAY tab has a **MAP** row above the mode cards: **Any map** (the default) or one map from the lobby service's map pool (Farmstead, Small House). Only the party leader picks, before searching; the queue bar shows the map being searched for. Matchmaking only puts parties together whose choices agree: the same map, or *Any map* with anything. When every party in a match took *Any map*, the map is random from the pool, as before. A specific map can mean a longer wait when few players are online. **Cover in packaged builds:** walls, low walls, hay, trees and props were missing in the packaged (cooked) game because their meshes are built when the level is edited and cooking leaves those pieces out; cover now builds its meshes when the match starts if they are missing (no gameplay change: cover cells were always registered). **Playtest server** (`Docs/Playtest.md`): the cloud VM now also runs the lobby service, and friends' `Join.bat` starts the game on the main menu signed in to it, so they party up and queue there; its matchmaking starts an Opens match with one player a side after 15 s (playtest setting only; §3.4.1's numbers are unchanged).

> **Changelog (v0.81):** Main menu and lobby, milestone 1 (§3, §14.5). The game now starts on a **main menu** (`/Game/Maps/MainMenu`) instead of Farmstead: a tactical-glass hub with PLAY, SOCIAL, REGIMENT, PROFILE, LEADERBOARDS and SETTINGS tabs, a party panel and a queue bar. Parties and matchmaking run on our own **lobby service** (§14.5, `Backend/LobbyService`), which also hands matches to dedicated servers. **Implemented:** sign-in by name (development), parties (invite by name, accept / decline, 60 s invites, leave, kick, disband when the leader goes), **Opens** and **Ranked** queues (§3.4.1), matchmade servers that load the map for their players, admit only ticketed players and put each party on one team, **Return to lobby** after the debrief, and the SETTINGS tab (§3.4.2). **Planned** (shown as *Coming soon*): friends, messaging, notification centre, block & report (M2); regiments (M3); profile, match history and leaderboards (M4); practice vs bots, custom matches, Opens server browser and news (M5). Party rules clarified (§3.4): everyone is always in a party, a party holds up to 32, the leader leaving also disbands it, only the leader starts or cancels the queue and any party change cancels it.

> **Changelog (v0.80):** Soldiers don't lean on the middle of a full wall (§9.2), and two selection fixes (§13). Beside a full wall (or a truck or tank wreck side) away from its corners and ends, a soldier now stands normally: no shoulder-to-wall pose, its body stays in the middle of its cell, it doesn't turn to face the wall when it arrives and the squad bar shows no **COVER** tag. Before, every full-wall cell counted as cover to lean on, so a soldier against the middle of a wall leaned on it and the squad bar read **COVER: CORNER**. Wall corners and ends, low walls, windows, hay and trees are unchanged. The wall still blocks sight, rounds and grenades as before, and with hit-chance rolls (`squad.Ballistics 0`) it still gives its cover value from the front (half while the soldier faces away, since it no longer turns to it). **Clicks go through selected soldiers:** a soldier's click shape stands up off its cell and on screen covers the cell behind it, so clicking there used to reselect the soldier instead of moving it. Now the cursor passes through selected soldiers to the cell (or soldier) behind them, for moves, facing and grenades alike; clicking a selected soldier's own cell, or an unselected squad-mate, still selects it. **Box selection:** drag with the left mouse button on the battlefield to draw a box; letting go selects your living soldiers inside it (feet, waist or head in the box). A box with none of your soldiers in it leaves the selection as it was. So that a press can turn into a drag, a left click on the ground now sends its move when the button is released rather than when it is pressed (8 px of travel before release makes it a drag, `BoxSelectThreshold`).

> **Changelog (v0.79):** Art direction chosen: a **stylised low-poly diorama** with a painted finish (§2.2; no gameplay change). First step applied to Farmstead, Small House and Main: warm diorama lighting (warm sun with wide soft shadows, cream sky fill with a warm bounce, light warm haze, a gentle warm grade in one unbound post-process volume, by `Scripts/Art/apply_diorama_lighting.py`), and the grass, dirt and water floors retuned to the diorama palette (olive to yellow-green grass with dry patches and 1 m facets, sandy roads, murky olive-teal water, a lighter 1 m grid). Soldier models are unchanged.

> **Changelog (v0.78):** New UI look: **tactical glass** (§13.4; no gameplay change), applied to every screen: HUD layer, minimap, tactical map, loot and context menus, wheels, audio controls, pre-deployment and debrief. Dark glass panels with cut corners and amber accent lines, amber / teal / orange / red status colours, Rajdhani and IBM Plex Mono (OFL fonts, now in `Content/UI/Fonts`), zero-padded monospaced numbers, a segmented stress meter, an amber match-clock window.

> **Changelog (v0.77):** HUD restyled in the field-report style (§13.4; no gameplay change). The squad bar, score bar, VP hold strip, kill feed and notices are now one UMG layer: same information and layout, olive-black panels with brass edges (brass on the selected card), condensed headings and Roboto numbers. The minimap, tactical map, loot and context menus, wheels and audio controls stay on the canvas but share the palette and fonts. The result banner now says "Preparing after-action report" until the debrief (§11.4) arrives.

> **Changelog (v0.76):** Pre-deployment implemented (§10.7). Every match now opens with it (default 180 s, `squad.DeployTime`; bot-only batches and `WatchAIMatch.ps1` skip it unless run with `-Deploy`). The pool, hand-outs and fitting work as specified, with buttons instead of drag and drop: the CO / XO use **+ / −** on the SUPPLY panel (left of the screen; the tactical map moves over), players use **FIT 1–4** and **×** on the LOADOUT panel (Tab). Leftover C4 is lost (buildables can't be looted yet). The test-only MG / SMG soldiers (§6.1, §6.2) are now off by default. Not yet: shading outside the DZ. Small teams get no guns: with one squad the per-squad rates round down to 0 MGs and 0 SMGs (open question).

> **Changelog (v0.75):** Pre-deployment phase specified (§10.7; not yet implemented, numbers provisional). Every match opens with both teams locked in their DZs for a per-map time (default **180 s**; it drops to a 10 s countdown once every player on both teams is READY). Nobody can fight, and the match clock, VPs and score wait. The CO and XO plan the match and share out a **team supply pool**, set per map as amounts per squad (defaults per squad: 0.4 MG, 0.6 SMG, 2 ammo packs, 2 grenades, 1 medkit, 0.4 C4, rounded down), to the squads on a SUPPLY tab of the tactical map. Players fit their own soldiers from the squad stash in a LOADOUT panel; a fitted MG or SMG replaces the rifle. When the phase ends, stashes are fitted automatically and the pool's leftovers go into a **supply crate** in the DZ that either team can loot. Bot-only batches skip the phase by default. The match time limit (§11.3) now counts from the end of pre-deployment.

> **Changelog (v0.74):** In-game UI moves to UMG; first screen is the debrief (§11.4, §13.4). **Debrief:** when a match ends, every player gets an after-action report in place of the old result banner: the result and how it was reached, each team's points by source (kill points, and each VP's points with time held and times taken), a match progression graph (both scores over time, kills and VP captures marked, a strip showing who held the VPs), and a table of every squad (role, rank, name, kills, team kills, losses, captures, kill points earned, ELO change), plus the restart countdown. "Hide report" folds it away to look at the battlefield. The server records it during the match and sends it only when the match ends. ELO change shows "pending" until the post-match ELO service (§14.4) exists; rank stays set by ELO (§12.1). **UI style:** new screens are UMG widgets built in C++ on one shared style kit (palette, fonts, panels); the canvas HUD will be moved over screen by screen. **Planned:** a pre-deployment phase (§10.4) with a team supply pool the CO / XO hand out.

> **Changelog (v0.73):** Move orders respond at once (§10.2; no new numbers). A move order given while a soldier is between two cells no longer waits for it to finish that step: it takes the shortest way to the new destination from where it is, carrying on, turning straight back, or cutting across to the new route's first cell. A dragging or dragged pair still finishes its step.

> **Changelog (v0.72):** Grenade aiming and wall corners (§7, §16). **Grenades land where the player clicks,** anywhere inside a grid square, not at its centre, so one can be dropped into the open part of a wall's square right beside the wall. **Grenades aim through walls:** with the grenade modifier held, pointing at a full wall's face or top aims at the floor behind it, where the cursor ray meets the ground (the highlighted square shows where it will land), so the camera angle never stops a throw round a corner. Moving and facing still stop at the wall. Range (still **10 m**) is measured from the centre of the square thrown from to that point, and the soldier faces that point. Bots still aim at square centres. A grenade resting beside a wall in the wall's own square has its blast judged from the open square on its side, so the wall shields the far side. **Corners stop grenades and rounds:** where two walls meet, the corner square now holds both walls (the crossing wall's end as well as its own run, trimmed as the meshes are) for grenade and bullet collisions. Before, only one of the two was modelled, so a grenade or round could pass through the other wall's end; on Small House a grenade was thrown over a full wall into a room past its corner. Applies to full walls, window walls and low walls.

> **Changelog (v0.71):** Out-of-reach throw orders turn the soldier (§7). A player's grenade order refused because the target is out of reach (**TOO FAR** or **BLOCKED**, e.g. round a wall's corner) now turns the soldier to face the target, like a face order, while it keeps walking its move. It keeps facing that way, so a player can keep clicking the target as the soldier walks and the throw goes ahead as soon as one is in reach. Refusals for other reasons (no grenades, dragging, a throw under way) don't turn it, and a target it is attacking still takes priority once it stops. Bots are unaffected.

> **Changelog (v0.70):** Trees and the vision cone (§9.3, §13). **Trees no longer block line of sight:** a soldier leaning on a tree is peering round it, so nobody can be hidden behind one. A tree still gives its cover against fire from in front (40% with hit-chance rolls; with projectile combat the trunk stops rounds) and still stops grenades. (`UCoverData::bTreesBlockLineOfSight`, now off by default.) **One vision cone:** the cone flashed when a soldier settles into cover is now a single shape from where the soldier stands, its facing ±60° widened to take in what it sees by leaning out past a wall's edge; it used to draw that as a second, overlapping fan. Debug: `squad.VisionFlashDebug 1` keeps the cones on screen and draws them stronger.

> **Changelog (v0.69):** Playtest fixes from Small House (§9.2, §10.6, §13, §16.2). **Soldiers stand up against the cover they lean on:** the body (model and hit spheres) moves **45 cm** from the cell centre towards the cover when it is beside them, braced on it or leaned out past it, and **15 cm** when facing a full-height cover square on (blended by angle, so the rifle doesn't go into it); they used to stand in the middle of their cell, well short of the wall. Tuning `CoverHugSideways` / `CoverHugFacing` on `UBallisticsData`. **The cursor stops at full walls:** pointing at the face or top of a full wall or window wall picks the wall's own cell, so a click can no longer send a soldier to the hidden cell behind the wall (the ground behind low cover, hay and trees can still be clicked). **Leaning out past a wall's edge sees more:** from the open cell beside the wall's end it now sees (and is seen from) everything beyond the wall's row, the open side included; before, only the part back over the wall, and the soldier's own cell couldn't see round the wall's end cell, leaving a blind wedge just past the corner. **The vision cone** shows the normal ±60° cone from the soldier's cell plus, for each wall edge it leans out past, a half-turn fan of what it sees from that open cell (it used to draw only a narrow fan, on the open side). **Small House:** the bedroom block's two long outer walls each have a window, as in the source map (new mesh `SM_Wall_Wood_Window`).

> **Changelog (v0.68):** New map **Small House** (§10.6; `/Game/Maps/SmallHouse`). A 44x44 map built from a screenshot of an older game's map: a ruined house of 2.6 m wooden stockade walls (full walls) holding two VPs, **Beds (8 points a minute)** and **Main (6)**, and in front of each deployment zone a stone-walled yard (low walls) holding that side's home VP (**3**). Its symmetry is diagonal: the two sides deploy in opposite corners, and the cover on cell (X, Y) is the same as on (43 − Y, 43 − X). New wall mesh `SM_Wall_Wood` / `_B` (plank stockade) for the house. Built by `Scripts/Maps/build_small_house.py`. Camera start (§13): the camera now also turns to look from the player's own DZ towards the middle of the map (it used to keep the player start's heading, so the side whose DZ isn't by the player start began looking off the map).

> **Changelog (v0.67):** **Projectile combat is now the game's combat model** (§16, §5.3, §9.1). `squad.Ballistics` defaults to **1**: every rifle, submachine-gun and machine-gun round is simulated on the server, and cover protects by physically hiding the body instead of by flat percentages. The hit-chance roll stays behind `squad.Ballistics 0` for comparison (`AIMatchBatch.ps1 -Rolls`, `WatchAIMatch.ps1 -Rolls`; the old `-Ballistics` switch is gone). §16 is no longer marked experimental. In 20 4v4 bot matches with the v0.66 bots (sides swapped in half): wins 10-10, every match decided, 28% of rounds hit (rolls: about 65%), half the deaths by 66 s (rolls with the same bots: 43 s; with the old bots: 20 s), and rush success fell to 32%, so charging across open ground now loses more often than it wins (§11.2). No numbers changed.

> **Changelog (v0.66):** Smarter play-test bot (§11.1; AI only, no rule changes). Bots used to walk their soldiers straight to the VPs and fight wherever they stopped, so 95% of shots were at soldiers in the open and fights were over in about 20 s. They now advance from cover to cover in **bounds** (up to 12 m, or 7 m near a VP they don't hold or in contact) and pause in cover between them, with half the squad covering the other half once contact is expected. A soldier crosses ground an enemy can see only while that enemy is pinned (under fire or badly stressed); medics wait the same way. A soldier caught in the open under fire breaks for the nearest cover, a badly stressed one behind hay or a low wall goes prone until it recovers, and one that can't hit an enemy in cover moves round to a cell that cover doesn't protect (one flanker per squad at a time). Slots in a VP favour cells that can see the enemy. Bots now notice an enemy the team spots off screen after 1.5–3 s, because the minimap shows it. Bots stand a prone soldier up before moving it (a soldier treated with a medkit used to crawl for the rest of the match). Measured over 20 4v4 matches (`Docs/Balancing/2026-11-27_bot_tactics/`): shots at targets in the open 95% → 78%, half the deaths by 43 s (was 23 s), shots within 5 m 22% → 6%. New bot tuning on `ASquadBot` (Advance, Flank and Cover categories).

> **Changelog (v0.65):** Cloud playtest server (§14.1; tooling, no rule changes). Until the GKE / Agones backend exists, friends' playtests run on one Google Cloud Windows VM hosting the dedicated server (`Docs/Playtest.md`). Server and clients carry a **build ID**; a playtest server refuses a client of another build and tells the player to update (the launcher updates itself). New server settings: `squad.BuildId`, and `squad.RestartAfterMatch` (a dedicated server reloads the map that many seconds after a result, or as soon as every player has left).

> **Changelog (v0.64):** Watching bot matches (§11.2; testing only, no rule changes). `Scripts/WatchAIMatch.ps1` starts a local dedicated server where bots run every squad (default 4v4) and opens a client to watch it. New server setting `squad.BotsKeepSquads`: a joining player only watches, taking over no squad.

> **Changelog (v0.63):** Submachine guns (§6.2, _provisional_). The **Thompson** (Allied) and **MP 40** (Axis) are close-quarters weapons for fighting inside buildings: 4-round bursts at their cyclic rate with a 0.4 s pause, quick 0.2 s aim, no set-up, strong per-round accuracy within 8 m that falls away fast, and a **25 m** maximum range (rifles 40 m). Both have their own ammo (Thompson 30-round magazine, 180 carried; MP 40 32, 192). Each SMG round puts **0.3×** the usual stress on its target (3.6 instead of 12, new per-weapon `StressScale`, §8.2), so their many rounds don't pin targets out to 25 m. No squad type carries one yet: for testing, soldier 3 of every player-commanded squad starts with its faction's SMG (`TestSubmachineGunSoldier`). `squad.DemoMG smg` compares them with the M1 Garand at close range.

> **Changelog (v0.62):** Rush measure for AI test matches (§11.2; tooling, no rule changes). Match records gain a position track (`_track.csv`: every living soldier's cell, stance, moving, leaning on cover, spotted, under fire and state every 0.5 s). `analyze_match_stats.py` uses it to find **rushes**, soldiers that charge into close range across open ground, and reports how often they win the fight against how often a covered approach does. This watches the risk that sank Divided We Fall's tactics (see `Docs/Predecessors.md`): charging beats careful play. First batch (10 4v4 matches on Farmstead): rush success 48% against 47% won for covered approaches, so charging is about as good as careful play under bot tactics.

> **Changelog (v0.61):** Points victory on a match time limit (§3.5, §10.3, §11). Each team now scores points: **4** each time an enemy soldier dies (by who died, so bleed-outs count and a team kill scores for the enemy), and each Victory Point earns its owner its own **points per minute** (default **2**, so 20 for 10 minutes; contested still counts). Map makers can raise a VP's value to make it worth fighting for. The **Match Time Limit** defaults to **20 minutes** and each map can set its own; when it runs out the higher score wins, and level points are a draw. Annihilation and holding every VP for 5 minutes still end the match at once. A live score bar (tug of war, with the match clock) sits at the top centre of the screen, and the result banner shows each team's points with kills and VPs listed apart. How much of the score to show during a match is still open (§11.3).

> **Changelog (v0.60):** Leaning out on either shoulder (§9.2). A soldier leaning out past a wall's edge holds the rifle on the shoulder of the side it leans out: right shoulder past a right-hand edge, left shoulder (the mirror image) past a left-hand edge, firing included. At a doorway or a wall end with open ground on both sides, turning towards either side of the wall switches the shoulder, so it can look out either way and stay in cover. Facing the wall squarely, it leans out to the right. Only the pose and hit spheres follow the chosen side; what it sees is unchanged.

> **Changelog (v0.59):** Farmstead's VP B is now inside a farmhouse (§10.5). The walled yard is replaced by a 16x16-cell building (cells 25–40, 24–39) whose walled keep holds the VP. From either side you go through a front foyer or a side door into a corner room, then along a side corridor (with a baffle wall) to one of the keep's two doorways, which face east and west, not toward either deployment zone. The keep's wall facing each foyer has two windows and a weakened cell (32, 28 / 32, 35) that C4 can open, replacing the yard's weakened walls. Crates and barrels give cover inside the keep and foyers. The map stays mirrored. Also fixes wall corners: the weakened walls beside the old yard's and the C room's corners stopped 35 cm short of the corner post, leaving a visible gap. In 40 bot matches (sides swapped in half) every match was decided, the south side won 21 and the north 19, and bots took and held the keep. Built by `Scripts/Maps/build_farmhouse_b.py`, which holds the plan.

> **Changelog (v0.58):** Stress raised so it matters in a fight (§8.2, §16.5; _provisional_). Each round fired at a soldier now adds **12 stress** (was 5), still reduced by cover: 6 behind a low wall. New **casualty stress**: when a soldier is injured or killed, every living squad-mate within **10 m** gains **20 stress** (not on a bleed-out; cover doesn't reduce it). In the projectile model each round passing within 1.5 m adds **8** (its own value, since one round can stress several soldiers). In 4v4 bot matches about half of all soldiers now reach the Minor tier and a quarter Major (was 1% and none), and over a third of shots are fired with a stress penalty, without changing who wins. Fights are no longer (half of all deaths still by about 20 s): trials of a moving-target accuracy penalty and an aim-settling penalty after a move didn't slow them either, because bots fight in the open; those weren't adopted. Machine guns (§6.1) suppress about 2.4× faster as a result. `AIMatchBatch.ps1 -Tuning` sets data-asset values for a batch (§11.2). Review: `Docs/Balancing/2026-11-25_tempo_stress/`.

> **Changelog (v0.57):** Gewehr 43 aim time **0.45 s → 0.40 s** (§6), the same as the M1 Garand. Bot test matches showed the 0.05 s gap decided most open-ground duels: soldiers that stop at the same moment open fire about together, and the first hit usually wins. On an empty test map the Allies won 67-13; with equal aim times 48-32. The other trade-offs (Garand: faster fire, better short range; Gewehr 43: better mid and long range, 10-round magazine, faster reload) are unchanged. On Farmstead: Allies 43, Axis 36; south 38, north 41 (80 matches, sides swapped half the time). Review: `Docs/Balancing/2026-11-25_faction_balance/`.

> **Changelog (v0.56):** Simultaneous shots (§5.3; implementation, no new numbers). Shots fired in the same server tick now land together: a soldier killed by a shot in that tick still fires its own. Before, the server updated soldiers one after another, so whichever it updated first (the Allies, placed in the level first) could kill the other before it fired. In bot test matches that alone gave the Allies about 60% of wins with identical rifles on an empty map; with this change it is about even. `squad.SimultaneousShots 0` brings back the old order for comparison. Finding, not a rule change: the rifles still give the Allies an edge on open ground, mostly from the Garand's shorter aim time (§6). Review: `Docs/Balancing/2026-11-25_faction_balance/`.

> **Changelog (v0.55):** Farmstead made fair (§10.5). Bot test matches showed the old layout favoured the south start side: it won 31 of 33 decided 4v4 matches, whichever faction started there. The north half of the map is now a mirror image of the south half, across the line between rows 31 and 32, so both sides meet the same ground. VP B is now a walled yard (window walls with a doorway on each side) instead of the farmhouse's south doorway, and VP C's walled room has a doorway and windows on both its south and north sides. The barn's north rooms, the farmhouse and the north ponds are gone. The two weakened walls, both in the north half before, are replaced by four in mirrored pairs, one beside each doorway of the B yard and the C room. Deployment zones, VPs and squads are unchanged. In 80 bot matches with sides swapped half the time, the south side won 42 and the north 36 (2 timeouts). With the side bias gone, the Allies won 48 to 30: the M1 Garand (faster aim and fire, §6) wins open first-shot duels, an open faction-balance question. Built by `Scripts/Maps/mirror_farmstead.py`, which replaces `build_farmstead.py` as the record of the layout. Review: `Docs/Balancing/2026-11-25_map_bias/`.

> **Changelog (v0.54):** Bleed-out (§5.1, §5.2, §11, §11.1, §13; _provisional_). An Injured soldier now dies **75 s** after it was injured unless a medkit treatment finishes first. The timer pauses while a medic is applying a medkit to it; dragging doesn't pause it. A treated soldier that is injured again starts a fresh 75 s. The death is credited to whoever fired the injuring shot, and the kill feed shows that shot's rifle and chance with "bled out". The squad bar shows **BLEEDING Ns** (**INJURED Ns (MEDIC)** while being treated) and the soldier's status line **INJURED - BLEEDING Ns**. This closes the gap where a match could never end with only injured soldiers left (§11): bot test matches timed out in 6-11 of 40. The play-test bot sends a medic from up to 30 m (was 12 m) once a squad-mate has 45 s or less left, if the medic can get there and finish in time. Tuning: `BleedOutTime` in the soldier data asset (0 turns it off); `UrgentBleedOutTime` / `UrgentMedicDistance` on the bot.

> **Changelog (v0.53):** Camera start (§13): each player's camera now starts over their own squad. It used to start at the map's single player start on the Allied side, so an Axis player began looking at the enemy. Playtesting with friends is documented in `Docs/Playtest.md` (tooling, no rule changes).

> **Changelog (v0.52, `ballistics-prototype` branch only):** Combat-model comparison tooling (§11.2, §16.7; no gameplay change). New firing-range demo `squad.DemoCombat` (headless via `Scripts/CombatModeDemo.ps1`) runs identical lanes under both rule sets: hit rate by target set-up (open standing / crouched / prone, braced or prone behind hay, low wall, window) and range 4-40 m, and full engagements (rounds and seconds to injure and to finish off). AI-match shot records gain `shooter_braced`, `target_injured`, `exposure_pct` and `hit_part`. `Scripts/Tests/compare_combat_modes.py` builds the comparison; first results in `Docs/Balancing/2026-11-23_combat_modes/`.

> **Changelog (v0.51, `ballistics-prototype` branch only):** Experimental projectile combat (§16, new), off by default behind `squad.Ballistics 1`. Every rifle round is a server-simulated projectile that leaves the muzzle with a random angular spread and stops on the ground, on cover or on a soldier's body parts, so cover protects by physically hiding the body and the angle of fire matters. Soldiers brace on low cover (crouched, rifle on top, head showing) and duck while reloading. Friendly rounds injure but never kill. Rounds passing close stress soldiers. The hit-chance roll (§5.3) and flat cover reductions (§9.1) are unchanged and still used with the switch off. AI test matches take `-Ballistics` (§11.2).

> **Changelog (v0.50):** Low-poly explosions (§2.1, §7.1, §7.2, cosmetic only). Grenades and C4 now go off with a flat-shaded explosion instead of an orange ball: a white flash with streaks, an orange fireball that burns down to soot, grey-brown smoke rising for about 4 s, dirt clods thrown up, low dust puffs rolling out along the ground to about the stun radius (in place of the old orange stun disc), and a scorch mark that fades after about 14 s. C4's is about 1.4 times larger. Each client draws its own; the dedicated server draws none. Blast rules and radii are unchanged.

> **Changelog (v0.49):** Low-poly floor art (§2.1, cosmetic only). The ground, roads, ponds and building floors now use procedural world-space materials instead of flat colours: faceted olive grass with lighter and dry patches, gravelly dirt roads, faceted water with a gentle shimmer, floorboards inside intact buildings and flagstone inside ruined frames. The 1 m grid lines stay on every surface. Floors are drawn only: grid cells, cover and movement are unchanged.

> **Changelog (v0.48):** Several squads per team (§4.1, §4.3, §11.1, §11.2; implementation of existing rules, no new numbers). A team can now hold more than one squad, one per player: a joining player takes the first squad of their team that no other player commands, and a player leaving hands only their own squad back to a bot. The squad cohesion limit (§4.3) holds each squad together, not the whole team. Every squad no player commands gets its own bot; a team's bots see each other's VP assignments and spread over the VPs, and won't grenade any friendly soldier. For testing, `squad.SquadsPerTeam` copies the level's squad into each deployment zone (Farmstead was built for 1 squad a side, §10.1). New AI test matches (§11.2) record every shot, hit, grenade blast, medkit, capture and stress level to files for balancing.

> **Changelog (v0.47):** Networked play (§11.1, §14.1; implementation, no rule changes). Soldiers, grenades and loot piles are now simulated only on the dedicated server and replicated to every client; every order a player gives (move, stop, face, attack, stance, hold fire, grenade, drag, medkit, loot) is sent to the server, which checks the soldier is that player's before running it. Until matchmaking assigns teams (§12, §14.2), each player who joins goes to the team with fewer players (Allies on a tie). A dedicated server waits for its first player before the match starts and bots take empty teams (`squad.MinPlayers`, default 1); a player joining a bot-run team takes that squad over, and a team every player has left goes back to a bot. Development and tests now run as a dedicated server with networked clients. The debug menu's Restart (§13) restarts the match on the server, so every client restarts with it.

> **Changelog (v0.46):** Cover props (§9.5, _provisional_). Wells, water troughs, crate stacks, barrels, woodpiles, sandbags, hay carts and abandoned vehicles can be placed as cover. Each uses an existing cover type: a truck or tank wreck is full cover that blocks sight like a wall, a car and the small props are low walls, a hay cart is hay. Multi-cell props are solid blocks, so grenades can't drop between their cells.

> **Changelog (v0.45):** Low-poly cover art (§2.1, §9.4, cosmetic only). Cover pieces now use the low-poly set from `SourceArt/Environment` instead of placeholder boxes: plaster walls and windows, stone low walls, hay bale stacks and oak / apple trees (apple trees in the orchard around VP A). Weakened walls use their own cracked, notched wall mesh. A breach leaves a broken-stub-and-heap mesh on each cell and throws debris-chunk meshes. Gameplay sizes are unchanged: the meshes match the `UCoverData` heights and the old placeholder footprints.

> **Changelog (v0.44):** MG 42 faction parity (§6.1, provisional). The MG 42 now fires **5-round bursts with a 1.3 s pause** (was 7 rounds, 1.2 s). It had put out about 45% more stress per second than the M1919, because stress comes from every round fired. Now it sustains 3.38 rounds/s against the M1919's 3.25 and pins a soldier behind a low wall in about 12.6 s (M1919: 11.9 s). Its lower accuracy keeps its hit rate slightly below the M1919's. Its bursts stay short and fast (5 rounds in 0.2 s).

> **Changelog (v0.43):** MG set-up pose, a fire-timing fix and the MG demo (§6.1). **Set-up pose (cosmetic):** as the 2 s set-up runs, the gun swings from the gunner's hands onto what is in front of it. Prone, the bipod rests on the ground; behind hay, a low wall or a window sill the legs fold and the barrel lies on top. Set up, the gun kicks back slightly per round instead of playing the rifle's fire clip. Standing or crouched in the open there is nothing to rest on, so the gun stays in the hands (an open question). **Fire timing:** the time left over after a shot now carries into the next for every weapon. Before, a rifle lost the leftover part of each frame, so on a slow tick it fired measurably slower (on a 30 Hz server about 2%). A machine gun fires every round of a burst that falls due within one frame. **Demo:** `squad.DemoMG [terrain|stats|all] [trial seconds]` shows the set-up on each kind of ground and measures the M1 Garand against both MGs (6 / 15 / 30 m; exposed, hay, low wall; plus a crossing run). Results go to `Saved/Demo/MG`. Tuning is unchanged; the measured findings are under §6.1.

> **Changelog (v0.42):** Machine guns (§6.1, provisional). An Allied **M1919 Browning** and an Axis **MG 42**. Both are belt-fed, fire **bursts** where every round gets its own hit roll and adds stress like a rifle shot, and must be **set up** first: **2 s** standing still, facing where they will fire, before the first burst. Set up, the gun fires across a **90°** arc and prefers automatic targets inside it. Moving, a change of stance, anything that takes the gunner's hands, or a target or facing order outside the arc tears it down. Each MG has its own ammo (250-round belt, 500 rounds carried). The squad bar shows a belt as a fill bar instead of pips, with **SETTING UP** / **MG SET UP** tags. No squad type carries an MG yet. **For play testing**, soldier 2 of every player-commanded squad starts with its faction's MG instead of a rifle (`TestMachineGunSoldier` on the game mode, 0 turns it off). Bot squads keep rifles. All numbers are provisional.

> **Changelog (v0.41):** Master volume and mute (§13). A small audio widget sits at the top left of the screen: a speaker button that mutes and unmutes all sound (the icon turns red with a cross, and the label reads MUTED), a master volume slider (click or drag; moving it also unmutes) and the volume in percent. The speaker shows one to three sound waves by volume. Clicks on the widget never reach the map. It is hidden while the debug menu or a debug click tool uses that corner. The settings are local to the player (never sent to the server) and are saved in `GameUserSettings.ini`, so they carry over between matches and sessions. Default: 100%, not muted.

> **Changelog (v0.40):** Combat sounds (§2.1, cosmetic). Every rifle shot plays a gunshot at the muzzle, a reload plays the clip-ejection sound at the soldier, and grenades and C4 play an explosion when they go off. One M1 Garand recording is used for both rifles for now. Sounds fall off with distance from the camera. Fire and reload sounds are set per rifle on `UWeaponData` (`FireSound`, `ReloadSound`); the explosion and the shared distance falloff are on `USoldierVisualData` (`ExplosionSound`, `CombatSoundAttenuation`). Not played on a dedicated server.

> **Changelog (v0.39):** Cover stops grenade blasts, and a move path line (§7.1, §13). **Blast cover:** cover between where a grenade goes off and a soldier now shields that soldier from both the kill roll and the stun. Judged when the grenade goes off along the line between the two cell centres, the same way sight lines are traced (§9.3). Full walls, wall corners and trees always shield. Hay bales, low walls (and rubble) and windows shield too, unless the soldier is right up against that cover cell (diagonals included) with its head above the top or the window sill. A standing or crouched soldier peering over low cover or through a window is caught, but one that **drops prone before the grenade goes off** is shielded. A soldier leaning out past a wall's edge is also exposed from the open cell beside the wall's end. C4 is unchanged: no cover shields its blast. The play-test bot drops prone behind low cover or a window instead of running when that would shield it, and ignores a grenade that cover already blocks. **Move path line:** each of your moving soldiers shows a dashed red line on the ground along the route it is taking to its destination cell, flowing toward it and ending in an arrowhead. It is brighter for selected soldiers and shrinks as the soldier walks. Own soldiers only.

> **Changelog (v0.38):** Grenade step back only when moving (§7). A soldier steps back onto its previous cell to throw only if it was moving when the throw was ordered. A soldier standing still throws where it stands: the **0.5 s** wind-up starts at once and the pin is pulled during it, as before v0.37.

> **Changelog (v0.37):** Grenade rework (§7, §7.1, §7.2, §5). **Range:** grenades can be thrown at most **10 m** (was a provisional 30 m), measured from the cell the soldier throws from. **Blast:** the stun area is now **5 m across** (stun radius **2.5 m**, was 4 m); the 1 m kill zone (10% kill, else 7 s stun) is unchanged. C4 keeps its old blast (1 m / 4 m), now set by its own `C4KillRadius` / `C4StunRadius` instead of the grenade radii times `C4BlastRadiusScale`. **Step back:** to throw, a soldier finishes the step it is on, then **steps back one cell** onto the cell it came from, walking at its stance's speed and still facing the throw, while taking the grenade out and pulling the pin. Only then does the **0.5 s** wind-up start, and the grenade is thrown from that cell. If the previous cell can't be stepped to (taken, blocked, it is the target, or the soldier has none yet), it steps to the free cell directly away from the target, or the one either side of that; with none free, or if it is Shocked, it throws where it stands. Firing stays paused for the whole sequence, and a move order, stun or death before the release cancels it without using the grenade. This makes a throw take longer and moves the thrower, so a grenadier can be caught and shot mid-throw. New animations: a step back with pin pull, and a throw starting with the pin already out, for each stance.

> **Changelog (v0.36):** Developer debug menu (§13, development builds only, not part of the game). **F6** opens a panel top left with live info (net mode, fps, game speed, the grid cell and soldier under the cursor), world toggles (reveal all, bot AI, bot debug view, god mode for player squads, game speed 0.25×–4×, pause, VP win time override, breach all walls, restart), actions on the selected soldiers (set stress, heal, injure, stun 5 s, kill, restock to the starting loadout), actions on every enemy (injure, kill, stress 0 / 100) and click tools (teleport the selection, or heal / injure / stun / kill the soldier clicked). Every action runs on the server. It is compiled out of shipping builds, and a dedicated server outside the editor refuses it unless `squad.AllowDebugMenu 1`.

> **Changelog (v0.35):** Destructible walls and buildables (§4.2, §7.2, §9.4, §10.5, §13.2, §13.3). Some maps have **weakened full walls**, which look cracked and act as normal full walls until breached. Farmstead has two: the barn partition (54–56, 35) and the farmhouse partition (31–33, 37). A **Build** slice on the command wheel opens a buildables sub-wheel for every player. For the CO, XO and planners it is the 10th slice. Each soldier carries **1 C4** and **1 Wall Reinforcement**, and placing either takes **7 s**, channelled from an open cell against the wall's face. Any order other than a face order cancels the placement without spending the item, and so does being stunned, injured, killed or dragged. C4 detonates after a **5 s** fuse (_provisional_). It breaches the wall into walkable rubble that gives Low Wall cover (50%) and scatters debris. Its blast hits soldiers with the frag grenade's effects: friendly fire applies, and the wall doesn't shield them. A reinforced wall can't be breached, but a charge on it still blasts soldiers. Finishing a reinforcement while a charge on that wall is still on its fuse makes the charge a dud.

> **Changelog (v0.34):** Leaning out round building corners (§9.2). A soldier at the end of a full wall that carries on away from it (a building corner, or the end of a wall running the way it faces) now leans out sideways past the edge when it leans on that wall, and looks down the wall's outer face. It sees, shoots and is seen from the open cell beside the wall's end, covering everything beyond that cell's row from that open column outwards. Before this, only a soldier behind a wall's face could lean out, so at a corner it saw nothing down the side of the wall. Whether a wall carries on is judged from the neighbouring cells, because corners are single-cell pieces. If both sides of a wall's end are open, the soldier leans out on the side it is turned towards. Cosmetic: while leaning out, the model slides **15 cm** sideways towards the open side (`PeekSideShift` in the soldier visual data). That is just enough for the rifle to clear the wall and point down its face, and the soldier stays tucked in at the corner. The vision cone of a soldier leaning out (§9.2 overlays) now fans out from the wall's corner over the open side only: from straight along the wall to 60° off it. It no longer spills over the wall or into the building, and every cone's rays now stop at full walls.

> **Changelog (v0.33):** Free facing, grenade priority and movement / cover overlays (§7, §9.2, §13). **Facing:** a face order (Shift + Left Click on ground) works at any time. A walking soldier given one keeps looking that way and walks on (the animation doesn't show it yet), and it no longer cancels a medkit treatment. It still drops an attack in progress, and a soldier with no explicit target still turns to engage a visible enemy once it stands still (§5.3). A move order without a later face order faces the way of travel as before. **Grenades:** a soldier that is firing now pauses its fire and turns to face the throw (previously it kept facing its target); after the release it finishes the throwing motion for **0.4 s** (_provisional_, `GrenadeFollowThroughTime`) before it turns back and resumes firing. **Overlays** (own soldiers only, cosmetic): a faint circle on the ground marks how far the selected soldier(s) can be sent before the squad cohesion limit (§4.3) cuts the move short; hovering a free cell next to cover with a soldier selected shows the arc of fire each adjacent piece of cover would protect against there, the cover it will lean on when it arrives bright green with its value (e.g. "-50 LOW WALL") and the rest dim amber with the reduced back-turned value; and when one of your soldiers has turned to lean on cover a cone of what it can see (±60° of its facing, up to the 40 m sight range, cut off by cover as §9.3) flashes up for about 2 s.

> **Changelog (v0.32):** Hold fire added (§5.3, §13). **H** toggles hold fire for the selected soldiers (a mixed selection all switch to holding; H again releases them). A soldier holding fire never picks targets on its own, so it doesn't waste ammo on enemies in hard cover it has little chance of hitting; turning it on also stops any fire in progress. An explicit attack order still fires, and once that target is gone the soldier goes back to holding. Grenades, moving and everything else are unaffected, and it stays on until released (stuns and injuries don't clear it). Shown to its own team only: the soldier's number turns red with a red **HOLD** tag above it (kept short so tags of soldiers 1 m apart don't run together), and on its squad-bar card a red stripe along the top and a solid red **HOLD FIRE** tag that always comes first. The squad-bar card's idle tag now reads **Ready** (was "Holding", to avoid confusion).

> **Changelog (v0.31):** Soldier models and animation (§13, §2.1). Soldiers are now low-poly uniformed models: Allied US infantry (olive drab, M1 helmet, khaki webbing and leggings) and Axis German infantry (field grey, stone-grey trousers, black leather, dark grey helmet), on one shared skeleton. Each holds the model of the rifle it actually carries (M1 Garand / Gewehr 43; a looted rifle changes the model), and the team's grenade (Mk 2 / Stielhandgranate 24) appears in the hand during the throw and is what flies. Animations: idle, aim and recoil, run (standing), crouched run and prone crawl (paced to the real movement speed), reload (timed to the reload), stance changes, the grenade throw (its release lands exactly at the end of the 0.5 s wind-up, the rifle moves to the left hand), leaning on cover (low cover: rifle rested on top; full walls and trees: shoulder to the cover; at a wall's end: leaning out past the edge), stunned, injured (lying and crawling), dragging, and death (standing deaths fall backwards and lie face-up, prone deaths stay face-down; corpses are greyed and drop their rifle). Purely cosmetic: no gameplay value changed.

> **Changelog (v0.30):** Medkits implemented and clarified (§5.2), with a right-click context menu (§13). **Right click no longer moves soldiers**: Left Click moves and selects. Right clicking an injured ally (on the battlefield or on its squad-bar card) opens a menu at the cursor with **Use medkit**. The nearest selected soldier able to treat does it (otherwise the nearest one in the squad); if it isn't next to the patient, it walks over first. "Adjacent" means the medic's own cell or any of the 8 around it (diagonals count, like looting). The 7-second treatment starts once both are still; the medic can't shoot during it. Any new order to the medic, the medic being stunned, injured, killed or Shocked, or the patient dying, being dragged or crawling out of reach stops it, and the medkit is kept: it is only used up when the treatment finishes. The treated soldier is Active again and stays prone. Only Active soldiers can treat, never themselves, and one medic per patient at a time. The play-test bot uses medkits too (§11.1).

> **Changelog (v0.29):** Command wheel and pings added (§13.2). Holding the **middle mouse button** opens a radial command wheel at the cursor, on the battlefield, minimap or tactical map. Every player gets **Spot** (enemy spotted here; snaps onto a visible enemy within 1.5 m) and **Ping** (look / go here); a quick tap of the middle mouse is a Ping. Players with planning rights also get Push, Hold line, Route, Defend, Attack, Rally and Erase, so plans can be drawn live in the play area. Push / Hold / Route start where the wheel opened and follow the cursor until a left click places them. Players who aren't CO or XO also get Request orders. Plan marks are now also drawn on the battlefield itself, and pings show on the battlefield (with an arrow at the screen edge when off screen), the minimap and the tactical map. Pings are team-only. Provisional: Spot lasts 10 s, Ping 6 s, at most one ping per player every 0.5 s and 3 up at once.

> **Changelog (v0.28):** Tactical map and match command roles added (§13.1). **M** (or the expand button in the minimap's corner) opens the map maximised in the middle of the screen. Each team's highest-ELO player is its **Commanding Officer (CO)** and the second-highest its **Executive Officer (XO)** (ties: whoever joined first); these match roles are separate from regiment roles (§12.3). The CO and XO, and anyone they give planning rights to, draw the team's plan on the map: Push arrows, Hold-line lines, freehand Routes, Defend shields, Attack targets, Rally flags and Enemy markers. The plan is shared with the team only (never sent to the enemy) and also shows on the minimap. Any other player can **Request orders**, which marks their squad's position and alerts the CO and XO until one of them acknowledges it. Provisional limits: 40 marks per team (the oldest goes), one open request per player, 15 s between requests, unanswered requests expire after 60 s.

> **Changelog (v0.27):** Squad cohesion limit added (§4.3): a squad's two furthest-apart living soldiers may never be more than **30 m** apart, measured in a straight line between cell centres and judged on where each soldier is heading. A move order that would break it is shortened to the nearest reachable cell within the limit and the soldier shows **SQUAD LIMIT**; group moves keep their formation and stop where the soldiers left behind allow (§13). Stunned, injured and dragged soldiers count; the dead don't. The play-test bot only holds Victory Points that fit inside the limit together and takes the others in turn (§11.1).

> **Changelog (v0.26):** Minimap added (§13): bottom left of the screen, showing the whole grid with cover, Victory Points, Deployment Zones and the camera's view, your soldiers with facing cones, allied soldiers, and only the enemies your team can currently see. It is turned so your own Deployment Zone is at the bottom. Left click or drag on it to move the camera there; clicks on it never reach the map. Double-tapping a soldier's number key (1–4) moves the camera over that soldier.

> **Changelog (v0.25):** Weapon range bands shortened to Short ≤8 m, Mid ≤20 m, Long ≤40 m (were 10 / 30 / 60 m); accuracies unchanged (§5.3). Maximum sight range added: **40 m**, matching the rifles' Long range, so nothing is spotted that can't be shot at (§9.3). Play-test bot now plays like a person (§11.1): it sees through a simulated camera with the player's angle, field of view and zoom limits, notices enemies only on its screen after a reaction delay, issues orders one at a time, and usually lets soldiers finish their moves instead of stopping them the moment an enemy appears.

> **Changelog (v0.24):** Automatic target acquisition implemented for every soldier (§5.3). A soldier with no explicit attack order engages the enemy it can see with the highest hit chance, but only while standing still: it doesn't break off a move to shoot. It swaps to another automatic target only for a shot at least 5 points better (provisional), drops an automatic target silently when it goes out of sight, and doesn't auto-acquire with no ammo for its rifle or while dragging. An explicit attack order overrides it until that target dies or is lost.

> **Changelog (v0.23):** Victory conditions implemented (§11). Clarified: a contested VP keeps its owner (§10.3), so it still counts as held for the VP win timer; any moment the same team doesn't own every VP resets the timer. If both squads are wiped out at the same moment the match is a draw. The match ends with a Victory / Defeat banner and the game pauses; while one team holds every VP the time left is shown at the top of the screen. Play-test AI bot added (§11.1): a squad no player commands is driven by a server-side bot. Console: `squad.Bot 0/1`, `squad.VPWinTime <seconds>`.

> **Changelog (v0.22):** Victory Point capture rules and Deployment Zones added (§10.3, §10.4). Each team has an 8x8-cell Deployment Zone at its own edge of the map where its squad starts. A Victory Point belongs to the last team that had soldiers in it while the other team had none: it starts neutral, both teams inside means contested (no change), and an empty point keeps its owner. Capture is immediate (no timer). Provisional: only soldiers able to act (not stunned, injured or dead) capture or contest. Farmstead layout defined (§10.5): Allied DZ on the south edge, Axis DZ on the north edge, three 6x6 VPs on the map's centre line (A Orchard, B Farmhouse, C Barn), each the same distance from both DZs. Farmstead is now the default map.

> **Changelog (v0.21):** Looking over low cover (§9.3). A standing or crouched soldier right up against a hay bale or low wall looks over it and sees a prone soldier lying on the other side (and is seen by it). Distant viewers still can't see a prone soldier hidden behind low cover.

> **Changelog (v0.20):** Kill feed added (§13): top right of the screen, one line per kill showing the killer's rank and regiment tag above their name, a rifle or grenade icon with the chance of the roll that killed (the killing shot's hit chance after cover, or the 10% grenade kill chance), the rifle's name, and the victim's rank and name. Ranks are shown as short tags (PVT, PFC, CPL, SGT, SSG, PSG, MSG, 1SG, SGM, WO1, WO2, WO3, CWO) from the rank ladder (§12.1). Kills are reported by the server and sent to every player.

> **Changelog (v0.19):** Aim lines added (§13): a line from each attacking soldier's muzzle to its target, dashed amber while aiming, solid red while firing, grey while reloading, with target brackets and the hit chance.

> **Changelog (v0.18):** Squad bar HUD added (§13): a translucent card per soldier along the bottom of the screen showing kit (rifle, loaded/spare rounds, grenades, medkits), reload progress, stress, health and status (under fire, in cover, spotted, stunned, …). Selected soldiers' cards are highlighted; clicking a card selects that soldier (Shift + click adds or removes it). The loot & trade menu now opens above the bar.

> **Changelog (v0.17):** Standing base speed set to 2.4 squares per second (20% slower than the 3 m/s the prototype ran at; the old 1 square/s figure was never what the game used), so crouched is ≈1.58 and prone ≈0.79 squares per second (§10.2). Grenade stun radius lowered from 5 m to 4 m (§7.1). Throwing a grenade now has a 0.5 s wind-up (pulling the pin, throwing action) before the grenade leaves the hand: the soldier finishes its current step and stops, doesn't fire during the wind-up, and a move order, stun or death during it cancels the throw without using a grenade (§7).

> **Changelog (v0.16):** Stress system implemented (§8). Tier penalties given provisional numbers (fire interval, reload time, aim time, accuracy). Every round fired at a soldier adds 5 stress, hit or miss, reduced by the cover that applies to the shot (§9.2). Cross-fire defined: a squad-mate firing past a soldier within 1.5 m of the line of fire adds 2.5 stress (provisional). Decay starts 1 s after the last stress gain (provisional). Shocked soldiers stop moving and let go of a drag but can still fire, throw and change stance. Values live in `USoldierData`.

> **Changelog (v0.15):** Leaning on cover (§9.2). A soldier is fully in cover only while facing the cover (leaning on it); with its back to the cover it gets half the reduction. Soldiers turn to lean on adjacent cover when they finish a move. Cover doesn't count against an attacker who is up against the same cover from the other side. A soldier leaning on the end of a full wall looks out past its edge and can see, shoot and be shot across the far side of the wall (§9.2, §9.3). Building Window reduction lowered from 70% to 40% (§9.1).

> **Changelog (v0.14):** Looting & trading implemented as an area menu (§5.5). Tab opens one loot / trade menu listing every body (either team) and dropped-item pile on the soldier's own cell or any of the 8 cells around it (diagonals included). From it the soldier swaps rifles (loaded rounds go with the rifle), takes ammo / grenades / medkits, or drops its own rounds, grenades and medkits on its cell for a squad-mate. Ammo is specific to the rifle that fires it. Only Active soldiers that aren't dragging can loot; looting is instant and there are no carry limits (provisional). Tab no longer cycles the selected soldier (§13).

> **Changelog (v0.13):** Grenades and cover (§7). Full walls stop grenades at any height (no throwing through or over them). Half walls and hay bales can be thrown over. Windows can be thrown through between sill and top. Trees stop grenades below 4.2 m. Cover pieces are slabs of their real thickness. The thrower picks an arc that clears cover (up to a 10 m lob); if none exists, the throw is refused with "BLOCKED" and no grenade is spent. Cover is also physically solid, so missed rounds stop on it (§9.2).

> **Changelog (v0.12):** Line of sight and team vision (§9.3). Sight lines run cell centre to cell centre between the two soldiers' sight heights (standing 160 cm, crouched 110 cm, prone 40 cm). Cover is solid: hay bales and low walls block sight lines that pass below their top, so a prone soldier behind half-height cover is hidden (and cannot see or shoot over it) unless viewed from an angle that gets round its end, while standing and crouched soldiers see over it. Full walls and trees always block; windows only between sill and top. A player sees an enemy soldier only while one of their own soldiers has line of sight to it, and a soldier can only shoot what it can see. Trees now block line of sight (previously they did not).

> **Changelog (v0.11):** Cover system implemented (§9). Reductions are flat percentage points off the hit chance, and only the best cover applies. Added a provisional Tree value of 40%. New §9.2 Cover Rules: cover objects block movement; cover comes from orthogonally adjacent cells within a 60° arc (outside it the soldier is flanked); full walls block line of sight, and soldiers at a wall's edge get Wall Corner / Edge cover; windows can be shot through.

> **Changelog (v0.10):** Stunned soldiers are knocked prone for the duration of the stun and return to their previous stance afterwards (§5.1, §13).

> **Changelog (v0.9):** Dragging implemented and clarified (§5.4): "within 1 m" is measured centre to centre, so the dragger must be on the same cell or an orthogonally adjacent one (a diagonal neighbour is 1.41 m away); the dragged soldier follows into the cell the dragger has just left; a dragged soldier cannot take orders; the drag ends automatically if the dragger is stunned, injured or killed, or if the dragged soldier recovers from a stun.

> **Changelog (v0.8):** Group moves are anchored on the lowest-numbered living soldier in the selection (normally soldier 1): that soldier moves to the clicked cell and the others keep their positions relative to it (§13).

> **Changelog (v0.7):** Orders given to several selected soldiers are carried out by all of them: every selected soldier throws a grenade at the target cell, and all attack the targeted enemy. Group moves keep the squad's current formation, centred on the clicked cell (§13).

> **Changelog (v0.6):** Weapon range bands defined: Short ≤10 m, Mid ≤30 m, Long ≤60 m, no fire beyond 60 m (§5.3). A rifle hit from 5 m or closer kills outright (§5.1). Provisional grenade values added: 30 m max throw range, 1 s between throws by one soldier, grenades affect both teams (§7). Stance is shown on placeholder bodies by posture (§13). The developer console moves from backtick to F10 because backtick selects all (§13).

> **Changelog (v0.5):** Soldiers are numbered 1–4; the number is shown above each soldier and matches its selection hotkey. Clicking a soldier also selects it. A move order makes the destination cell flash red with the moving soldier's number until it arrives (§13).

> **Changelog (v0.4):** Movement is now 8-directional (diagonal steps allowed, cost √2, no corner-cutting) (§10.2).

> **Changelog (v0.3):** Engine changed from Unity 6.3 LTS to Unreal Engine 5.8.4. Networking, server and implementation notes updated to Unreal equivalents (§2, §14). Added Unreal implementation notes (§2.1). Duplicate v0.1/v0.2 text removed. Gameplay rules unchanged.

---

## 1. Game Overview

Squad Command is a low-poly, WW2-themed multiplayer Real-Time Strategy game developed in Unreal Engine 5.8.4 and distributed through Steam. Players command small squads of soldiers across tactical grid-based maps, competing in team vs team matches. The game features a ranked ELO matchmaking system, a full lobby with social features, and a suite of tactical mechanics centred on cover, suppression, and stress.

### 1.1 Core Pillars

- **Tactical Depth:** Every action carries consequence. Cover, suppression, stress and grenade timing all shape the outcome of engagements.
- **Low-Poly WW2 Aesthetic:** Clean, readable visuals inspired by WW2 theatre, emphasising clarity over photorealism.
- **Social Multiplayer:** Integrated friends system, party lobbying, and ELO-ranked matchmaking.
- **Grid-Based Precision:** Movement and ability execution are snapped to a grid, enabling deterministic, fair gameplay.

## 2. Platform & Technical Overview

| Technical Stack     |                                                                                          |
| ------------------- | ---------------------------------------------------------------------------------------- |
| **Engine**          | Unreal Engine 5.8.4 (source build, required for dedicated server targets)                |
| **Platform**        | PC (Steam)                                                                               |
| **Multiplayer**     | Unreal built-in replication (server-authoritative), Online Subsystem Steam + Steam Sockets |
| **Server Backend**  | Google Cloud Platform (GKE + Agones, Open Match, Cloud Spanner)                          |
| **Art Style**       | Low-poly, WW2 themed                                                                     |
| **Map Type**        | Square, grid-based (scaling dimensions)                                                  |
| **Target Players**  | 2+ (team vs team) up to 32v32                                                            |

The game uses Unreal Engine 5.8.4 for its mature, server-authoritative networking model (actor replication, RPCs, dedicated server builds). Steam handles distribution, friends lists, and lobby infrastructure via the Steamworks SDK (exposed through Online Subsystem Steam), while a dedicated Google Cloud backend handles authoritative match simulation and database storage. All game maps are square grids. All positional logic — including grenade throws, movement snapping, and cover attachment — operates on grid coordinates.

### 2.1 Unreal Implementation Notes

These are recommended mappings of design systems onto Unreal's framework; they guide implementation and may be revised.

| Design Area                     | Unreal Approach                                                                                                   |
| ------------------------------- | ----------------------------------------------------------------------------------------------------------------- |
| **Units / Scale**               | Unreal uses centimetres. **1 grid cell = 1 m = 100 Unreal units (uu).**                                           |
| **Match rules**                 | `AGameModeBase` subclass (server-only): win conditions, VP timers, squad limits, friendly fire.                   |
| **Replicated match state**      | `AGameStateBase` subclass: VP ownership, VP hold timer, match clock, team scores.                                 |
| **Player data**                 | `APlayerState` subclass: team, ELO, rank, selected squad, Steam identity.                                         |
| **Player input / orders**       | `APlayerController` + Enhanced Input (Input Actions + Mapping Contexts). Orders sent to server via Server RPCs.    |
| **Camera**                      | RTS camera pawn (`APawn` + `USpringArmComponent` + `UCameraComponent`), not a possessed soldier.                  |
| **Soldiers**                    | `ACharacter` (or lightweight `APawn`) driven by an `AAIController`; state, stress, inventory replicated.          |
| **Grid & pathfinding**          | Custom grid subsystem (`UWorldSubsystem`) owning cell data, occupancy, cover and A* pathfinding on cells.         |
| **Weapon / squad stats**        | `UPrimaryDataAsset` or DataTables so balancing does not require code changes.                                     |
| **Hit chance / RNG**            | Computed only on the server using a seeded `FRandomStream`; results replicated to clients.                        |
| **Lobby / HUD UI**              | UMG + Common UI.                                                                                                  |
| **Grenades**                    | Server-simulated ballistic arc on grid; clients receive replicated projectile for visuals.                        |
| **Soldier models / animation**  | `USkeletalMeshComponent` on the soldier pawn with a native `USoldierAnimInstance` that picks and cross-fades clips from replicated state (cosmetic only, not ticked on a dedicated server). Models, props and clips live in `USoldierVisualData` (`DA_SoldierVisuals`); rifle models on `UWeaponData`. Clips are hand-keyed by `SourceArt/Characters/Tools/build_soldier_anims.py`. |
| **Cover / environment art**     | Low-poly static meshes built by `SourceArt/Environment/build_ww2_cover.py` (Blender) and imported to `/Game/Environment` by `import_cover_unreal.py`. Pivot at ground level in the centre of the footprint; one cell = 1 m; `UCX_` boxes for collision. `ACoverActor` draws each cell with an instanced mesh picked per cell from the per-type variant lists (`Cover|Visuals`). Cosmetic only. |
| **Floor / ground art**         | One procedural master material (`/Game/Materials/Floors/M_Floor_Master`, built by `Scripts/Materials/build_floor_materials.py`) draws grass, dirt, floorboards, flagstone or water in world space (metres, no UVs or textures) with low-poly flat-shaded facets and the 1 m grid lines; `MI_Floor_*` instances hold the colours. The ground is the `AGridManager` ground material; roads, ponds and building floors are no-collision planes placed by the map build script. Cosmetic only. |
| **Explosion effects**          | `AExplosionFX`, a local, non-replicated actor spawned by each client when a grenade or C4 goes off (never on a dedicated server). It is built from flat-shaded pieces made by `SourceArt/Effects/build_explosion_fx.py` (Blender) and imported to `/Game/Effects` by `import_explosion_fx_unreal.py`. One masked material, `M_FX_Master`, reads colour, glow and dithered fade from custom primitive data, so no material instances are needed. The meshes and material are referenced from `USoldierVisualData` (Effects). Debug: `squad.TestExplosion`, `squad.ExplosionFXFreeze`. Cosmetic only. |
| **Lighting**                   | Each map keeps one directional light, sky light, sky atmosphere and height fog, plus one unbound post-process volume `DioramaPost` for the grade. `Scripts/Art/apply_diorama_lighting.py` holds the preset values (§2.2) and applies them to every map; re-run it after changing them. Cosmetic only. |
| **Combat audio**                | Cosmetic `PlaySoundAtLocation` where the shot, reload or blast is shown, with a shared `USoundAttenuation`. Rifle sounds on `UWeaponData`; explosion on `USoldierVisualData`. Source files in `SourceArt/Audio`, imported to `/Game/Audio`. |

### 2.2 Art Direction

The look is a **stylised low-poly diorama, painted finish**: each map reads as a model battlefield on a floating tile. Mock-ups: round 3 of the art direction studies (29 Nov 2026).

- **Shapes:** big, readable, flat-shaded facets. Nature is stylised: faceted terrain (about 1 m facets), tiered pines (5 to 7 jagged tiers drooping at the tips), angular rocks and cliffs, faceted round trees. Bevels only on man-made things.
- **Painted finish:** man-made things (buildings, walls, vehicles, props) carry painted detail: roof tiles, brick and plaster wear, chipped paint, rust. Nature keeps flat colour with soft large-scale variation and ambient occlusion in creases.
- **Palette:** olive to yellow-green ground with dry patches, sandy roads, cream plaster, terracotta roofs, beige-grey stone, olive wrecks. Saturation stays below the HUD's team colours.
- **Light:** one warm sun with wide soft shadows, a cream sky fill (no blue cast) with a warm olive bounce, light warm haze, gentle warm grade.
- **The map tile:** the playable area is a tile floating over a hazy olive backdrop; its edge is a layered rock cliff, which is the map boundary. Trees crowd the rim and thin towards the play area. _(Planned.)_
- **Ground cover:** low-poly grass tufts, never on cover cells, roads or VP cells and never tall enough to hide a prone soldier. _(Planned.)_
- **Soldiers:** the existing faceted soldier models stay as they are.
- **Readability first:** soldiers are the most detailed, highest-contrast things at RTS distance; cover cells, roads and VPs stay clear of trees and tufts.

## 3. Lobby & Social System

### 3.1 Lobby Overview

The lobby is the primary pre-game social hub. Players arrive here after launching the game and return here after every match. It runs on our own **lobby service** (§14.5), which owns profiles, parties, the social features and matchmaking; Steam provides sign-in and the friend graph (later milestones).

**Screen layout** (main menu map `/Game/Maps/MainMenu`, a slowly drifting diorama backdrop, tactical glass UI §13.4):

- **Top bar:** game title, the tabs **PLAY · SOCIAL · REGIMENT · PROFILE · LEADERBOARDS · SETTINGS**, the notification bell, and the player's chip (name, rank, ELO, connection state).
- **Party panel (right, always shown):** the party's members (leader marked, rank, ELO, status), invite field, **Leave** and, for the leader, **Kick** on each member. Pending invites to the player appear here with **Accept / Decline**.
- **Queue bar (bottom, while queuing):** mode, time searching, state (*Searching*, *Waiting for a server*, *Match found*) and **Cancel** (leader only).
- **PLAY tab:** a **MAP** row (§3.4.1: *Any map* or one map from the pool, picked by the party leader), then one card per mode: **Opens**, **Ranked**, **Regiment**, **Practice vs bots**, **Custom match**; plus a news / patch-notes panel. A card that can't be used says why (e.g. *party too big for Ranked*, *not in a regiment*).
- Tabs and cards for features not yet built are shown greyed with *Coming soon*.

**Milestones.** M1 (v0.81): lobby service, main menu, settings, party, Opens and Ranked queues, matchmade servers. M2: friends, presence, messaging, notification centre, block & report. M3: regiments (roster, roles, regiment chat, Regiment queue). M4: profile and match history, leaderboards (needs the ELO service §14.4). M5: practice vs bots, custom matches (§3.5), Opens server browser, news feed from the service.

### 3.2 Friends System (M2)

- Search for players by name (and, once Steam sign-in exists, by Steam ID; Steam friends are offered as friends).
- Send and receive friend requests.
- View online/offline status and current activity (*In Lobby*, *In Queue*, *In Match*).
- Remove friends. **Block** a player: hides their messages and invites and removes them as a friend. **Report** a player (reason + optional text) for moderation.

### 3.3 Messaging (M2)

- Direct messaging between friends via the in-lobby chat panel.
- Party-wide group chat visible to all party members.
- Regiment-wide chat visible to all online members of the player's regiment (M3).
- System notifications for invites, friend requests, match found and squad selection, kept in the **notification centre** (the bell) until read.

### 3.4 Party System

- Every player is always in a party: alone, they lead a party of one.
- A party holds up to **32** players. To queue, it must fit the mode: up to **5** for Ranked, up to 32 for Opens (Regiment: §12.3).
- The party leader may invite players (by name in M1; from the friends list from M2). Only the leader invites.
- Invited players receive a lobby invite notification and may accept or decline; an invite lapses after **60 s**. Accepting leaves the player's current party.
- The party enters matchmaking together and is placed on the same team. Only the leader starts or cancels the queue; any change to the party (join, leave, kick) cancels it.
- The party leader may kick members.
- Parties are disbanded when all members leave or the leader leaves or disconnects; the remaining members each lead a party of one again.

### 3.4.1 Matchmaking (M1)

- **Opens:** a match forms as soon as both sides can be filled to **5** players (or the largest party in it, up to 32), or, once the longest-waiting party has waited **60 s**, with whatever is queued if each side has at least **2**. Parties are placed oldest first on the side with fewer players.
- **Ranked:** exactly **5v5**. Parties are matched against parties whose average ELO is within **±100** of the longest-waiting party's, widening by **50** every 30 s.
- **Map choice (v0.82):** before searching, the leader picks **Any map** (default) or one map from the service's map pool. A match only brings together parties whose choices agree: everyone who named a map named the same one, and *Any map* goes with anything. The service tries each named map in the order its longest-waiting party started searching, then the *Any map* parties on their own, whose match gets a random map from the pool. The rules above (sizes, waits, ELO window) apply within each of those groups.
- **Regiment:** §12.3 (M3).
- When a match forms, the lobby service hands it to a free dedicated server (§14.5): the server reloads the map for that match with one squad per player on the larger side (missing squads run by bots, §11.1), and only then are the players told **Match found** and sent to it. Each player connects with a one-time **ticket**; the server refuses anyone without a ticket for its match and puts each player on the team the matchmaker chose.
- If the server isn't ready within **60 s**, or stops answering, the match is cancelled and its parties go back to the front of the queue.
- After the debrief, **Return to lobby** takes the player back to the main menu; a matchmade server sends everyone back once its restart delay (`squad.RestartAfterMatch`) runs out, then waits for its next match.

### 3.4.2 Settings (M1)

The SETTINGS tab stores its values in the player's `GameUserSettings.ini`. Video, audio and camera are one shared panel (`USquadSettingsPanel`), also shown by the in-match menu's **Settings** (§13):

- **Video:** window mode, resolution, overall quality (Low / Medium / High / Epic), V-sync, frame-rate limit (30 / 60 / 120 / 144 / unlimited).
- **Audio:** master volume and mute (the same values as the in-match audio widget, §13).
- **Camera:** camera speed, 0.5–2.0× (default 1.0×), scaling panning (keys and screen edge) and rotating; applies at once.
- **Account:** the player name used to sign in to the lobby (M1 development sign-in, until Steam sign-in).
- **Controls:** the key list from §13 (read-only in M1; rebinding later).

### 3.5 Game Settings (Host / Lobby Leader)

| Setting              | Description / Options                                                                          |
| -------------------- | ---------------------------------------------------------------------------------------------- |
| **Map**              | Selected from available map pool                                                               |
| **Team Size**        | Fixed at 5v5 for Ranked. 2–32 per side for Opens. Fixed at 5v5 or 10v10 for Regiment Battles.  |
| **VP Win Timer**     | Duration a team must hold all VPs to win (default: 5 minutes)                                  |
| **Match Time Limit** | Match length before the result is decided on points (§11). Default 20 minutes; each map can set its own to suit its size. |
| **Friendly Fire**    | Toggle friendly fire on/off                                                                    |
| **Squad Limits**     | Number of each squad type available across both teams                                          |

### 3.6 Squad Selection (Pre-Match)

Before a match begins, each player selects their squad. Squad types have limited availability shared across both teams to prevent mirror stacking. Once a squad type is fully claimed, it is locked for the remaining players. Selection is first-come, first-served within the lobby.

### 3.7 Unit Customisation (Future)

A unit customisation panel is reserved in the lobby UI for future development. This will allow players to apply cosmetic modifications to soldiers (uniform skins, helmet variants, etc.). No gameplay stats will be affected.

## 4. Squads

### 4.1 Squad System Overview

Each player controls exactly one squad per match. Squads are the core tactical unit of the game. A squad is composed of individual soldiers, each with independent stats, stress levels, and inventory. Players issue orders to individual soldiers or to the whole squad simultaneously.

In a match with several players per team (e.g. 4v4), each team has one squad per player. A player commands only their own squad; other friendly squads are teammates (shown as friendly, never ordered). A joining player gets the first squad of their team that no other player commands; a squad with no player is run by a bot (§11.1).

### 4.2 Standard Squad

| Standard Squad Composition |                                        |
| -------------------------- | -------------------------------------- |
| **Squad Size**             | 4 Soldiers                             |
| **Faction**                | Allied (M1 Garand) or Axis (Gewehr 43) |
| **Weapon**                 | 1x Semi-Automatic Rifle per soldier    |
| **Grenades**               | 5x Fragmentation Grenades per soldier  |
| **Rifle Ammo**             | 70 rounds per soldier                  |
| **Medkit**                 | 1x Medkit per soldier                  |
| **C4**                     | 1x C4 breaching charge per soldier (§7.2) |
| **Wall Reinforcement**     | 1x Wall Reinforcement per soldier (§13.3) |
| **Role**                   | Versatile all-round infantry squad     |

The Standard Squad is the only available squad type in the initial release. Future squad types (e.g. Machine Gun team, Sniper pair, Mortar crew) are planned. Soldiers cannot change class mid-match, but may trade weapons and equipment with fallen soldiers.

### 4.3 Squad Cohesion

A squad must stay together: its two furthest-apart living soldiers may never be more than **30 m** apart.

- **Measured** in a straight line between cell centres (30 cells = 3000 uu), not along the walking route.
- **Judged on destinations.** Each soldier counts at the cell it is heading for (its current cell when standing still), so a move is checked when it is ordered. A path that detours round a wall may briefly take a soldier further away mid-route; that is allowed. _Provisional._
- **Who counts:** every living soldier in the squad (only that squad: other friendly squads don't count), including Stunned and Injured soldiers (who can't walk far, so they anchor the squad until dragged) and dragged soldiers, who count wherever their dragger is heading. Dead soldiers don't count. A dragger is never held back by the soldier it is dragging.
- **Too far:** a move order whose destination would break the limit is not refused outright. The soldier goes to the reachable free cell nearest the clicked cell that keeps it within 30 m of every squad-mate, and shows **SQUAD LIMIT**. If it is already as close as it can get, the order is refused with the same message. _Provisional (could instead refuse the whole order)._
- **Already beyond the limit** (e.g. after a fallback cell in a group move): a soldier may still move as long as the move doesn't take it further from the squad-mate it is too far from, so it can always close up again.
- **Group moves** (§13) keep their formation. If the formation would end up too far from selected-but-unable or unselected soldiers left behind, the whole group stops at the nearest point the limit allows (the anchor soldier shows **SQUAD LIMIT**).
- Checked on the server like every order. The limit is `SquadCohesionLimit` in the soldier data asset (`USoldierData`, `DA_SoldierTuning`); 0 turns it off.

## 5. Soldiers

### 5.1 Soldier States

| State        | Description |
| ------------ | ----------- |
| **Active**   | Fully operational — can move, shoot, throw grenades, take cover, trade. |
| **Stressed** | Active but with degraded performance. |
| **Stunned**  | Incapacitated; cannot act. Knocked prone for the duration of the stun, then returns to its previous stance. May be dragged by an allied soldier (see §5.4). Recovery time scales with how close the soldier was to the blast: **10 seconds** on the blast point down to **3 seconds** at the edge of the stun radius (2.5 m for a grenade, 4 m for C4, §7.2), linear in distance (§7.1). |
| **Injured**  | Shot from more than 5 metres away (a hit from 5 metres or closer kills outright). Can only crawl (reduced movement speed). Cannot sprint or use cover normally. If hit by another shot while Injured, the soldier dies immediately. **Bleeds out** (dies) **75 s** after being injured unless a medkit treatment (§5.2) finishes first; the timer pauses while a medic is applying the medkit, not while being dragged (_provisional_). A bleed-out death is credited to whoever fired the injuring shot. Its team sees a red-cross marker with the time left above it (§13). May be dragged by an allied soldier (see §5.4). |
| **Dead**     | Removed from active play. Leaves a corpse that can be looted by nearby soldiers. The corpse may be dragged by an allied soldier (e.g. to clear the position or move to cover; see §5.4). |

### 5.2 Soldier Stats

- **Health State:** One of four states: Alive, Stunned, Injured, or Dead.
- **Stress Level:** A continuous value (0–100) affecting combat performance.
- **Ammo Count:** Current magazine capacity plus reserve rounds. Each soldier carries 70 rounds of rifle ammunition by default.
- **Grenade Count:** Each soldier starts with 5 fragmentation grenades.
- **Medkit:** Each soldier carries exactly 1 medkit. A medkit can be used on an adjacent Injured allied soldier to restore them to the Active state. Applying a medkit requires a **7-second channel time** during which the user is vulnerable. Once used, the medkit is consumed.
  - **Adjacent:** the patient is on the medic's own cell or one of the 8 cells around it (diagonals count, the same reach as looting, §5.5).
  - **Ordering it:** right click the injured ally and choose **Use medkit** (§13). The nearest selected soldier able to treat does it, or failing that the nearest soldier in the squad; the menu names who. If that soldier isn't adjacent, it walks to the nearest free adjacent cell first (if the patient crawls off meanwhile it follows a few times, then gives up with "CAN'T REACH").
  - **Who can treat:** only an Active soldier (not Stunned, Injured, Shocked, dragging or being dragged) carrying a medkit, on an Injured ally that isn't being dragged. Not on itself. One medic per patient at a time.
  - **The channel:** starts once medic and patient are both standing still within reach. The medic turns to the patient, stays put and can't shoot. It is stopped by any new order to the medic, the medic being stunned, injured, killed or Shocked, or the patient dying, being dragged or crawling out of reach. A stopped treatment keeps the medkit: it is only used up when the 7 s finish.
  - **Result:** the patient becomes Active again (a later hit from beyond 5 m injures rather than kills, and starts a fresh bleed-out timer, §5.1) and stays prone until given a stance.
  - Tuning: `MedkitChannelTime`, `MedkitReachCells` and `BleedOutTime` in the soldier data asset.

### 5.3 Hit Chance Calculation

> **Combat model (v0.67):** rifle, submachine-gun and machine-gun fire now uses **projectile combat (§16)** by default: each round is simulated and cover protects by hiding the body. The hit-chance roll below, and the flat cover reductions of §9.1, apply only with `squad.Ballistics 0`, kept for comparison. With projectiles, cover hides the body and makes a target in it hard to aim at (§16.3): two soldiers in cover 7 m apart hit each other about **10%** of the time (v0.83). Range bands, maximum ranges, aim and fire times, automatic targeting and the stress tiers below still apply in both models.

Every shot fired resolves through a hit chance calculation that combines all relevant attacker and defender factors into a single percentage value. This value is then tested against a random roll to determine whether the shot connects.

- **Range Bands:** The weapon's Short / Mid / Long accuracy (§6) applies to targets up to **8 m / 20 m / 40 m** away. Soldiers cannot fire at targets beyond 40 m. The bands are per rifle (`ShortRangeMax`, `MidRangeMax`, `LongRangeMax` in its weapon data asset); both rifles and both machine guns use the same bands. Submachine guns have shorter bands (**8 m / 15 m / 25 m**, §6.2) and can't fire beyond 25 m.
- **Target Acquisition:** When a soldier has no explicit target order, they automatically select the enemy in their line of sight with the highest calculated hit chance. This happens only while the soldier stands still (a move is never interrupted); after a move it opens fire once it stops. An automatically chosen target is swapped only for one at least **5** percentage points easier to hit (_provisional_), and is dropped without a message when it goes out of sight. A face order doesn't stop it: a soldier facing away turns to engage a visible enemy.
- **Simultaneous shots:** a rifle hit takes effect at the end of the server tick it was fired in, after every soldier has had its turn. Two soldiers that fire at each other in the same tick both land their shots, even if one of them kills the other (`squad.SimultaneousShots`, default 1). Shots resolved by the projectile model (§16) already travel for at least one tick.
- **Hold Fire:** A soldier ordered to hold fire (H, §13) does no automatic target acquisition at all, to save ammo against enemies it has little chance of hitting (e.g. behind hard cover). Ordering it stops any fire in progress, automatic or ordered. An explicit attack order is still obeyed; when that target dies or is lost the soldier goes back to holding rather than picking a new one. Hold fire doesn't affect grenades, movement or anything else, and stays on (through stuns and injuries) until released. Released soldiers resume automatic targeting at once. Only the soldier's own team can see that it is holding fire.
- **Shot Resolution:** A random integer is generated in the range 0 to 100,000 (inclusive), giving a resolution of 3 decimal places (0.001%) per step. If the random roll is less than or equal to the hit chance threshold, the shot hits. This roll is performed on the dedicated server only.

### 5.4 Dragging Soldiers (Stunned, Injured, or Dead)

An active soldier may drag an allied soldier who is Stunned, Injured, or Dead. **Start drag:** when the active soldier is within **1 m** of the target, hold **Control** and **left-click** the target soldier. The dragging soldier then moves at **crouch speed** (as if crouching), with the dragged soldier following behind; they cannot shoot or throw grenades while dragging. **Stop drag:** hold **Control** and **left-click** the dragged soldier again to release them.

- **Range:** "within 1 m" is measured centre to centre on the grid, so the dragger must stand on the same cell as the target (e.g. a corpse) or on an orthogonally adjacent cell; a diagonal neighbour (1.41 m) is too far. The dragger must be standing still to take hold.
- **Who drags:** with several soldiers selected, the closest selected soldier able to drag takes hold. Only Active soldiers can drag (not Stunned, Injured or Dead), each soldier drags at most one ally, and an ally can only be dragged by one soldier.
- **Movement:** the dragger moves crouched at crouch speed. On each step, the dragged soldier is pulled into the cell the dragger has just left, so it always trails one cell behind.
- **Dragged soldier:** cannot take orders while being dragged.
- **Automatic release:** the drag ends if the dragger is Stunned, Injured or killed, or if the dragged soldier recovers (its stun wears off).

### 5.5 Looting & Trading

Soldiers may interact with dead soldiers or dropped items on adjacent or occupied grid squares to swap weapons, collect ammo/grenades, or collect unused medkits. Dropped items persist on the map until collected or the match ends.

- **Area menu:** pressing **Tab** opens one loot / trade menu for the selected soldier (the lowest-numbered one if several are selected). It lists the soldier's own kit and, in a single list, everything within reach: the bodies of dead soldiers of either team and piles of dropped items on the soldier's own cell or any of the **8 cells around it** (diagonal neighbours count as adjacent). The menu stays open while the player keeps commanding and updates as soldiers move; pressing a number key switches which soldier is looting. Tab closes it.
- **Who can loot:** only Active soldiers (§5.1), and not while dragging or being dragged.
- **Bodies:** a dead soldier keeps its full kit (rifle with its loaded rounds, loose ammo, grenades, medkit). Dragging a body (§5.4) moves its kit with it.
- **Swap rifle:** a soldier always carries exactly one rifle. Taking a rifle from a body or pile swaps it for the soldier's own, which is left in its place. Each rifle keeps the rounds loaded in it. Swapping cancels any reload or attack in progress.
- **Ammo is per rifle:** rounds fit only the rifle they were made for (M1 Garand or Gewehr 43). A soldier can carry and trade rounds for the other rifle but can only load rounds for the one it holds.
- **Take:** ammo, grenades and medkits can be taken a whole stack at a time (click) or one at a time (Shift + click; one clip for ammo). **Take all** collects every round, grenade and medkit in reach but leaves rifles alone.
- **Drop / trade:** a soldier can drop its own ammo, grenades and medkits on its cell, where they form a dropped-item pile any soldier can loot. This is how squad-mates trade. Rifles can't be dropped, only swapped.
- **Piles:** one pile per cell, shared by everything dropped there and removed once empty.
- **Provisional (not yet specified):** looting is instant, with no carry limits on ammo, grenades or medkits.
- **Server authority:** loot requests are checked and applied by the server (state, reach and that the items still exist); clients only send requests.

## 6. Weapons

_The M1 Garand and Gewehr 43 are designed to be broadly similar in performance, with minor asymmetric trade-offs to reflect the factions without creating imbalanced team compositions._

| Stat                  | M1 Garand (Allied)      | Gewehr 43 (Axis)           |
| --------------------- | ----------------------- | -------------------------- |
| **Fire Rate**         | 28 rounds/min (2.1 s)   | 27 rounds/min (2.2 s)      |
| **Ammo Capacity**     | 8 rounds (en-bloc clip) | 10 rounds (detachable mag) |
| **Short Range Acc.**  | 85%                     | 80%                        |
| **Mid Range Acc.**    | 65%                     | 68%                        |
| **Long Range Acc.**   | 35%                     | 42%                        |
| **Short Range Supp.** | 60                      | 55                         |
| **Aim Time**          | 0.8 seconds             | 0.8 seconds                |
| **Reload Time**       | 2.5 seconds (base)      | 2.2 seconds (base)         |
| **Spread (§16.3)**    | 20 mrad                 | 20 mrad                    |

_Fire rate is the time between aimed shots at the same target (stretched by stress, §8.1). Aim time is waited before the first shot at a new target and after every reload (also stretched by stress). Spread is the projectile model's one-sigma error (§16.3); the range-band accuracies above apply only with hit-chance rolls (`squad.Ballistics 0`). v0.83 slowed and widened both rifles equally after playtesters found them too fast and too accurate (review `Docs/Balancing/2026-11-30_rifle_rof/`)._

### 6.1 Machine Guns

_Provisional: numbers and rules are first play-test values. No squad type carries a machine gun yet (§4.2, §15). For testing, soldier 2 of every player-commanded squad starts with its faction's MG instead of its rifle and rifle ammo (`TestMachineGunSoldier` on the game mode; 0 turns it off). Bot squads keep their rifles._

| Stat                  | M1919 Browning (Allied) | MG 42 (Axis)              |
| --------------------- | ----------------------- | ------------------------- |
| **Cyclic Rate**       | 450 rounds/min          | 1,200 rounds/min          |
| **Burst**             | 5 rounds, 1.0 s pause   | 5 rounds, 1.3 s pause     |
| **Belt**              | 250 rounds              | 250 rounds                |
| **Rounds Carried**    | 500 (belt + 250 spare)  | 500 (belt + 250 spare)    |
| **Short Range Acc.**  | 30% per round           | 25% per round             |
| **Mid Range Acc.**    | 20% per round           | 17% per round             |
| **Long Range Acc.**   | 12% per round           | 10% per round             |
| **Short Range Supp.** | 80 (unused, §8.2)       | 85 (unused, §8.2)         |
| **Aim Time**          | 0.6 seconds             | 0.6 seconds               |
| **Reload Time**       | 8 seconds               | 7 seconds                 |
| **Set-up Time**       | 2 seconds               | 2 seconds                 |
| **Firing Arc**        | 90°                     | 90°                       |

- **Bursts.** Each trigger pull fires a burst at the cyclic rate, then waits out the burst pause. Every round is a separate shot: it gets its own hit roll (§5.3), adds stress to the target (§8.2, reduced by cover as usual) and causes cross-fire stress. Stress stretches the pause by the "time between shots" multiplier (§8.1); the cyclic rate is mechanical and doesn't change. Range bands and the 40 m limit are as for rifles.
- **Set-up.** An MG can't fire until it is set up. The gunner sets it up whenever it stands still, facing the way it means to fire (its target, otherwise its facing order, otherwise the way it stands). Set-up takes **2 s** (scaled by the aim-time stress multiplier) and starts once the gunner faces that way. Aim time (§6) then runs as for a rifle. The status line shows **SETTING UP Ns**.
- **Firing arc.** Set up, the MG can fire at anything within **45°** either side of the way it faced when the set-up finished. Automatic targeting (§5.3) prefers targets inside the arc and turns to one outside it only when nothing inside can be shot.
- **Tear-down.** The MG is torn down instantly, and must be set up again, when the gunner moves, changes stance, is stunned, dragged or drags, starts a medkit treatment or buildable, or its target or facing order lies outside the arc. Reloading and throwing a grenade within the arc don't tear it down.
- **Ammo.** Each MG has its own ammo, separate from the rifles' (§5.5). MGs are looted and swapped like rifles; a soldier who swaps to an MG must set it up before firing.
- **Squad bar.** A belt shows as a fill bar instead of one pip per round. Tags: **SETTING UP** with seconds left, then **MG SET UP**.
- **Set-up pose (cosmetic):** during the set-up the gun swings from the gunner's hands down onto whatever is in front of it, pivoting on the grip until something touches. Prone, the bipod feet rest on the ground. Behind hay, a low wall or a window sill the legs fold and the barrel lies on top (bipod feet only count on open ground). Set up, the gun traverses with the gunner and kicks back about 1.5 cm per round in place of the rifle fire clip. Standing or crouched in the open nothing is in reach, so the gun stays in the gunner's hands. _Open question:_ require prone or cover to set up, or add a hip/shoulder MG hold. Tuning: `BipodFoot`, `BarrelUndersideHeight`, `SetupRecoil` on the weapon data asset.
- **Measured tuning (v0.43, `squad.DemoMG`):** M1919 3.25 rounds/s and MG 42 4.73 rounds/s, against the M1's 0.575 shots/s over 40 s. Exposed target: hits per second at short / mid / long range are about 2× the M1's, and a kill (2 hits) comes about 25% faster at mid range and about 35% faster at long range. Covered targets: 0% (the best MG accuracy, 30%, never beats the weakest cover). Stress: an exposed target is Shocked after 5.7 s, one behind a low wall after 11.9 s. Four M1s take 18.3 s, one M1 takes 109 s. With its original 7-round bursts and 1.2 s pause the MG 42 was about 45% stronger at suppression (8.3 s low-wall pin), so it was changed in v0.44 to 5-round bursts with a 1.3 s pause. It now fires 3.38 rounds/s and pins a low-wall target in 12.6 s (expected from the model; not re-measured in game). It lands slightly fewer hits than the M1919 (0.57 vs 0.65 per second at mid range). _Open point:_ is immunity behind any cover intended? These stress times were measured at 5 stress per round. At 12 (v0.58) they should be about 2.4× shorter (expected, not measured): an exposed target Shocked after about 2.4 s, one behind a low wall after about 5 s. _Open point:_ check MG suppression in play.
- **Placeholders:** the MGs use the M1 Garand's fire and reload sounds, and the gunner holds the MG with the rifle animations while it isn't set up.
- Tuning: `RoundsPerBurst`, `BurstPause`, `SetupTime`, `SetupArcDegrees` and `StartingRounds` on each weapon's data asset (`DA_M1919`, `DA_MG42`), alongside the rifle stats.

### 6.2 Submachine Guns

_Provisional: first play-test values. The submachine gun is the close-quarters weapon: clearing buildings, holding doorways and rooms, fighting round corners. It should beat a rifle inside about 8 m and lose to one beyond about 12 m. No squad type carries one yet (§4.2, §15). For testing, soldier 3 of every player-commanded squad starts with its faction's SMG instead of its rifle and rifle ammo (`TestSubmachineGunSoldier` on the game mode; 0 turns it off; if it names the same soldier as `TestMachineGunSoldier`, the machine gun wins). Bot squads keep their rifles._

| Stat                  | Thompson (Allied)       | MP 40 (Axis)              |
| --------------------- | ----------------------- | ------------------------- |
| **Cyclic Rate**       | 700 rounds/min          | 500 rounds/min            |
| **Burst**             | 4 rounds, 0.4 s pause   | 4 rounds, 0.4 s pause     |
| **Magazine**          | 30 rounds               | 32 rounds                 |
| **Rounds Carried**    | 180 (6 magazines)       | 192 (6 magazines)         |
| **Short Range Acc.**  | 45% per round (≤8 m)    | 47% per round (≤8 m)      |
| **Mid Range Acc.**    | 15% per round (≤15 m)   | 16% per round (≤15 m)     |
| **Long Range Acc.**   | 5% per round (≤25 m)    | 5% per round (≤25 m)      |
| **Max Range**         | 25 m                    | 25 m                      |
| **Stress per Round**  | ×0.3 (3.6, §8.2)        | ×0.3 (3.6, §8.2)          |
| **Short Range Supp.** | 70 (unused, §8.2)       | 65 (unused, §8.2)         |
| **Aim Time**          | 0.2 seconds             | 0.2 seconds               |
| **Reload Time**       | 3.0 seconds             | 2.8 seconds               |
| **Spread (§16 only)** | 24 mrad                 | 22 mrad                   |

- **Bursts** work as for machine guns (§6.1): every round has its own hit roll and adds stress to the target (scaled by ×0.3, see below), the cyclic rate is fixed and stress stretches only the pause. There is **no set-up** and no firing arc: like a rifle, an SMG fires once it stops and has aimed, from any stance.
- **Trade-off between factions:** the Thompson fires faster (6.1 rounds/s in sustained bursts against the MP 40's 5.3), the MP 40 is a little more accurate, has two more rounds per magazine and reloads faster. Over a full magazine and its reload they land about the same hits per second.
- **Ammo** is its own type for each gun (§5.5), looted and swapped like rifles. A magazine (more than 10 rounds) shows on the squad bar as a fill bar, like a belt.
- **The 5 m rule** (§5.1) applies as for every weapon: a hit within 5 m kills outright.
- **Placeholders:** the SMGs use the M1 Garand's fire and reload sounds and the rifle animations.
- Tuning: `RoundsPerMinute`, `RoundsPerBurst`, `BurstPause`, the range bands, accuracies, `StressScale` and `StartingRounds` on each data asset (`DA_Thompson`, `DA_MP40`).
- **Stress per round ×0.3** (`StressScale` on the weapon data asset, §8.2). At the full 12 per round (first measurement) an SMG made an exposed target Shocked in about **1 s** and one behind a low wall in about **2 s**, even at 20 m where it can barely hit: a suppression weapon at any range, not a close-quarters one. At ×0.3 it takes about **2.5-3.5 s** in the open (similar to a machine gun's estimated 2.4 s) and **9-10 s** behind a low wall (machine gun about 5 s; a Garand never).
- **Measured (v0.63, `squad.DemoMG smg 30`, dedicated server, 30 s trials, invulnerable crouched target):** exposed at 4-8 m the Thompson lands about **2.4 hits/s** and the MP 40 **2.3**, against the M1 Garand's **0.5** (about 4.5×). At 12 m they're about even with the Garand (0.6-0.8 hits/s against 0.3-0.4), and at 20 m worse (0.2-0.3 against 0.4). Stress put on the target: Thompson 18/s exposed, 12.6/s behind hay, 9/s behind a low wall (MP 40 about 8% less); Garand 6.4 / 4.5 / 3.2. Against cover the flat reduction (§9.1) leaves them nothing: **0%** behind a low wall at any range and behind hay beyond 8 m (15-17% at 4-8 m). These fire rates (about 5 rounds/s over the trial) came out above the 3.8 expected, because the demo runs at 4× speed in a throttled editor and long frames shorten the burst pause, so in play expect hits and stress per second roughly a quarter lower.
- _Open point:_ **cover.** Fighting through windows (40%) at room range leaves 5-7% per round, and a low wall 0%. SMGs pin covered soldiers but can't hurt them; flanking or grenades have to finish the job. Decide whether that's intended.

## 7. Grenades

Each soldier carries 5 fragmentation grenades. A grenade is thrown from the centre of the grid square the soldier throws from (where it stands, or the square it steps back onto if it was moving; see **Throwing** below), so throws are deterministic, and lands on the exact point the player clicked, anywhere inside the target square (since v0.72; bots aim at square centres). The aim point is where the cursor ray meets the floor, through walls: pointing at a full wall aims at the ground behind it. Maximum throw range is **10 m**, measured from the centre of the square thrown from to that point. A faint dashed ring on the ground round each selected soldier that has grenades shows this range (§13).

### 7.1 Grenade Effects

The blast is **5 m across** (2.5 m radius), measured on the ground from where the grenade comes to rest.

- **Landing within 1 metre:** 10% chance to KILL the soldier outright. If no kill, the soldier is stunned as below.
- **Landing within 2.5 metres:** STUN — Soldier is incapacitated for **10 seconds** on the blast point (a direct hit) down to **3 seconds** at 2.5 m, linear in distance: stun = 10 − 7 × (distance / 2.5 m), so about 7.2 s at 1 m, 5.8 s at 1.5 m and 4.4 s at 2 m.
- **Outside 2.5 metres:** No effect.

Grenades follow a ballistic arc, cannot pass through solid walls, but can be thrown through windows. On landing, the grenade bounces once before coming to rest. It detonates 0.5 seconds after the bounce. Grenade effects apply to every soldier in range, friend or foe, unless cover shields them.

**Cover shields the blast.** When the grenade goes off, the line from the centre of its cell to the centre of each soldier's cell is traced through the grid as for sight lines (§9.3). A grenade resting in the open part of a wall's square, beside the wall, counts as going off in the open square on its side of the wall. Any cover cell on that line shields the soldier from the kill roll and the stun:
- **Full walls, wall corners and trees** always shield.
- **Hay bales, low walls (and rubble, §9.4) and windows** shield, unless the soldier is right up against that cover cell (the cover cell touches the soldier's cell, diagonals included) with its head above the top (hay 75 cm, low wall 90 cm) or the window sill (90 cm). Standing (160 cm) and crouched (110 cm) soldiers there are peering over or through it and are caught. Prone soldiers (40 cm) are shielded, so a soldier that sees the grenade coming and **goes prone before it goes off** is safe. Stunned and injured soldiers are prone.
- A soldier leaning out past a wall's edge (§9.2) is also exposed from the open cell beside the wall's end. It is shielded only if cover shields both cells.
- A line passing exactly through a grid corner is shielded only if both cells beside the corner shield.
- Distance is still measured on the ground. Cover never extends the blast, it only stops it.

**Throwing:** a throw is a short sequence that exposes the thrower, so it can be punished:
1. The soldier finishes the step it is on and stops.
2. **Step back (only if it was moving when ordered):** it steps back one cell onto the cell it just came from (its previous cell), walking at its stance's movement speed (about 0.4 s standing, 0.6 s crouched, 1.3 s prone) while still facing the throw. During the step it takes the grenade out and pulls the pin (animated). If it can't step to its previous cell (another soldier is on it or heading there, cover blocks it or a corner is cut, or it is the target cell), it steps to the free cell directly away from the target, then one of the two cells either side of that. If none is free, or the soldier is Shocked (it can't move, §8.1), it throws from where it stands. A soldier standing still when ordered skips this step and throws from where it stands; it pulls the pin during the wind-up instead.
3. **Wind-up:** **0.5 seconds** of throwing action, then the grenade leaves the hand.
4. **Follow-through:** **0.4 s** (_provisional_) finishing the throwing motion.

The throw takes priority over firing: from the order until the end of the follow-through the soldier doesn't shoot and faces the throw (even with a target, and over any face order), then turns back to its target and resumes fire. **Aiming (since v0.83):** while the player holds Alt, every selected soldier turns to face the aimed point and keeps facing it while Alt is held (the order is sent only when the aimed square or the selection changes, at most 10 times a second). The aim comes after a throw under way but before an attack target, so firing pauses while the soldier looks away and resumes after Alt is released; a walking soldier walks on looking at the aim. On release, a soldier standing still with no target keeps looking that way. Stunned, injured, dragging, dragged or deployment-locked (§10.7) soldiers don't turn. A move order, a stun or death before the grenade leaves the hand cancels the throw and no grenade is used (a step back already under way still finishes). Range and cover are checked when the order is given (from the cell it will step back to) and again on release (from where it actually stands). An order refused because the target is out of reach (too far, or no arc past full walls) turns the soldier to face the target cell, as a face order would but keeping any attack target, without stopping its move; it keeps facing that way, so repeated orders while walking (round a wall's corner, say) throw as soon as one is in reach.

**Grenades and cover:**
- **Full walls** stop grenades at any height: a grenade can't be thrown through a full wall or over it.
- **Half walls** (low walls) and **hay bales** can be thrown over.
- **Windows** can be thrown through, between the sill (90 cm) and the top of the opening (200 cm). The wall above and below the opening stops grenades like a full wall.
- **Trees** stop grenades below 4.2 m (trunk and canopy).
- Each piece of cover is treated as a slab of its real thickness running along the piece, so a grenade can drop into the cell right behind a wall, or into the open part of the wall's own cell. Where two walls meet, the corner cell holds both (each run's end stops at the crossing wall's far face); bullets use the same shapes (§16).
- The thrower picks the arc automatically. It tries the natural lob first, then flatter or higher arcs, up to a 10 m lob; a flatter arc is how a grenade goes through a window.
- If no arc reaches the target point, the throw is refused and the soldier shows **BLOCKED**. No grenade is used.
- The grenade bounces just short of the target point (at most 15 cm), so the bounce never carries it into cover.

_Provisional (to be confirmed):_ a soldier must wait **1 second** between throws.

### 7.2 C4 Breaching Charge

Each soldier carries **1 C4** (§4.2). It is placed on a weakened wall (§9.4) through the Build sub-wheel (§13.3), which also covers who places it, the **7 s** placement and what interrupts it.

- **Stuck to the face.** A finished C4 sticks to the face of the wall cell the soldier was kneeling at, on the soldier's side, as a small charge with a blinking red light that blinks faster as the fuse runs down.
- **Fuse:** it detonates **5 s** after it is placed (_provisional_). It can't be disarmed or moved.
- **Detonation:**
  - **Breach:** the wall is breached (§9.4), unless it was already reinforced when the C4 finished being placed.
  - **Blast:** every soldier round the charge, friend or foe, gets the frag grenade's effects (§7.1) but with C4's own radii, centred on the charge: within **1 m**, 10% chance to be killed; anyone else within **4 m** is stunned for 10 s at the charge down to 3 s at 4 m, linear in distance (_provisional_; larger than a grenade's 2.5 m). The wall doesn't shield anyone, since it is the thing being blown apart, so soldiers on the far side are caught too. Distance is measured on the ground and, unlike a grenade (§7.1), no other cover shields anyone from it either. The soldier who placed it is credited with any kills (the kill feed shows the explosive icon and "C4"). It is kneeling about half a metre from the charge, so it must move away during the fuse.
- **On a reinforced wall:** a C4 that finished being placed on a wall that was already reinforced still explodes (blast as above) but doesn't breach. (C4 can't be *started* on a reinforced wall, but the wall may be reinforced while the C4 is still being placed.)
- **Dud:** if a reinforcement on the same wall **finishes while the C4's fuse is burning**, the C4 is a dud: it fizzles out with a grey puff, its light goes out and it shows **DUD** for a few seconds, then disappears. No breach and no blast. With a 5 s fuse, this means the reinforcement must already have been under way before the C4 finished being placed.
- **Who sees it:** the placing team always sees its charges. The enemy sees one only while one of its living soldiers has a sight line (§9.3) to the open cell in front of the charge, at the charge's height (60 cm), within the 40 m sight range. The explosion is seen by everyone.
- Server-only like grenades: the fuse, breach, blast rolls and dud check all run on the server; the charge (state, team, fuse, enemy visibility) replicates. Tuning: `C4FuseTime`, `C4KillRadius` and `C4StunRadius` in the soldier data asset (`USoldierData`, `DA_SoldierTuning`); the blast reuses the grenade's kill chance and stun durations (`GrenadeStunMaxDuration` / `GrenadeStunMinDuration`).

## 8. Stress System

Stress is a continuous value (0 to 100) for each soldier. High stress impairs combat performance, modelling the psychological impact of sustained fire.

### 8.1 Stress Tiers & Effects

Stress is broken into four scaling tiers:

- **None (<33%):** Normal operation.
- **Minor (33%–66%):** Minor reductions to fire rate, fumbled reloads, and aim stability.
- **Major (66%–99%):** Severe reductions to fire rate, reloads, and accuracy.
- **Shocked (100%):** The soldier cannot move, and suffers maximum performance penalties.

Tier penalties (_provisional, to be confirmed_). Multipliers apply to the weapon's stats (§6); the accuracy multiplier scales the range-band accuracy before cover is subtracted (§9.1).

| Tier    | Time between shots | Reload time | Aim time | Accuracy |
| ------- | ------------------ | ----------- | -------- | -------- |
| None    | ×1                 | ×1          | ×1       | ×1       |
| Minor   | ×1.15              | ×1.25       | ×1.25    | ×0.95    |
| Major   | ×1.5               | ×1.5        | ×1.5     | ×0.75    |
| Shocked | ×2                 | ×2          | ×2       | ×0.5     |

For example, a mid-range M1 Garand shot (65%) from a Major-stressed soldier at a target behind a low wall becomes 65 × 0.75 − 50 = **0%** (48.75 − 50, clamped at 0), and at an exposed target **48.75%**.

- **Shocked:** a soldier finishes the step it is on and then can't move; move orders show **SHOCKED**. It lets go of any soldier it is dragging and can't start a drag. _Provisional:_ it can still fire (with the penalties above), throw grenades and change stance. It stays Shocked while stress is at 100, so with no further fire it recovers after the decay delay plus about a second.
- **Stressed** (§5.1) means the Minor tier or above. The status label is tinted yellow (Minor) or orange (Major) and shows **SHOCKED** at 100; a selected soldier's label shows its stress as **S##**. The hit-chance preview adds **(STRESSED)** when the shooter's accuracy is reduced.
- Stress is still gained and still decays while Stunned or Injured. It resets to 0 on death.

### 8.2 Stress Gain & Decay

- **Gain Triggers:** Each bullet shot at the soldier adds **12 stress** (_provisional_, v0.58; was 5), whether it hits or misses. Each weapon scales this by its `StressScale`: ×1 for rifles and machine guns, ×0.3 for submachine guns (§6.2, v0.63). The projectile model's near-miss stress (§16.5) is scaled the same way. Friendly soldiers firing from behind the soldier at a target in front also causes cross-fire stress, and squad-mates becoming casualties nearby cause casualty stress.
- **Cover:** the stress from a shot is reduced by the same percentage as the hit chance, using the cover that applies to that shot (§9), including the halved value when the soldier has its back to the cover. Behind a low wall (50%) a shot adds 6 stress; with its back to the wall (25%), 9. _Provisional._
- **Casualties** (_provisional_, v0.58): when a soldier is injured or killed, every living soldier of its squad within **10 m** gains **20 stress**. Cover does not reduce it. A soldier bleeding out (§5.1) doesn't cause it (its injury already did). Tuning: `CasualtyStress`, `CasualtyStressRadius`.
- **Cross-fire** (_provisional values_): when a soldier fires, every living squad-mate within **1.5 m** of the line of fire, between the shooter and the target and at least **1 m** in front of the shooter, gains **2.5 stress**. Cover does not reduce cross-fire stress.
- **Stacked fire** (_provisional_, v0.86): each round fired from a square shared with allies (§10.2) adds **10 stress** to the shooter and to every ally on that square, scaled by the weapon's `StressScale` (3 for a submachine gun). Cover does not reduce it. It stops two or more soldiers stacking on one good firing square ("stack sniping"): two stacked riflemen firing together each gain about 20 stress per aimed shot. Tuning: `StackedFireStressPerShot`.
- **Decay Rate:** Stress decreases naturally at a rate of **1% per second** when no stress-gain triggers are active. "Active" means stress was gained in the last **1 second** (_provisional_); decay resumes after that.
- Stress, the tiers and their penalties are computed on the server only (§2). Tuning values are kept in the soldier data asset (`USoldierData`, `DA_SoldierTuning`). The console command `squad.SetStress <0-100>` sets the selected soldiers' stress for testing.
- _Not yet used:_ the weapons' **Short Range Supp.** stat (§6). Its meaning isn't defined yet; it may later scale the stress a shot causes.

## 9. Cover System

Soldiers can occupy cover positions on the map. Cover reduces incoming hit probability from the covered direction and reduces stress gain from incoming fire. A soldier is exposed if attacked from a flank or rear.

### 9.1 Cover Protection Values

With projectile combat (the default, §16) cover protects by physically stopping rounds and by adding an aim error against the soldier behind it (§16.3); these flat reductions apply only with `squad.Ballistics 0` (hit-chance rolls, §5.3). Incoming fire hit chances are then reduced by the following flat percentages:

- **Soft Cover (Hay Bales):** 30% reduction.
- **Low Wall / Half Wall:** 50% reduction.
- **Wall Corner / Edge:** 60% reduction.
- **Building Window:** 40% reduction. _(Was 70%; lowered in v0.15 because shots at window positions almost never hit.)_
- **Tree:** 40% reduction. _Provisional (to be confirmed)._

"Flat" means percentage points are subtracted from the weapon's range-band accuracy, never going below 0%. For example, a mid-range M1 Garand shot (65%) at a soldier behind a low wall becomes 65 − 50 = **15%**. Only the single best cover applies; reductions do not stack.

### 9.2 Cover Rules

- **Cover objects occupy grid cells** and cannot be walked through. Hay bales, low walls, full walls, window walls, trees and cover props (§9.5) each take one or more cells. Cover is solid: it blocks physical objects and stray rounds (a missed shot that runs into cover stops there). Grenades are stopped as described in §7.
- **Taking cover:** a soldier is in cover when a cover object stands on one of the four cells orthogonally adjacent to theirs. Diagonal neighbours do not give cover.
- **Direction and flanking:** that cover protects against fire arriving within **60°** of the direction from the soldier to the cover cell. Fire from further round (flank or rear) ignores it.
- **Leaning:** a soldier leans on (is fully in) cover while facing within **75°** of it; facing the corner of a wall counts. A full wall is leaned on only at a corner or the end of a wall (open ground beside the wall cell along the face the soldier is against); beside the middle of a wall's face the soldier stands normally and doesn't turn to it, though the wall still blocks sight and fire. While it stands still on its cell and leans (not prone, dragging or being dragged), its body stands up against the cover: **45 cm** from the cell centre towards it when the cover is beside it, it is braced on low cover or it leans out past a wall's edge, down to **15 cm** when it faces a full-height cover square on (blended by the angle). Movement, cover, line of sight and grenades still work on the cell; the body position matters for projectile hits (§16.2) and is what players see. With its back to the cover it is not leaning and the cover gives only **half** its reduction (e.g. a low wall gives 25 instead of 50). Soldiers turn to lean on adjacent cover when they finish a move, unless they were given a face order during the move (they keep looking that way); a facing order can turn them away again. The hit-chance preview shows "BACK TURNED" when this applies.
- **Same cover, opposite sides:** cover does not count against an attacker who is itself up against that cover cell from the other side (the attacker's cell touches the cover cell, diagonals included). Two soldiers either side of the same hay bale shoot each other as if exposed.
- **Leaning out past a wall's edge:** a soldier standing behind the end cell of a full wall and leaning on it looks out past the edge, as if from the open cell beside the wall's end. From there it can see and shoot (and be seen and shot from) everything beyond the wall's row: back over the wall and out on the open side alike. _(Until v0.69 only from that open column back along the wall; the open side was left to the soldier's own cell, whose sight lines past the wall's end cell missed a wedge just round the corner.)_ At a building corner, or at the end of a wall that carries on away from the soldier (the way it faces), it leans out sideways instead and looks down the wall's outer face: it sees everything beyond the open cell's row, from that open column outwards. If both sides of a wall's end are open (a doorway, the free end of a wall), it leans out on the side it is turned towards, or to the right when it faces the wall squarely. It holds the rifle on the shoulder of the side it leans out: the right shoulder past a right-hand edge, the left shoulder past a left-hand edge, so turning towards either side switches shoulders. It keeps Wall Corner / Edge cover (60%) against that fire. It needs open ground (no cover) beside the wall's end, and it can't lean out while moving, dragging or being dragged. Turning its back to the wall ends the lean.
- **Full walls block line of sight.** A shot or sight line (cell centre to cell centre) that passes through a full-wall cell is blocked. A soldier beside a full wall can only be seen or shot from angles that get past its edge, and then has Wall Corner / Edge cover (60%). Hay bales, low walls, windows and trees also affect line of sight; see §9.3.
- Cover values, the 60° arc, the 75° leaning angle, the not-leaning multiplier and the reduction mode are kept in a data asset (`UCoverData`).
- Cover also reduces stress from incoming fire (§8.2).
- _Not yet implemented:_ how Injured soldiers' "cannot use cover normally" (§5.1) affects cover.

### 9.3 Line of Sight & Vision

- **Team vision.** A player sees an enemy soldier only while at least one of their own living soldiers has line of sight to it. Enemies nobody can see are not shown and cannot be hovered or targeted. The server decides who is spotted; clients only render it.
- **Shooting needs sight.** A soldier can only fire at an enemy it can see itself (a squad mate spotting the enemy is not enough). An attack order ends with "NO LINE OF SIGHT" if the target goes out of sight.
- **Sight lines** run from the centre of the viewer's cell to the centre of the target's cell (the cell the soldier's body is in, switching halfway through a step), rising or falling in a straight line from the viewer's sight height to the target's. Sight heights by posture: **Standing 160 cm**, **Crouched 110 cm**, **Prone 40 cm**. Stunned and Injured soldiers are prone; corpses count as prone. Sight is symmetrical (if A can see B, B can see A), except for a soldier concealed at a window (below).
- **Cover is not see-through.** Each cover cell the line passes through blocks it as follows:
  - **Hay bales** (top 75 cm) and **low walls** (top 90 cm): block where the line runs below the top. Standing and crouched soldiers see over them; a prone soldier right behind one is hidden from the front and sees nothing over it. Exception: a cover cell touching the viewer's own cell (diagonals included) doesn't block if the viewer's sight height is above its top. A standing or crouched soldier up against the cover looks down over it and sees a prone soldier on the other side, and sight stays symmetrical, so that prone soldier sees them too.
  - **Full walls:** always block.
  - **Windows:** visible through only between the sill (90 cm) and the top (200 cm). **Peeking out from prone** (since v0.83): a soldier lying prone (by choice, not Injured or Stunned) still on its cell and leaning on an adjacent window (facing within 75° of it) lifts its eyes to the sill and looks out from **100 cm**, for sight lines through that window only. It is **concealed**: enemies spot it only within **10 m**, while it sees out to the full sight range, so a soldier lying in wait at a window spots an approaching enemy first. It can't fire from there ("CROUCH TO FIRE"): crouching braces it on the sill (§16) and ends the concealment. Its head shows over the sill (projectile hits, §16.2). Other prone soldiers still can't see or be seen through a window. Tuning `WindowPeekSightHeight` and `WindowPeekConcealedRange` in `UCoverData`.
  - **Looking out of a window** (since v0.83): a soldier on the cell right behind a window (orthogonally), standing still with its sight height between sill and top, sees and is seen as if from the open cell just outside the window, over everything outside (beyond the wall's row) within **80°** of straight out, measured from the window cell (`WindowViewHalfAngle` in `UCoverData`). Facing doesn't matter. It does not change grenade blast exposure (§7.1).
  - **Trees:** don't block sight (since v0.70): a soldier leaning on a tree peers round it, so a tree hides nobody. It still gives cover against fire (§9.1) and stops grenades (§7).
- **Seeing round corners.** Because the line runs between cell centres, a soldier tucked behind cover is seen once the viewer's angle takes the line past the cover's end. For a soldier lying right beside the last cell of a low wall or full wall, that is roughly 45° or more off the wall's face. A line passing exactly through a grid corner is blocked only if both cells beside that corner block it. A soldier leaning out past a full wall's edge (§9.2) also sees from the open cell beside the wall's end; sight stays symmetrical.
- Sight heights, cover heights and whether trees block are kept in `UCoverData`. The console command `squad.RevealAll 1` shows every soldier for testing.
- **Maximum sight range:** **40 m** (cell centre to cell centre), the same as the rifles' Long range, so a soldier never spots an enemy it couldn't shoot at. Symmetrical like all sight. Kept in `UCoverData` (`MaxSightRange`).
- **Last-seen ghost** (since v0.83). When a player's team loses sight of an enemy soldier, the enemy doesn't vanish at once: a **ghost** of it stays where the player last saw it, frozen in its last pose, drawn see-through and desaturated (grey-blue). It holds for **1 s**, fades out over **0.5 s** and is gone. It never moves, so it only shows where the enemy *was*; if the enemy is seen again the real soldier replaces the ghost at once. The ghost can't be hovered or targeted, and corpses that drop out of sight ghost the same way. It is drawn by each client on its own from what it last showed (the server only decides who is spotted). Hold time, fade time, opacity and colour are in `USoldierVisualData` (`EnemyGhost*`); the material is `/Game/Materials/M_EnemyGhost` (`Scripts/Materials/build_ghost_material.py`).
- _Not yet implemented:_ longer-lasting last-known-position markers on the maps, and network relevancy so the server never sends unseen enemies' positions to clients (needed against wallhacks; today every client receives every soldier and hides unseen enemies itself).

### 9.4 Destructible Walls

Some maps contain **weakened full walls** that can be blown open (breached) with a demolition charge (C4).

- **Before the breach** a weakened wall is an ordinary full wall in every respect: it can't be walked through, blocks line of sight and grenades, and gives Wall Corner / Edge cover (60%) at its ends, including leaning out past its edge (§9.2).
- **Spotting them:** a weakened wall is a darker, weathered shade than a normal wall, with dark cracks running up both faces, chipped plaster patches and a notch knocked out of its top, so players can pick them out.
- **Breach:** the server destroys the wall. Every cell of the wall becomes **rubble**:
  - Rubble can be **walked over** (it no longer blocks movement or pathfinding), and soldiers can stand on it.
  - Rubble gives **Low Wall cover (50%)** to soldiers on the orthogonally adjacent cells, with all the normal §9.2 rules (60° arc, leaning, same-cover-opposite-sides).
  - For **line of sight** it is a low wall (top 90 cm): standing and crouched soldiers see over it, a prone soldier right behind it is hidden from the far side, and the "up against low cover" exception of §9.3 applies.
  - For **grenades** it follows the low-wall rule (§7): grenades can be thrown over it, and onto or from a rubble cell.
  - Neighbouring full walls that now end beside the rubble count as wall ends (corner cover, leaning out), since rubble is open ground for that purpose.
  - The minimap and tactical map draw rubble in its own warm rubble colour; cover overlays, move range and the bot pick up the change immediately.
- **Reinforcement:** a wall can be fitted with a reinforcement (§13.3). A **reinforced wall can't be breached**: a charge set off against it does nothing to the wall, though its blast still hits nearby soldiers (§7.2). Reinforced walls show bolted steel plates over both faces, each propped by a raking brace.
- **Visuals (cosmetic, never affect play):** on the breach a broken stub of the wall and a heap of masonry stay on the wall's cells (kept below the 90 cm low-wall height), debris chunks are thrown away from the charge and settle on the nearby cells (up to ~3.5 m, _provisional_), and a cloud of dust billows out for about 1.6 s (_provisional_). Debris placement is deterministic (seeded per cell), so every player sees the same rubble; players joining after the breach just see the settled rubble. The intact weakened look is modelled into its wall mesh. The stub-and-heap meshes, chunk meshes, chunk counts, scatter radius, plate / dust colours and timings are properties of `ABreachableWall`.
- The breach state replicates to every client, including late joiners.
- Debug console commands: `squad.ListBreachableWalls`, `squad.BreachWallAt X Y [FromX FromY]`, `squad.BreachAllWalls`, `squad.ReinforceWallAt X Y`; read-only probes `squad.CellInfo X Y`, `squad.PathTest`, `squad.LOSTest`, `squad.CoverTest`, `squad.GrenadeArcTest`.

### 9.5 Cover Props

_Provisional._ Props placed as cover give one of the existing cover types (§9.1) on every cell they cover, and follow all of §9.2–§9.3 for that type. Unlike walls and bales, which are slabs across their cells, a prop is a **solid block**: a grenade below the type's height is stopped anywhere inside its cells (§7).

| Prop | Cells (long x wide) | Cover type | Blocks line of sight |
| ---- | ------------------- | ---------- | -------------------- |
| Well | 1 x 1 | Low wall (50%) | Low wall rule (90 cm) |
| Water trough | 2 x 1 | Low wall (50%) | Low wall rule |
| Crate stack | 1 x 1 | Low wall (50%) | Low wall rule |
| Barrels | 1 x 1 | Low wall (50%) | Low wall rule |
| Woodpile | 1 x 1 | Low wall (50%) | Low wall rule |
| Sandbags | 1 per cell, in a row | Low wall (50%) | Low wall rule |
| Hay cart | 3 x 2 | Soft / hay (30%) | Hay rule (75 cm) |
| Abandoned car | 4 x 2 | Low wall (50%) | Low wall rule |
| Cargo truck | 6 x 2 | Wall corner / edge (60%) | Always, like a full wall |
| Tank wreck | 6 x 3 | Wall corner / edge (60%) | Always, like a full wall |

The car (about 1.4 m tall) and the hay cart (about 1.5 m) are taller than the heights their cover type uses for sight, so standing and crouched soldiers see over them. The meshes are cosmetic only; play uses the cover type. Implemented as `APropCover` and its presets (`AWellCover`, `ATruckCover`, …) and `ASandbagCover`.

## 10. Map & Grid System

Maps are square grids of varying dimensions. Each map cell (grid square) is a fixed size in world units: **1 square = 1 metre (100 Unreal units)**. Pathfinding, line of sight, and grenade mechanics all operate on grid coordinates.

**Symmetry is optional (v0.84).** Strategy is the core of the game, so a map may give one side the stronger ground (a fortified position, a building to hold) as long as the other side has something to win with: VPs it can take more easily, more routes in, more points on offer near home. Farmstead and Small House are mirrored by choice. An asymmetric map is balanced with bot batches (§11.2) by tuning its VP values and placement until each side wins about half the time.

### 10.1 Grid Scaling

Dimensions mathematically scale based on the player count:

- 1v1: 32x32 cells
- 2v2: 64x64 cells
- 3v3: 128x128 cells
- Scales up to 10v10 Regiment Battles.

### 10.2 Movement Speeds

Soldiers move cell-by-cell along calculated paths. Movement is **8-directional**: soldiers may step orthogonally or diagonally. A diagonal step covers √2 squares (≈1.41 m) and so takes ≈1.41× as long at the same speed; pathfinding (A*) uses these costs. Diagonal steps may not cut corners — both orthogonally adjacent squares must be passable.

**Allies share squares (v0.86):** only enemy soldiers block a square. A soldier walks through squares its team-mates (its own squad or allied squads) stand on or are heading to, and a player may order it onto one; any number of allies may share a square. Allies sharing a square stand **45 cm** apart inside it (side by side along cover they lean on, otherwise evenly round the square centre, never more than 80 cm across), so each stays visible, clickable and hittable (§16.2); the spread is worked out from replicated state, so every machine agrees. Squares chosen automatically rather than by the player (bots, a grenade step-back §7, a medic walking to a patient §5.2, formation fallbacks, the squad-limit clamp §4.3, spawning) still look for an empty square. Firing from a shared square is stressful (§8.2). Tuning: `StackedBodySpacing` (`UBallisticsData`).

**Changing course** is immediate: a move order given mid-step does not wait for the soldier to reach the next cell centre. The server picks the shortest way to the new destination from the soldier's position: finish the step, turn back to the cell it is leaving, or head straight for the new route's first cell (if that cell can be stepped into now). A soldier dragging or being dragged (§5.4) still finishes its step.

**Continuous walking (v0.83):** a soldier walks a path without stopping at cell centres: it goes straight on into the next step with whatever distance it had left that tick (it only stops at the end of the path, or when the next cell is blocked). On clients a walking soldier is shown where the server has it now, worked out from the last update by walking it on along its step and path at its speed for the time since that update (plus half the ping, at most 0.35 s); when a new update shows the guess was a little off, the soldier stays where it is shown and the difference fades out over a fraction of a second (while walking, never slowing it below half its speed) instead of making it jump or wait. Movement itself stays server-only.

- **Standing (Base Speed):** 2.4 squares per second (240 uu/s).
- **Crouched:** ≈1.58 squares per second (66%).
- **Prone:** ≈0.79 squares per second (33%).
- **Dragging:** Dragging soldier moves at crouch speed; see §5.4 for Control+click to drag/undrag.

### 10.3 Victory Points

Victory Points occupy a defined cluster of cells forming the capture zone. There is no minimum or maximum limit to the number of VPs per map; the count and layout are determined entirely by the map creator.

- **Ownership.** A VP belongs to the last team that had soldiers inside it while the other team had none. Every VP starts the match neutral.
- **Capturing** is immediate: the moment a team has soldiers in the zone and the enemy has none, the VP is theirs (no capture timer).
- **Contested.** While both teams have soldiers inside, the VP is contested and keeps its current owner (or stays neutral).
- **Empty.** When everyone leaves, the VP keeps its owner.
- **Who counts** (provisional): only soldiers able to act. Stunned, injured and dead soldiers neither capture nor contest. A soldier counts on the cell it is standing on.
- **Point value.** Each VP has its own **points per minute** (`PointsPerMinute` on the VP, default **2**; _provisional_), which its owner earns towards the match score (§11.3) while it owns the VP. The map maker sets it per VP, so a VP can be made worth more to draw the fighting to it, or to balance a map.
- The server decides ownership; clients see the owner and contested state. On the map a VP shows its letter and a border on the ground, and a flag in the middle. The border and flag take the owner's colour (Allies blue, Axis red, neutral off-white); the border turns amber while contested.

### 10.4 Deployment Zones

Each team has one Deployment Zone (DZ): a block of cells at its own edge of the map where all of its squads start the match. There is only ever one DZ per team. Its size is **set per map** (v0.84): **8x8** by default, larger on maps made for bigger teams so a team's squads aren't packed together (Street Blocks: 24x10 for 5 squads). Cover objects inside a DZ stay as they are. DZs are marked on the ground with a border and label in the team's colour.

Every match opens with a **pre-deployment phase** in the DZs (§10.7).

### 10.5 Map: Farmstead

64x64 cells (2v2 size, §10.1); the default map. Cells are numbered from the south-west corner (0,0), X running east, Y running north.

| Zone | Cells (X, Y) | Size | Notes |
| ---- | ------------ | ---- | ----- |
| Allied DZ | 34–41, 1–8 | 8x8 | South edge, just inside the boundary wall. |
| Axis DZ | 34–41, 55–62 | 8x8 | North edge, mirroring the Allied DZ. |
| VP A — Orchard | 9–14, 29–34 | 6x6 | Among the orchard trees, west. |
| VP B — Farmhouse | 30–35, 29–34 | 6x6 | The walled keep in the middle of a 16x16 farmhouse (cells 25–40, 24–39), centre. See the plan below. |
| VP C — Barn | 50–55, 29–34 | 6x6 | Inside a walled room, east: walls on rows 28 and 35, each with a doorway at 53–54 and windows, and window walls along columns 49 and 57. |

All three VPs lie on the map's centre line, so each is the same distance from both DZs (in a straight line, centre to centre: A ≈ 37.5 m, B ≈ 27.5 m, C ≈ 31 m). Each is worth the default 2 points per minute (§10.3) until balancing says otherwise, and the map uses the default 20-minute time limit.

**Symmetry.** The map is mirrored across the line between rows 31 and 32: the cover on cell (X, Y) is the same as on (X, 63 − Y), so neither side's approach is easier. Keep it that way when editing the level (`Scripts/Maps/mirror_farmstead.py` rebuilds the north half from the south half).

**VP B farmhouse.** Walls 2.6 m with windows, entered from both sides the same way (the north half mirrors the south). Plan of the south half, x = 25 (left) to 40, y = 24 (bottom row here) to 31; `#` wall, `w` window, `B` weakened wall, `c` crates, `b` barrels, `.` floor or doorway:

```
y=31  #.#..........#.#   keep doorways (29, 36) at rows 31–32
y=30  w.#.#.c..b.#.#.w   baffle walls (27, 38) in the side corridors; cover in the keep
y=29  #...#......#...#   side corridors 26–28 / 37–39 | keep = VP B, 30–35 x 29–34
y=28  #.###w#B#w####.#   keep wall: 2 windows + weakened cell facing the foyer; doorways 26 / 39 to the corner rooms
y=27  #...#......#...#
y=26  ................   side doors (25, 40); doorways (29, 36) between foyer and corner rooms
y=25  #...#c....c#...#   corner rooms 26–28 / 37–39, foyer 30–35
y=24  ##w##w#..#w##w##   outer wall, front door 32–33
```

To reach the keep without C4 you pass four doorways from the front door (outer door, foyer to corner room, corner room to side corridor, keep doorway), or three from a side door. Defenders in the keep cover two doorways and the foyer windows.

**Weakened walls (§9.4)** — _provisional placement:_

| Wall | Cells (X, Y) | Breach opens |
| ---- | ------------ | ------------ |
| B keep, south / north | 32, 28 and 32, 35 | A way into the keep straight from that side's foyer, instead of round through a corner room and side corridor. |
| C room, south / north | 56, 28 and 56, 35 | A second way into VP C's walled room beside its doorway (53–54), from that side. |

### 10.6 Map: Small House

44x44 cells. Adapted from a screenshot of an older game's map, one of whose map tiles is 3 cells here (its move markers were about a cell). Cells are numbered from the south-west corner (0,0), X running east, Y running north.

| Zone | Cells (X, Y) | Size | Points per minute | Notes |
| ---- | ------------ | ---- | ----------------- | ----- |
| Axis DZ | 1–8, 1–8 | 8x8 | | Corner (0, 0). |
| Allied DZ | 35–42, 35–42 | 8x8 | | Opposite corner. |
| VP Axis | 9–13, 10–14 | 5x5 | 3 | Stone-walled yard in front of the Axis DZ. |
| VP Allies | 29–33, 30–34 | 5x5 | 3 | Stone-walled yard in front of the Allied DZ. |
| VP Beds | 25–29, 14–18 | 5x5 | 8 | The bedroom, on the mirror line. |
| VP Main | 13–17, 26–30 | 5x5 | 6 | The main room, on the mirror line. |

The house (cells 9–34 x 10–34) is built of **wooden stockade walls**: full walls (§9.2) that look like plank fences. Its open rooms and yards are joined by gaps of 2–3 cells, and both house VPs sit on the map's diagonal. The bedroom block's two long outer walls (the ones facing the hay) each have one **window** (cells 33, 15 and 28, 10), as in the source map. The two home yards are 7x7 rings of **stone low walls**, each with two 2-cell gaps at opposite corners. Six single hay bales lie on one side of the house and six trees on the other, each group straddling the mirror line. The map uses the default 20-minute time limit.

**Symmetry.** The map is mirrored across the diagonal from (0, 43) to (43, 0): the cover on cell (X, Y) is the same as on (43 − Y, 43 − X), the DZs and home yards swap, and Beds and Main lie on the mirror line. Every VP is the same distance from both DZs. In game (which shows world −X to the right of +Y), a player with the Axis DZ at the bottom of the screen sees Beds on the left and Main on the right, as in the source screenshot. The minimap and tactical map turn each player's own DZ towards the bottom, so both sides see the same picture.

**Plan** (`#` wooden wall, `w` window in a wooden wall, `s` stone low wall, `h` hay, `T` tree; y = 35 top to 9 bottom, x = 0..43; `Scripts/Maps/build_small_house.py` holds the full 44x44 plan and rebuilds the level from it):

```
y=35  ............................sssssss.........
y=34  .........T........#######.........s.........
y=33  ..................#.....#.........s.........
y=32  ..T...............#.....#...s.....s.........
y=31  ............#######.....#...s...............
y=30  ............#.....#.........s...............
y=29  ............#.....#.........sssssss.........
y=28  ............#....##.....#...................
y=27  ............#...........#...................
y=26  ............#..#........#...................
y=25  .........#######..#######..#######..........
y=24  .........#........#.....#..#.....#..........
y=23  .........#........#.....#........#..........
y=22  .........#........#.....#........#..........
y=21  .........#........#..............#..........
y=20  .........#........#..............#..........
y=19  .........####..#######..#######..#..........
y=18  ........................#.....#..#..........
y=17  ........................#........#..........
y=16  ..................##....#........#..h.......
y=15  .....T..s..ssss...#.....#........w..........
y=14  ........s.....s...#.....#.....#..#..........
y=13  ........s.....s...#.....##...##..#....h.....
y=12  ........s.....s...#..............#..........
y=11  ........s.....s...#..............#..........
y=10  ........s.....s...##########w#####..........
y=9   ........ssss..s.............................
```

_Provisional:_ the VP point values are the source map's; balancing may change them.

### 10.7 Pre-Deployment Phase

_Specified in v0.75, implemented in v0.76. Numbers are provisional._

Every match opens with a pre-deployment phase. Both teams are locked in their Deployment Zones (§10.4) while the CO and XO plan the match (§13.1) and share out the team's **supply pool** among the squads, and players fit out their own soldiers. Nobody can fight. The match proper (match clock, VPs, score) starts when the phase ends.

**Phases of a match.** Waiting for players (as now, `squad.MinPlayers`) → **Pre-deployment** → Combat → Ended (debrief, §11.4). The server owns the phase; the game state replicates it with the time left.

**Length and ending.**
- **Timer:** set per map (`DeploymentTime` on `AGridManager`; 0 = the default **180 s**). Testing: `squad.DeployTime <s>` overrides it; 0 skips the phase.
- **Ready:** every player has a **READY** button. When every player on **both** teams is ready, the timer drops to **10 s**. A player can un-ready while more than 10 s are left. Bots are always ready.
- **Last 10 s:** a countdown on screen ("DEPLOYING IN 5"), then the phase ends.
- A player who joins during the phase takes part normally; one who joins later starts in combat with whatever their squad has.

**In the DZ during the phase.**
- Soldiers can move, change stance and face anywhere inside their own DZ. No soldier steps out of it before the phase ends.
- **Queued moves out of the DZ (v0.83).** A move order to a cell outside the DZ is **queued** instead of refused: the soldier stays put (a walk inside the DZ in progress stops at its next cell) and sets off for the cell the moment the phase ends. The squad limit (§4.3) is checked when the order is given, against where the squad-mates are heading (their own queued moves, or the other cells of the same group order); a cell too far is brought nearer, as in combat. The status line reads **MOVES AT START**. Only the player sees it: a pale dashed ghost route to an outlined square with the soldier's rank chevrons on the floor (§13; no flowing dashes or blinking, since nothing is moving yet). A newer order replaces it: a move inside the DZ cancels it, another cell outside replaces it, and **Stop** cancels it. When the phase ends, every soldier with a queued move sets off together, as one group order (cohesion checked against the mates' queued cells). Bot squads (no player to queue for) still get **DZ LOCKED**. Networking: the server holds the queued moves on the commanding player's controller (`ASquadPlayerController::DeployMoves`, replicated to that player only, so the enemy never sees them); orders go through the usual `ServerSoldierOrder` path.
- No firing, grenades, C4, building, dragging or medkits. Soldiers can't be harmed. Looting is limited to the supply hand-out below.
- Vision and fog of war work as usual; with the DZs at opposite edges of the map, each team normally sees nothing of the other.
- The match clock, VP capture and scoring don't run.

**The supply pool.** Each team gets a pool of extra kit, set per map as an amount **per squad** and rounded down, so it grows with team size. The defaults (`SupplyRates` on `AGridManager`) are:

| Item          | Per squad | 5 squads (Ranked) | What it is                                                                   |
| ------------- | --------- | ----------------- | ---------------------------------------------------------------------------- |
| Machine gun   | 0.4       | 2                 | The faction's MG (§6.1) with its standard ammo (500 rounds)                   |
| Submachine gun| 0.6       | 3                 | The faction's SMG (§6.2) with its standard ammo (6 magazines)                 |
| Ammo pack     | 2         | 10                | Extra rounds for the gun the soldier carries (see below)                      |
| Grenade       | 2         | 10                | Fragmentation grenade (§7)                                                   |
| Medkit        | 1         | 5                 | Medkit (§5)                                                                  |
| C4            | 0.4       | 2                 | Breaching charge (§7.2)                                                      |

- **Weapons replace the rifle.** A soldier carries one gun (§5.5). Fitting an MG or SMG puts the soldier's rifle and its rifle ammo away; taking the gun off again gives them back. Guns are fitted with their standard ammo (the "Rounds Carried" in §6.1 / §6.2).
- **Ammo pack:** extra rounds for whatever gun the soldier holds when the phase ends: **2 clips / magazines** for a rifle (16 Garand, 20 Gewehr 43), **2 magazines** for an SMG (60 Thompson, 64 MP 40), **100 rounds** for an MG. Per weapon in its data asset (`AmmoPackRounds`). Swapping guns during the phase converts the packs.
- Standard kit (§4.2) is not part of the pool, and can't be sent to it.

**Handing out: CO / XO to squads, players to soldiers.**
1. **CO and XO → squads.** The **SUPPLY** panel on the left of the screen (beside the tactical map, which moves over to make room) lists the pool with how much is left, and every squad of the team (players' and bots') with what it has been given. The CO / XO press **+ / −** under an item on a squad's row to give or take back one. Everyone else sees the panel read-only. Delegated planners can't hand out supplies.
2. **Players → soldiers.** Each player's **LOADOUT** panel (Tab, which opens the loot menu in combat) shows the squad's **stash** (what the CO / XO gave the squad and nobody has fitted yet) and the squad's four soldiers with their kit. Each stash item has a button per soldier number (**FIT 1 2 3 4**) to fit one; fitted items show as tags under the soldier with an **×** that takes one off again. (Drag and drop: later.) A player can also **Return** stash items to the team pool.
3. **Notices:** "CO gave your squad 1 × MG 42"; the CO / XO see "Sgt Name returned 1 × Ammo pack".

**When the phase ends.**
- **Squad stashes are fitted automatically:** a gun goes to the lowest-numbered soldier still carrying a rifle (never soldier 1, the squad leader, while another rifleman is left), and other items are shared out evenly, lowest-numbered soldier first. So a player who did nothing still gets what the CO gave them, and bot squads are fitted the same way.
- **Leftovers in the team pool** go into a **supply crate** at the centre of the team's DZ. It is a loot pile (§5.5) that lasts the whole match, even when empty, and soldiers of **either** team can loot it. Leftover C4 is lost, because buildables can't be looted yet (§13.3).
- A team with no players (all bots) has its pool shared out evenly among its squads when the phase starts.

**Screens (UMG, style of §13.4).**
- **Top banner** (replaces the score bar during the phase): "PRE-DEPLOYMENT", the time left, how many players are ready on each team ("ALLIES 3/5 READY · AXIS 4/5 READY"), and your READY / NOT READY button. In the last 10 s it becomes a large central countdown.
- **Role hint** under the banner: the CO / XO get "Plan on the tactical map (M) and hand out supplies"; everyone else gets "Fit your squad (Tab) and press READY".
- The tactical map opens automatically for the CO and XO when the phase starts.
- _Not yet:_ shading the cells outside your DZ while the phase runs (the DZ border shows it for now).

**Networking.** The pool, each squad's stash and the team's assignments live on the team's plan actor (`ATacticalPlan`, §13.1), which only that team receives, so the enemy never sees another team's loadout choices. All changes are Server RPCs from the player controller (`ServerAssignSupply`, `ServerFitSupply`, `ServerReturnSupply`, `ServerSetReady`). The server checks phase, team, role (assign: CO / XO only) and that the player owns the soldier (fit), and never trusts counts from the client. Soldiers' kit changes go through the existing replicated soldier state (§2.1).

**Testing and balancing.** Bot-only batches (`AIMatchBatch.ps1`, §11.2) and `WatchAIMatch.ps1` skip the phase by default (`squad.DeployTime 0`), so their results stay comparable with earlier batches; a `-Deploy` switch will run it with even pool shares. Once this phase exists, the test-only MG and SMG soldiers (§6.1, §6.2: `TestMachineGunSoldier`, `TestSubmachineGunSoldier`) default to off.

**Open questions.**
- Should the enemy see how many players are ready, or only the total?
- Should a supply crate the enemy has looted be refilled during the match? (Not planned.)
- Small teams: rounding down gives a one-squad team no MG or SMG (0.4 and 0.6). Round to nearest, or guarantee at least one of each per team?

### 10.8 Map: Street Blocks

_v0.84. Made for **5v5** (Ranked, §12.2). VP values are provisional until balanced (see below)._ 96x96 cells. Cells are numbered from (0,0) as on the other maps; the game's view shows world −X to the right of +Y, so for the Allied player looking north, low X is on the right of the screen.

A town in streets and blocks: six blocks of terraced houses, a hotel and a railway station, laid out in two rows of four (cells 4–91 across, rows 14–43 and 52–81), with streets 4 cells wide between the columns (X 22–25, 46–49, 70–73) and an 8-cell street across the middle (Y 44–51). About 3,800 m² (over a third of the map) is indoors. The ground is cobbles; house floors are planks, the station hall flagstones, the courtyards grass. The map uses the default 20-minute time limit.

| Zone | Cells (X, Y) | Size | Points per minute | Notes |
| ---- | ------------ | ---- | ----------------- | ----- |
| Allied DZ | 36–59, 1–10 | 24x10 | | South edge. |
| Axis DZ | 36–59, 85–94 | 24x10 | | North edge. |
| VP Station | 32–39, 31–38 | 8x8 | 5 | Allied side: the station hall, between its two platforms. |
| VP Hotel | 55–60, 54–59 | 6x6 | 6 | Axis side: the hotel lobby. |
| VP Crossroads | 44–51, 44–51 | 8x8 | 3 | The centre of the map, the same distance from both DZs. |
| VP Allied Courtyard | 80–85, 26–31 | 6x6 | 2 | The courtyard of the south block on the Allies' left. |
| VP Axis Courtyard | 10–15, 64–69 | 6x6 | 2 | The courtyard of the north block on the Allies' right. |

- **Terraced blocks** (18 or 20 x 30 cells): a ring of houses 4 cells deep round a walled courtyard. Each house has a street door and windows (a window every third cell along the outer and courtyard walls), and the courtyard has a doorway on each side. Houses are divided by **party walls**, each with **one weakened cell** (§9.4) in its middle: C4 on it opens a way into the next house, so a squad can move along a block without stepping into the street. The map has 54 weakened cells; each soldier carries one C4 charge (§4.2), 20 a side.
- **Hotel** (cells 50–69 x 52–81, Axis side): the lobby (the VP, with a reception desk and two pillars) behind the south doors, and corridors of rooms behind it, two of their walls weakened. Doors to the south, north, east and west streets.
- **Station** (cells 26–45 x 14–43, Allied side): one hall with a platform (low wall) on each side of the rail bed, ticket offices by the south door where the rails come in, crates and barrels on the platforms. Doors on all four sides.
- **Crossroads**: a well in the middle, two wrecked cargo trucks across the street (full cover, blocks sight) and sandbags across the two side streets that meet it. Abandoned cars stand in two of the side streets, sandbags in front of each DZ.
- **Asymmetry.** The hotel is the stronger building (many small rooms, harder to clear) and is worth more; the station is closer to the Allied DZ (about 25 m against 51 m; the hotel is 29 m from the Axis DZ, 47 m from the Allies'), and its platforms give cover all the way across the hall. Levers if bot batches show one side winning too often: Axis too strong → a weakened wall from the street into the lobby, or the hotel down to 5; Allies too strong → the hotel up to 7, or a door from the hotel onto its neighbouring courtyard.
- **Balance check (v0.84):** in 40 bot 5v5 matches (20 with sides swapped) the south (station) side won 23 and the north (hotel) side 17, and the Allies 23 to 17; neither is a clear edge. Every match ended in annihilation within about 3 minutes, with the bots fighting in the streets, so the VP values are untested until people play it or bots learn to hold rooms. Review: `Docs/Balancing/2026-11-30_street_blocks/`.
- **Not yet:** buildings are one storey; there are no roofs (interiors show from above, as on every map); bots don't clear rooms or use C4 to mouse-hole.
- Built by `Scripts/Maps/build_street_blocks.py`, which generates the plan from the block rectangles and writes it to `Saved/MapAudit/street_blocks_plan.txt`.

## 11. Victory Conditions

- **Annihilation Victory:** A team wins immediately if all soldiers on the opposing team are killed.
- **Victory Point Victory:** A team wins if they hold all VPs simultaneously for a continuous 5-minute duration.
- **Holding** means owning (§10.3): a contested VP keeps its owner and still counts. The timer restarts whenever the team stops owning every VP. The duration is the VP Win Timer (§3.5, `VPWinTime` on the game mode).
- **Points Victory:** when the Match Time Limit (§3.5) runs out, the team with the higher score (§11.3) wins.
- **Draw:** if both squads are wiped out at the same moment (e.g. by one grenade), the match is a draw. So is a match whose time runs out with the scores level (compared in whole points).
- Annihilation and Victory Point Victory end the match at once, whatever the score.
- Injured soldiers bleed out (§5.1), so a match with only injured soldiers left always ends in annihilation (or a draw) unless medkits get them back up.
- When the match ends the server shows the result to every player and the game pauses: the debrief (§11.4) with Victory / Defeat and how, each team's score by source, the match's progression and every squad's record. Until the debrief arrives a banner shows the result and each team's kill points and VP points. Reporting the result for ELO (§14.4) is not yet implemented.

### 11.1 Play-Test Bot

For testing without a second player, a squad no player commands is given to a server-side AI bot (`ASquadBot`). It gives its soldiers only orders a player could give (move, stop, face, grenade), so it follows every rule (own line of sight to shoot, grenade arcs, stress, reloads, wind-ups). Its soldiers fire on their own (§5.3) exactly like the player's.

In a networked game (§14.1) the bots start once the first player has joined. A player who joins a team a bot is running takes the squad over at once, and a team every player has left goes back to a bot.

**Plays like a person, not a script:**
- **Simulated camera.** The bot sees through a camera with the same angle, field of view and zoom limits as the player's (it plays at a fairly wide zoom). It looks at one area at a time, pans at the player's pan speed, and moves its attention between its soldiers every few seconds (fighting soldiers first). A soldier coming under fire or getting hit off screen draws the camera there after a short delay, as a flashing squad card would.
- **Noticing enemies.** An enemy is noticed only when the bot's team spots it (§9.3), it is on the bot's screen, and no wall or tree hides it from the camera. Noticing takes a reaction delay (about 0.5–1 s) plus extra time for a prone enemy, an enemy in cover, or one near the edge of the screen. The bot remembers noticed enemies at their last seen cell for about 10 s after losing them.
- **One order at a time.** Orders go out with a short gap (about 0.3–0.8 s) between them, like clicks.
- **Minimap.** The minimap shows every enemy the team spots (§13), so an enemy spotted off screen is noticed too, more slowly (about 1.5–3 s), and followed while the team keeps it in sight.
- **Finishing moves.** A soldier on the move usually completes its move into position. Only a good shot (45%+) at a noticed enemy with at least 5 steps still to go may make the bot stop it to fight, and that is decided once per contact (40% of the time). A soldier under fire with 4 or more steps to go to a spot that has no cover either is redirected into the nearest cover instead.
- **Grenades** are noticed after a short moment when they land on screen; the bot then moves soldiers out of the blast if it has time.

**Plan:** one soldier per VP (unowned VPs first), spare soldiers reinforce the most threatened VP. Because of the squad cohesion limit (§4.3) it only spreads over VPs that fit inside 30 m together (and near any injured squad-mates); since an empty VP keeps its owner, it takes the rest in turn. On Farmstead, A and C are too far apart, so it holds A+B or B+C. Soldiers pick cells in their VP with cover facing where the enemy is believed to be, spaced apart. Of those, cells that can see where the enemy is (within 40 m) score higher, so a slot is a firing position and not just a hiding place. They throw grenades at recently seen enemies when shots are poor or enemies bunch up (never near a squad-mate). When a squad-mate is injured, the bot notices after 1–2.5 s and sends the closest soldier with a medkit within 12 m that isn't under fire to treat it (§5.2), stops the injured soldier crawling so the medic can reach it, and leaves the medic alone until it finishes (a grenade landing nearby still makes it dodge). Once the injured soldier has **45 s** or less before it bleeds out (§5.1), the bot sends a medic from up to **30 m**, but only one that can walk there and finish the 7 s treatment in time.

**Tactics:**
- **Bounds.** A long move to a slot is broken into bounds that each end in cover against the expected enemy and get closer to the slot: up to **12 m** with no enemy expected, **7 m** when **cautious**, with a pause in cover at the end of each (0.3–0.9 s, or 1.5–3 s when cautious). Cautious means an enemy is known, the soldier is under fire, or it is within **25 m** of a VP the team doesn't hold or that is contested, since the enemy is heading for the same VPs. When cautious, even the last few metres into the VP go via cover. With no cover on the way, the soldier goes straight.
- **Overwatch.** When cautious, at most half the squad's able soldiers move at once; the others stay put and shoot.
- **Watched ground.** A soldier doesn't move (bound, slot, flank) to a spot, or past a midpoint, that an enemy noticed in the last second can see without cover in between, unless that enemy is pinned: under fire or at Major stress or worse. A medic waits the same way before going to a casualty lying in an enemy's sights. So squad-mates firing on an enemy is what lets the others move (fire and movement).
- **Fire and movement.** A soldier stopped on its way to its slot that is trading shots below 30% carries on to its next bound when it may, unless it is at Major stress or worse.
- **Cover under fire.** A soldier under fire without cover against the threat moves to nearby cover (within 5 cells, its VP preferred), unless it has a shot of 35% or better at a target of its own.
- **Heads down.** Behind hay or a low wall, a soldier at **66** stress or more whose best shot is below 30% goes prone, which hides it from the front (§9.3), and stands up again at **30** stress or if the cover no longer faces the threat.
- **Flanking.** A soldier whose best shot is below 25% because a recently seen enemy within rifle range is in cover may move up to **8** cells to a cell where that cover doesn't count, it can see the enemy and is at least 5.5 m from it, for a clearly better shot (20 points or more, counting its own cover and the walk). It holds there for 20 s, then goes back to its VP. One soldier per squad flanks at a time, each at most every 25 s, and not across watched ground.
- **Standing up.** A prone soldier (e.g. just treated with a medkit, which leaves it prone, §5.2) is ordered to stand before it moves, so it doesn't crawl.

All bot tuning (zoom, reaction times, order gap, contact rules, bounds, overwatch, flanking) is on the `ASquadBot` actor. Console: `squad.Bot 0` stops the bot, `squad.BotDebug 1` draws its screen (yellow) and the enemies it is noticing (orange) or knows about (red), `squad.VPWinTime <seconds>` shortens the VP timer for testing.

**Several squads per team:** each squad no player commands has its own bot. A team's bots act like teammates who can see each other: each VP looks `FriendlySquadSpreadPenalty` (6 m) further away for every soldier another friendly squad has already sent there, so the squads spread over the VPs; a bot never throws a grenade near any friendly soldier and doesn't pick a cell another friendly squad holds or is heading for.

### 11.2 AI Test Matches (balancing)

Bot-only matches on a dedicated server with no clients, recorded for balancing. `Scripts/AIMatchBatch.ps1` runs a batch (one server process per match, on a fixed 30 Hz step as fast as the CPU allows, about a minute for ten 4v4 matches); `Scripts/Tests/analyze_match_stats.py` turns the records into tables. Results and reviews go in `Docs/Balancing/`.

- `squad.SquadsPerTeam <n>` — squads per team; extra squads are copies of the level's squad placed in the team's deployment zone. Set before the map loads.
- `squad.MinPlayers 0` — a dedicated server starts at once with bots only.
- `squad.MatchSeed <n>` — seeds the bots and every soldier's hit rolls (0: random). Runs with the same seed are close but not identical.
- `squad.MatchStats 1` — the server writes `Saved/MatchStats/<time>_seed<n>.json` (result, per-soldier and per-team totals, events) and `_shots.csv` (every shot: positions, range, stance, cover, hit chance, roll, result).
- `squad.MatchTimeLimit <s>` ends the record as a timeout; `squad.QuitAfterMatch 1` closes the server after writing it. The batch script turns the real match time limit off (`squad.MatchTime -1`) so batches compare with earlier reviews; `AIMatchBatch.ps1 -PointsTimeLimit <s>` turns it on, and the record then carries each team's `score`, `kill_points` and `vp_points` (§11.3).
- `squad.SwapSides 1` — each faction starts in the other's deployment zone with its own rifles (tells a map-side bias from a faction bias).
- Combat model: projectile combat (§16) by default; `AIMatchBatch.ps1 -Rolls` (`squad.Ballistics 0`) runs the older hit-chance rolls. In projectile matches shot rows carry the estimated chance, a roll of -1 and where the round went; the JSON adds friendly-fire, stray-hit, rounds-stopped-by-cover and hit-part counts per team.
- Shot rows also record whether the shooter was braced, whether the target was already injured when the round arrived (so a kill can be told apart as outright, within 5 m, or finishing off), and in the projectile model the target's exposure and the body part hit.
- **Position track and rushes:** each record also writes `_track.csv`: every living soldier's cell, stance, whether it is moving, leaning on cover, spotted by the enemy or under fire, and its state (active / stunned / injured), every 0.5 s. From it `analyze_match_stats.py` finds **approaches**: a soldier closing from over 15 m to within 10 m of the nearest active enemy in 15 s or less, having done at least half the closing itself. An approach is a **rush** if the soldier was moving for 60% of it and spotted for 50% of it (charging across open ground), otherwise **covered**. It is **won** if the soldier injures or kills an enemy between the start of the approach and 20 s after arriving, before going down itself, and **lost** if it is injured, stunned or killed first. **Rush success** = won / (won + lost). Above 50% means charging pays, the failure Divided We Fall's reviewers described (`Docs/Predecessors.md`). Track it in every balancing review, next to the covered-approach win rate. Grenade stuns are not credited; the thresholds are constants at the top of the script. The same tracks give an **Exposure** table: the share of active soldiers' time spent seen by the enemy, seen in the open, seen while moving and under fire, which shows how much the bots use cover.
- `squad.TuningOverrides "Prop=Value;Prop=Value"` (`AIMatchBatch.ps1 -Tuning`) — sets properties of the soldier, weapon and projectile data assets in memory for that server, to trial tuning values without editing the assets. `Scripts/Tests/compare_trials.py` puts several trials (each run with and without `-SwapSides`) side by side: results, death times, rounds fired, stress reached, grenades and medkits.
- **Firing-range comparison** (`squad.DemoCombat [hitrate|engage|all] [rounds] [reps] [quit]`, `Scripts/CombatModeDemo.ps1`): Allied soldier 1 fires at Axis soldier 1 on lanes found on the map, each trial run with `squad.Ballistics` 0 and then 1 on the same geometry, stress held at 0. Hit-rate trials keep the target invulnerable in a fixed stance; engagements play out injury (the target drops prone where it is) and the finishing shot. `Scripts/Tests/compare_combat_modes.py` combines these with AI match records of both rule sets.
- **Watching a bot match** (`Scripts/WatchAIMatch.ps1`): builds the code on disk (skipped with a warning while the editor is open), starts a local dedicated server with `squad.SquadsPerTeam` squads a side (default 4) and `squad.BotsKeepSquads 1`, and opens one maximised client that sees every soldier (`squad.RevealAll`). With `squad.BotsKeepSquads 1` a joining player is placed on a team but takes over no squad and gets no test weapons; the bots run every squad and the player only watches. Options: `-SquadsPerTeam`, `-Map`, `-Seed`, `-Ballistics`, `-NoReveal`, `-Lag`; `-Stop` closes it. The match is recorded like any other (`squad.MatchStats`).

The bots decide these matches, so the numbers show how the rules play under bot tactics, not under skilled players.

### 11.3 Match Score

Every match keeps a score for each team. It decides the match when time runs out, and is shown at every ending.

- **Kill points:** each time a soldier dies, the opposing team gains **4 points** (`PointsPerKill` on the game mode; _provisional_). Points go by who died, not who fired: a soldier that bleeds out counts, and a team kill scores for the enemy.
- **VP points:** each owned VP gives its owner its points per minute (§10.3, default 2), counted continuously. A contested VP still counts for its owner, as for the VP hold.
- **Example:** time runs out after 20 minutes. Each team killed 2 enemy soldiers (8 points each). The Allies owned VPs A and C for about 10 minutes each (40), the Axis owned VP B for 10 minutes (20). The Allies win 48 to 28.
- **Time limit:** default **20 minutes** (`MatchTimeLimit` on the game mode), counted from the start of the match (the end of pre-deployment, §10.7). A map sets its own on its `AGridManager` (`MatchTimeLimit`, 0 = the default), since bigger maps need longer. Testing: `squad.MatchTime <s>` overrides it (below 0: no time limit).
- **Live display (for now):** a score bar at the top centre of the screen. Allied score on the left, Axis on the right, a bar between them split by each team's share of the points (half each at 0-0), and the match clock in the middle (amber in the last minute). The VP hold timer sits just below it.
- **Open question: how much to show during a match.** A live, exact score lets a player read off kills they could not see ("our points went up, so that grenade got him"). The kill feed (§13) already reports every kill to everyone, so it gives the same away. Alternatives to try later:
  - each team sees only its own score, and the head-to-head is revealed at the end;
  - no score until the end;
  - a rough tug-of-war bar that moves in coarse steps and updates only every minute or so;
  - a kill feed that lists only kills your own team made or saw.

### 11.4 Debrief (after-action report)

When a match ends, every player sees the debrief over the battlefield (since v0.74; it replaces the result banner once it arrives). From top to bottom:

- **Result:** VICTORY (brass), DEFEAT (red) or DRAW, as seen by the player's team; how the match ended (§11); map, match length and the player's side.
- **Score cards**, one per team: the final score (counting up as the report opens), then the points by source: **kill points** (enemy dead x `PointsPerKill`) and **each VP's** points, with how long the team held it and how many times it took it. The player's team is tagged YOUR TEAM, the winner WINNER.
- **Match progression graph:** both teams' scores over the match (the player's team drawn brighter, on top), each kill marked on the scoring team's line with a tick on the time axis (team kills in grey), each VP capture marked with the VP's letter, and a strip under the graph showing how the VPs were split between the teams over time. The lines draw in from left to right as it opens.
- **Squad tables**, one per team: every squad (players and bots) with command role (CO / XO, §13.1), rank (§12.1), regiment and name, then **K** (enemy soldiers it killed), **TK** (friendly soldiers it killed), **LOST** (its soldiers that died), **CAP** (VP captures with one of its soldiers in the zone), **PTS** (kill points its kills earned the team) and **ELO** (the player's rating change from the match). The player's own squad is highlighted.
- **Footer:** "NEXT MATCH IN m:ss" on a dedicated server with `squad.RestartAfterMatch`, and a **Hide report / Show report** button that folds the report away to look at the battlefield.

**Rules.**
- Kills are credited to the squad of the soldier that fired the killing round or threw the grenade / placed the C4 (bleed-outs to whoever caused the injury), as in the kill feed. Team points still go by who died (§11.3), so a team kill scores for the enemy and shows as TK, not K.
- **ELO** stays what sets a player's rank (§12.1). The debrief will show each player's change from the post-match ELO service (§14.4); until that exists it shows "PENDING". Bots show no ELO.
- The graph samples the match every **5 s** (`DebriefSampleInterval` on the game mode) plus at the start and end; at most **200** events are kept.

**Networking.** The server records everything during the match (`SquadGameModeDebrief.cpp`) and publishes one replicated `FMatchDebrief` on the game state only when the match ends, so it gives nothing away during play. Each client's HUD opens the widget (`USquadDebriefWidget`) when it arrives.

## 12. Game Modes, Ranking & Matchmaking

### 12.1 K-Factor Rules & ELO Tiers

All new players begin at an ELO of 100. K-Factors determine rating volatility:

- **New Players (<200 ELO):** K-Factor 50 (Fast calibration).
- **Standard Matches (200–2000 ELO):** K-Factor 30.
- **Veteran Matches (2001+ ELO):** K-Factor 15 (Protects high ranks).
- **Opens Mode:** Uses a 0.5x multiplier on the player's K-Factor.
- **Regiment Matches:** K-Factor 40.

**Player Rank Ladder:**

| ELO        | Rank                    |
| ---------- | ----------------------- |
| 0–100      | Private                 |
| 101–200    | Private First Class     |
| 201–300    | Corporal                |
| 301–400    | Sergeant                |
| 401–500    | Staff Sergeant          |
| 501–600    | Platoon Sergeant        |
| 601–700    | Master Sergeant         |
| 701–800    | First Sergeant          |
| 801–1000   | Sergeant Major          |
| 1001–1500  | Warrant Officer (W-1)   |
| 1501–2000  | Warrant Officer (W-2)   |
| 2001–2500  | Warrant Officer (W-3)   |
| 2501–3000  | Chief Warrant Officer   |

### 12.2 Game Modes

- **Ranked Mode:** Fixed 5v5. Full ELO weight. Parties up to 5 may queue.
- **Opens Mode:** 2v2 to 32v32. Reduced ELO impact. Open lobbies or loose matchmaking.

### 12.3 Regiments

A Regiment is a persistent group of players (Max Size: 50) that competes collectively under a shared name and tag, accumulates its own ELO rating, and queues for Regiment battles.

- **Structure:** Commanding Officer (1), Executive Officer (1–3), Company Commander (1–8).
- **Matchmaking:** Regiments group in a party and queue via a dedicated Regiment Matchmaking pool (functionally identical to Ranked queue flow, rather than manual challenges).
- **Regiment ELO & Ranks:** Starting ELO is 100.

| ELO       | Regiment Rank                                   |
| --------- | ----------------------------------------------- |
| 0–100     | None                                            |
| 101–200   | Second Lieutenant                               |
| 201–300   | First Lieutenant                                |
| 301–400   | Captain                                         |
| 401–500   | Major                                           |
| 501–600   | Lieutenant Colonel                              |
| 601–700   | Colonel                                         |
| 701–800   | Brigadier General                               |
| 801–900   | Major General                                   |
| 901–1000  | General                                         |
| 1000+     | General of the Army (Reserved for the #1 Regiment) |

## 13. Controls

All controls are designed for keyboard and mouse and are implemented with Enhanced Input (Input Actions + Input Mapping Contexts).

- **Camera:** Pan with W/A/S/D or Screen Edge, or hold the Right Mouse Button and drag (the ground follows the cursor). Rotate with Q/E, or hold the Middle Mouse Button and drag sideways. Zoom with Scroll Wheel. A right press that travels less than 8 pixels before it is let go is a Right Click (it acts on release); one that travels further only drags the camera. While the tactical map is open the mouse does not move the camera behind it. A match starts with the camera over your own squad (soldier 1), looking from your Deployment Zone towards the middle of the map.
- **Pointing through walls:** the cursor picks the grid square on the ground under it, looking through full walls, window walls, low cover, hay bales, trees and props, so a square behind a wall can be clicked (move, face, grenade) without turning the camera. Only soldiers catch the cursor. Pointing at the foot of a wall picks the wall's own square (a move there is refused). _(v0.69-v0.82: the cursor stopped at full walls and window walls.)_
- **Selection:** Each soldier is numbered 1–4. Above each of your own living soldiers the number shows as **rank chevrons**: 1–4 stacked chevrons pointing down, white with a dark outline, just over its head (gold while the soldier is selected), and the same chevrons sit beside the number badge of its squad-bar card. Other players' soldiers carry no number, only their commander's rank and name. Pressing that number (1/2/3/4) or Left Clicking the soldier selects it. Left-dragging a box on the battlefield selects your living soldiers inside it (an empty box keeps the selection). The cursor goes through soldiers already selected to the cell behind them, so the cell a selected soldier's body covers on screen can be clicked. Double-tapping the number (two presses within 0.3 s) also moves the camera over that soldier. Backtick (\`) selects all. With several soldiers selected, every order applies to all of them: a move sends the lowest-numbered living soldier in the selection (normally soldier 1) to the clicked cell and the others keep their current formation around it (same spacing and orientation), with any soldier whose spot is blocked taking the nearest free cell, and the group stopping short if it would leave soldiers behind further than the squad cohesion limit (§4.3); an attack order makes every selected soldier fire at the target; and a grenade order makes every selected soldier throw one grenade at the target cell. (The developer console uses F10, not backtick.)
- **Commands:** Left Click to Move (sent on release; a press that drags becomes a box selection). The destination cell flashes red, with the moving soldier's rank chevrons painted flat on it, pointing down the screen like the ones over its head whichever way the camera faces (steady while the square blinks; a soldier standing on the square covers them), until the soldier arrives (or the order is cancelled). A dashed red line runs on the ground from the soldier along the route it is taking (its path, cell by cell) to that cell, flowing toward it and ending in an arrowhead. It is brighter and thicker for selected soldiers, shrinks as the soldier walks and shows only for your own soldiers. Shift + Left Click on ground to Face: works at any time, including while walking (the soldier keeps looking that way as it walks) and while treating a casualty; it stops an attack in progress. Shift + Left Click on enemy to explicit Attack. Alt + Left Click to Throw Grenade: it lands on the exact point where the cursor meets the floor, through walls (pointing at a full wall aims at the ground behind it); while Alt is held the highlighted square is where it will land and the selected soldiers turn to face it (§7). Control + Left Click on a downed ally to Drag / Release (§5.4). Left Click is also how every menu and panel is used.
- **Movement & cover overlays:** with soldiers selected, a faint smooth circle on the ground (where several squad-mates limit the move, the overlap of their 30 m circles) marks the furthest they can be sent before the squad cohesion limit shortens the move (§4.3; for a group, where its lead soldier can go with the formation kept; hidden when the whole living squad is selected). These overlays count only cover pieces: hay bales, low walls, windows, trees, and full walls at a corner or the end of a wall (open ground beside the wall cell along its face). Standing against the middle of a full wall's face shows neither the cover preview nor the vision cone (the wall still gives its cover value as above). Hovering a free cell next to cover shows, round that cell, the 60° arc each adjacent piece of cover protects against (§9.2): the cover the soldier will lean on when it arrives (it faces the way of its last step and leans on the cover nearest that) is bright green and labelled with its full value, the rest dim amber with the back-turned value. Not shown while Shift or Alt is held. When one of your soldiers settles into cover (once it has finished turning to lean on the cover after arriving, so the cone shows where it actually looks, not the way it ran in; not again when it turns away and back), a faint cone of its vision (±60° of its facing, out to the 40 m sight range and cut off where cover blocks sight of a standing soldier, §9.3) flashes up for about 2 s. It is one shape, fanned out from where the soldier stands: for a soldier leaning out past a wall's edge (§9.2) it widens to take in what it sees from the open cell beside the wall's end (everything beyond the wall's row, or, looking down a wall's face, outwards from it). Debug: `squad.VisionFlashDebug 1` keeps each cone on screen until the soldier moves and draws it stronger. All of these are drawn for your own soldiers only. **Grenade range (v0.86):** round each selected soldier that has grenades (not downed), a faint dashed amber ring marks its 10 m throw range (§7), centred on its square; it is a little stronger while Alt is held to aim. Always on for now (it may later become a training aid); `squad.GrenadeRangeRing 0` hides it.
- **Context Menu:** Right Click on an injured ally, on the battlefield or on its squad-bar card, opens a small menu at the cursor titled with the soldier's number. For now its one entry is **Use medkit** (§5.2), showing which soldier will treat and whether it walks over first, or, greyed out, why nobody can (e.g. no medkits left in the squad). Left Click an entry to choose it. A click anywhere else, a Right Click elsewhere, Esc, the command wheel or opening the tactical map closes it; the click that closes it does nothing else. It also closes by itself when the soldier is treated or dies. Right Click never moves soldiers.
- **Squad Bar:** A translucent bar along the bottom of the screen shows one card per soldier (1–4): rifle, rounds loaded / spare rounds for that rifle, one pip per round in the magazine (replaced by a progress bar while reloading), grenades, medkits, stance, a stress meter with the tier thresholds marked (§8.1), and health state (Active / Bleeding with seconds left until it bleeds out, §5.1, or Injured with seconds left and (MEDIC) while being treated / Stunned with seconds left / KIA). A soldier holding fire (§5.3) has a red stripe along the top of its card and a solid red **Hold Fire** tag ahead of every other tag. Status tags show, most urgent first: Shocked, Under Fire (a round was fired at the soldier or it was stunned in the last 2 s), Dragged / Dragging, Medkit (treating, with seconds left) / To Medic (walking over) / Treated / Medic Coming, Grenade Out (stepping back or winding up), Firing with the current hit chance, Cover (and its type) while leaning on cover, Spotted / Exposed (an enemy can see it, in or out of cover) and Moving; with none of these it shows Ready (or Down). A card flashes red when its soldier is hit or stunned. Selected soldiers' cards have a gold border and sit slightly raised. Left Click a card to select that soldier; Shift + Left Click a card adds it to or removes it from the selection. Clicks on the bar don't reach the map. The loot & trade menu opens just above the bar.
- **Injury markers:** above every injured soldier of your team (your squad and allied squads), a red cross on white in a small glass panel, with the seconds left until it bleeds out (§5.1) beside it: white, red in the last 10 s (the cross pulses), teal while a medic is treating it (timer paused). Only the cross when bleed-out is off. Never shown for enemy soldiers.
- **Aim Lines:** While one of your soldiers is attacking, a line runs from its muzzle to its target, with corner brackets round the target and the soldier's number and current hit chance beside it. The line is amber and dashed (flowing toward the target) while the soldier is still finishing a step, turning or aiming; solid red once it is firing; dim grey and dashed while reloading. Only your own soldiers' aim lines are shown. Placeholder soldiers have no rifle model yet, so the line starts at chest height just in front of the body; it will start at the rifle's muzzle once soldiers carry weapon meshes.
- **Score Bar:** Top centre of the screen: each team's score, a tug-of-war bar split by their share of the points, and the match clock (§11.3). The Victory Point hold timer appears just below it while one team holds every VP.
- **Kill Feed:** The top right of the screen lists recent kills, newest on top (up to 6, each fading out after 8 s). Each line reads killer → weapon → victim. The killer and victim each show their player's rank as a short tag (PVT, PFC, CPL, SGT, SSG, PSG, MSG, 1SG, SGM, WO1, WO2, WO3, CWO, from §12.1) followed by their regiment tag in brackets if they have one (e.g. "1SG [LER]"), with the player name beneath; names are blue for your team and red for the enemy. Between them is a rifle or grenade icon, the chance of the roll that killed (for a rifle, the killing shot's final hit chance after cover, §5.3/§9; for a grenade, the 10% kill chance, §7.1) and the rifle's name (or "Grenade"). A soldier that bled out (§5.1) is credited to whoever fired the injuring shot, with that shot's rifle and chance and "- bled out" after the rifle's name. Kills by grenade are credited to the thrower, including kills of their own team. Soldiers no player commands (test enemies) show as "PVT Axis Squad" / "PVT Allied Squad". Kills are decided and reported only by the server and sent to every player.
- **Minimap:** The bottom left of the screen shows the whole map, turned so your own Deployment Zone is at the bottom and the enemy's at the top. It is a dark plan view: full walls are white lines, windows pale blue, low walls grey, hay bales tan and trees green dots; Victory Points are outlined in their owner's colour (neutral white, flashing amber while contested) with their letter, and both Deployment Zones are faintly outlined. A white outline shows the ground the camera currently sees. Your soldiers are dots in their squad-bar colours with a translucent cone showing which way each is facing (selected soldiers have a gold ring and a stronger cone; dead soldiers are a grey ×). Allied soldiers from other squads on your team are light-blue dots. Enemies are red dots, shown only while your team can see them (§9.3), using the same server-decided visibility as the battlefield. The minimap shrinks to stay clear of the squad bar on narrow screens. Left Click on the minimap centres the camera on that point; holding the button and dragging keeps the camera following the cursor (clamped to the map edge if the cursor leaves the minimap) until released. Clicks on the minimap never reach the map, so they can't issue orders. The team's plan marks and order requests (§13.1) are drawn on the minimap too. A small expand button in its top-right corner opens the tactical map; for the CO and XO, a pulsing "N ORDER REQUESTS" tag sits just above the minimap while requests are waiting.
- **Tactical Map:** M (or the minimap's expand button) opens and closes the tactical map (§13.1); Esc also closes it.
- **Command Wheel:** Hold Left Ctrl for the command wheel; tap it to Ping (§13.2). A left click while the cursor is still in the wheel's centre closes the wheel and counts as Ctrl + Left click (so dragging a downed ally, §5.4, still works). Its Build slice opens the Build sub-wheel for C4 and wall reinforcements (§13.3).
- **Loot / Trade:** Tab opens and closes the loot & trade menu for the selected soldier (§5.5). Clicks on the menu don't reach the map. Inside it, click moves a whole stack and Shift + click moves one (one clip for ammo).
- **Stance:** Pressing X toggles prone (Prone ↔ Standing) and C toggles crouch (Crouched ↔ Standing) for the selected soldiers; pressing the other key while prone or crouched switches straight to that stance (e.g. crouched + X goes prone). With several soldiers selected, the key sends all of them to its stance; only when every selected soldier able to change is already in that stance does it stand them up. Soldiers show stance by their animated posture (standing at low ready / kneeling on one knee / lying face-down with the rifle forward), playing a short transition when the stance changes while standing still, plus a text label. Without a model asset they fall back to placeholder beans (upright / squashed / lying face-down). Injured soldiers lie prone (crawling) and cannot change stance; stunned soldiers lie prone until the stun ends, then return to their previous stance; dead soldiers lie face-up and turn grey.
- **Hold Fire:** Pressing H toggles hold fire (§5.3) for the selected soldiers: if any of them is firing freely, all of them hold fire; if all already hold, all are released. A soldier holding fire shows a red **HOLD** tag above its head, under its status line (own team only).
- **Audio:** The top left of the screen has a speaker button that mutes / unmutes all sound and a master volume slider (0–100%, click or drag; moving it unmutes) with the volume shown beside it. Saved per player between sessions. Clicks on it never reach the map.
- **In-match menu:** Esc opens it when there is nothing else for Esc to cancel (in order: a debug click tool, the context menu, the command wheel or live drawing, the tactical map, the loot menu). It dims the battlefield and offers **Return to game**, **Settings** (the video / audio / camera panel of §3.4.2) and **Quit**. The match keeps running underneath, and the battlefield takes no clicks or keys while it is open (soldiers carry on with their orders). **Quit** first warns that the match goes on without you, a bot takes command of your squad for the rest of the match and you can't rejoin (after the result: that the match is over), then offers **Leave to main menu**, **Quit to desktop** or **Stay in the match**. Esc goes back from Settings or the warning to the menu, and closes the menu from there.
- **Debug Menu (development builds only):** F6 opens and closes the debug menu (see the v0.36 changelog). A picked click tool stays active until right click or Esc, and a hint stays at the top left while it is active, even with the menu closed. The squad bar still selects soldiers while a tool is active.

### 13.1 Tactical Map & Command

**Opening it.** Pressing **M**, or clicking the expand button in the minimap's corner, opens the tactical map: the same plan view as the minimap (same orientation, your Deployment Zone at the bottom, the enemy's side at the top), enlarged to fill most of the screen and centred, over a darkened battlefield. Soldier dots are larger and your soldiers show their numbers. A side panel to its right holds the plan tools, the team list and order requests. The squad bar, minimap and loot menu are hidden while it is open. Clicks never reach the battlefield while it is open; keyboard commands (selection, stance, camera) still work. M or Esc closes it (Esc first cancels a stroke being drawn).

**Command roles.** At all times the server ranks each team's players by individual ELO (§12.1): the highest is the **Commanding Officer (CO)**, the second-highest the **Executive Officer (XO)**. Ties go to whoever joined the match first. A team with one player has a CO and no XO. Roles are re-checked continuously, so if the CO leaves, the XO becomes CO. These match roles are separate from the Regiment roles in §12.3. When you become CO or XO a notice tells you to press M.

**Planning rights.** The CO and XO may draw on the map. Either of them can **Delegate** planning rights to any other team-mate from the team list (shown with a **PLN** tag), and **Revoke** them again. Planners may draw and erase their own marks. The CO and XO can erase anyone's marks and **Clear** the whole plan. Players without planning rights see the map and plan read-only; for them a click on the map just moves the camera.

**Plan marks.** Each tool makes one kind of mark:

| Tool    | How to draw          | Mark                                                       |
| ------- | -------------------- | ---------------------------------------------------------- |
| View    | Click / drag         | (no mark) moves the camera to that point                   |
| Push    | Drag start → end     | Blue arrow: advance / push this way                        |
| Hold    | Drag start → end     | Green line with ticks on the enemy's side: hold this line  |
| Route   | Drag freehand        | Pale-yellow path with an arrowhead: route to take          |
| Defend  | Click                | Green shield: defend this position                         |
| Attack  | Click                | Orange target: attack / assault this position              |
| Rally   | Click                | Gold flag: rally / regroup point                           |
| Enemy   | Click                | Red diamond with ×: enemy reported here                    |
| Erase   | Click a mark         | Removes it (right click does the same with any tool)       |

Point marks and the ends of arrows and lines snap to cell centres (§10). Strokes shorter than one cell are discarded. Hovering a mark shows what it is and who drew it (role and name). When someone else adds marks, every team-mate gets a notice ("New orders from CO …"). A team's plan holds up to **40 marks** (provisional); drawing another removes the oldest. Freehand routes are thinned to **64 points** (provisional).

**Requesting orders.** Any player who is not CO or XO can press **Request orders** on the side panel. The request is marked at the centre of their squad's living soldiers as a pulsing amber ring labelled with their rank and name, on the tactical map and minimap. The CO and XO get a notice and a waiting-requests tag above their minimap. In the side panel's request list they can **Go to** a request (moves the camera there) or **Acknowledge** it. The requester is told who acknowledged; the ring turns green and disappears after 8 s. A player has at most one open request (asking again renews it) and must wait **15 s** between requests; unanswered requests expire after **60 s** (all provisional).

**Networking.** Each team has one server-owned plan actor, replicated **only to that team's players**, so the enemy never receives it. Every change is a Server RPC from the player controller; the server checks the player's team and role and fills in the author. Roles and planning rights live on the replicated player state. Tuning values (mark and route limits, request cooldown and lifetimes) are properties on the plan actor (`ATacticalPlan`).

### 13.2 Command Wheel & Pings

**The wheel.** Holding **Left Ctrl** opens a radial command wheel centred on the cursor. It works over the battlefield (the point on the ground under the cursor), the minimap and the tactical map (the map point under the cursor), but not over the squad bar or loot menu. Move the cursor towards a slice and let go of the key to choose it; letting go in the centre does nothing. A **quick tap** (released within 0.25 s without choosing) is a **Ping** at the cursor. Right click or Esc closes the wheel without choosing. The point the wheel opened on is where the chosen order goes.

**Slices.** Spot is always at the top; the rest run clockwise.

| Slice          | Who                            | What it does                                                                                                 |
| -------------- | ------------------------------ | ------------------------------------------------------------------------------------------------------------ |
| Spot           | Everyone                       | Red warning ping: enemy spotted here. Snaps onto the nearest enemy your team can see within 1.5 m of the point. |
| Ping           | Everyone                       | Cyan ping: look here / go here.                                                                                |
| Push           | CO, XO, planners (§13.1)       | Arrow from the wheel's point; it follows the cursor until a left click places it.                             |
| Hold line      | CO, XO, planners               | Hold line from the wheel's point; it follows the cursor until a left click places it.                         |
| Route          | CO, XO, planners               | Route from the wheel's point, traced by moving the cursor; left click finishes it.                            |
| Defend         | CO, XO, planners               | Defend shield on the wheel's point (placed at once).                                                           |
| Attack         | CO, XO, planners               | Attack target on the wheel's point (placed at once).                                                           |
| Rally          | CO, XO, planners               | Rally flag on the wheel's point (placed at once).                                                              |
| Erase          | CO, XO, planners               | Erase mode: left click marks to remove them (planners only their own); right click / Esc ends it.             |
| Build          | Everyone                       | Opens the **Build sub-wheel** in place (§13.3): C4 and Wall Reinforcement on the wall at the wheel's point.    |
| Request orders | Everyone except the CO and XO  | Same as the tactical map's Request orders button (§13.1).                                                      |

So a player without planning rights has a four-slice wheel (Spot, Ping, Build, Request orders) and the CO / XO / planners a ten- or nine-slice one. Build is **always** a sub-wheel, for every player, so it looks and works the same whichever wheel it comes from.

While a line is being placed or erase mode is on, a hint at the bottom of the screen says what to do; clicks don't issue soldier orders, the camera still moves (keys and screen edge), and right click, Esc or Left Ctrl cancels. Marks placed from the wheel are the same plan marks as the tactical map's and follow the same rules (snapping, limits, permissions).

**On the battlefield.** To keep the play area readable, everything here is drawn faint and see-through (plan marks at about 40% opacity, pings about 70%, request rings about 55%); a line being placed and a mark about to be erased are drawn stronger. The minimap and tactical map draw them at full strength. The team's plan marks are drawn over the play area where they lie on the ground: arrows, lines and routes along the ground, point marks as icons standing just above their cell. Open order requests show to the CO and XO as amber rings with "… needs orders". Pings show as a pulsing ring on the ground with their icon above it and the pinging player's rank and name ("ENEMY - …" for a Spot). A ping off screen shows as an arrow at the screen edge pointing towards it. Everything is also drawn on the minimap and the tactical map (with the player's name on the tactical map).

**Ping rules (provisional).** Spots last **10 s**, Pings **6 s**, fading out over the last second. A player can ping at most once every **0.5 s** and have at most **3** pings up at once (a new one replaces their oldest). Pings belong to the team's plan actor, so they are server-checked and **only the team** receives them.

### 13.3 Buildables

Buildables are things a soldier places on a weakened wall (§9.4): **C4** (§7.2) and **Wall Reinforcement**. Each soldier carries one of each (§4.2).

**The Build sub-wheel.** Choosing **Build** on the command wheel (§13.2) reopens the wheel in the same place as the Build sub-wheel, with the same look. It has one slice per buildable, in loadout order (C4 at the top, then Reinforce clockwise). Each slice shows the buildable's name and how many are left across the squad's living soldiers (e.g. "C4 x3"). Under that it shows which soldier will place it and how many that soldier has left (e.g. "Soldier 2 (1 left)"), or, greyed out, why it can't be placed here: NO BREACHABLE WALL HERE, WALL BREACHED, WALL REINFORCED / ALREADY REINFORCED, SELECT A SOLDIER, NO C4 LEFT / NO REINFORCEMENT LEFT, CAN'T REACH WALL, or the chosen soldier's state (STUNNED, INJURED, SHOCKED, DRAGGING, …). The sub-wheel stays open once Left Ctrl is let go. **Left click** a slice to choose it (pressing and releasing Left Ctrl over it also works). A click in the centre (marked X), **right click** or **Esc** closes it without choosing. Choosing a greyed-out slice, or an order the server refuses, shows the reason in orange at the wheel's point for a moment, like a grenade's BLOCKED.

**Target and who places it.** The point the wheel was opened on picks the wall: the weakened-wall cell under it, or the one right next to it if the point is on the open cell in front of the wall's face (within 75 cm of that wall cell's centre). Of the selected soldiers, the **nearest one** (straight line to the wall cell) that carries the buildable and can reach the wall places it; with several selected, only that one goes.

**Placing.**
- The soldier walks to the open cell orthogonally in front of that wall cell's face that is quickest to walk to, which is the side it is approaching from. If neither face cell of that wall cell is free and reachable within the squad cohesion limit (§4.3), it uses the nearest face cell of another cell of the same wall. If it has none, the order is refused with CAN'T REACH WALL. A buildable has to be placed from the side of the wall to stick.
- Once it is standing still on that cell it kneels facing the wall and channels for **7 s** (both buildables). It can't shoot meanwhile. The soldier's status line shows the buildable and seconds left (e.g. "C4 5s", or "TO WALL (C4)" while walking over). A progress bar with the time left floats over the soldier, for its own team only. To the enemy it is just a soldier (seen by the normal rules).
- **Interrupted** (the item is kept, and only used up when the channel finishes) by any new order to the soldier (move, stop, attack, grenade, stance change, drag, medkit, another build), by the soldier being stunned, injured, killed or dragged, or by the wall being breached meanwhile. A face order doesn't interrupt it: the soldier keeps facing the wall. Becoming Shocked part-way doesn't interrupt the channel (_provisional_), but a Shocked soldier can't start one, and one still walking over stops (it can't move, §8.1).
- **Who can place:** an Active soldier that isn't Shocked, dragging or being dragged, and carries the buildable. C4 can't be started on a reinforced wall, and a reinforcement can't be started on one that is already reinforced (a reinforcement still being placed when another one finishes stops, keeping the item). A soldier already placing C4 when the wall becomes reinforced carries on, and that C4 explodes without breaching (§7.2).

**Wall Reinforcement.** Can be placed from **either side** of the wall. When the 7 s finish, the wall is reinforced (§9.4) and can't be breached any more. Any C4 already on that wall whose fuse is still burning becomes a **dud** (§7.2).

**Not yet:** buildables can't be looted or traded (they aren't in the loot menu and stay with a dead soldier's body) (_provisional_). The play-test bot (§11.1) doesn't use buildables.

**Networking.** The order is a Server RPC from the player controller (`ServerOrderBuild`: buildable, the wheel's point, the selected soldiers). The server re-checks everything (only the player's own living soldiers, the wall, who carries it and can reach it) and picks the soldier itself. The channel runs on the server; the charge, the wall's reinforced / breached state and the counts belong to the server. Tuning lives in the soldier data asset (`USoldierData`, `DA_SoldierTuning`): `Buildables` is the list of buildables in the loadout, each with its kind, name on the wheel, count per soldier (`StartingCount`, 1) and placement time (`PlaceTime`, 7 s). New buildables are added to that list (plus their effect in code). C4's `C4FuseTime` and `C4BlastRadiusScale` sit next to it.

### 13.4 UI Technology & Style

**Technology.** In-game screens are **UMG widgets built in C++** (no Blueprint widget assets), on one shared style kit (`SquadUIStyle.h`). Full screens (debrief §11.4, pre-deployment §10.7, the in-match menu §13) are composed from UMG panels. The always-on HUD layer (`USquadHUDWidget`, since v0.77) paints the **squad bar, score bar, VP hold strip, kill feed and notices** with Slate in the same style; it takes no clicks and tells the HUD where the squad cards are, so selecting soldiers works as before. The **minimap, tactical map, loot and context menus, command and build wheels, audio controls and the injury markers over injured friendly soldiers** are still drawn on the canvas (`ASquadHUD`) but use the same palette and fonts (canvas text goes through the SquadUI faces). While a full-screen UMG screen is up, the HUD layer and canvas panels stay hidden.

**Style: tactical glass** (chosen in v0.78 from eight mock-ups). Dark see-through glass panels (near-black blue-grey) with a hairline light edge and two **cut corners** (top right, bottom left); key panels (selected squad card, banners, menus, the tactical map side panel, the debrief graph) carry a 2-pixel **amber line** along the top. Amber is the accent: selection, headings ticks, the match clock window, primary buttons (solid amber, dark text), victory. **Teal** for good states (active, cover, ready), **orange** for warnings, **red** for danger and defeat; team colours (§10.3) as stripes and text. Numbers are monospaced and zero-padded (ammo `08 /062`, squad `01`, score `024`); bars are segmented (stress: 10 segments), empty ammo rounds are outlined. Screens open with short motion (counting scores, lines drawing in).

- **Palette, fonts and builders** (panel, section header, button, tag, bar) live in the style kit: change the look there, not per screen.
- **Fonts:** **Rajdhani** (Medium, SemiBold, Bold) for words and **IBM Plex Mono** (Medium, SemiBold) for numbers, both SIL Open Font License, as .ttf files in `Content/UI/Fonts` (licences alongside). The style kit builds runtime font assets from them (no editor import), used by the UMG screens and the canvas alike; packaged builds stage the folder (`DirectoriesToAlwaysStageAsUFS`). If the files are missing it falls back to the engine's Roboto.

## 14. Server-Side Architecture (Google Cloud Platform)

Because the game relies on deterministic grid movement, true RNG shot calculations, and a strict ELO ladder, peer-to-peer (P2P) or listen-server networking is insufficient. The game utilises a secure, authoritative server backend hosted on Google Cloud Platform.

### 14.1 Dedicated Game Servers (GKE & Agones)

- The game runs strictly on headless **Unreal Engine dedicated servers** (a `Server` build target, Linux, built from the engine source). The server is the ultimate authority for line of sight, stress, and hit-chance RNG; clients only send orders (Server RPCs) and render replicated state.
- **Google Kubernetes Engine (GKE):** Servers are containerised and deployed globally.
- **Replication (implemented):** the server simulates every soldier and replicates what clients need to show it (position, stance, health, stress, ammo, timers, orders in progress); clients only animate and render. Orders and loot actions go to the server as RPCs and run only after it checks the soldier belongs to the sender. Grenades are launched on the server; clients fly a copy of the same arc, and only the server's blast does damage. Line of sight decides what each client draws (§9.3).
- **Playtest server (interim):** until the GKE / Agones setup exists, friends' playtests run on a single Google Cloud VM hosting the dedicated server (`Docs/Playtest.md`). Each build carries a build ID: the server refuses clients of other builds (the client is told to update, and its launcher updates itself), and reloads the map after each result so a session can play match after match.
- **Local testing:** development runs the same way on one PC: Play-in-Editor as a dedicated server with networked clients, or `Scripts/LocalMultiplayer.ps1` for separate server and client processes (see `CLAUDE.md`).
- **Agones:** This open-source game server orchestrator (via its Unreal Engine SDK plugin) manages game server lifecycles, spinning up dedicated 5v5 or 10v10 instances exactly when matchmaking completes, and shutting them down when the match concludes.

### 14.2 Matchmaking (Open Match)

- Instead of native Steam matchmaking, the game uses **Open Match** to handle the custom ticket logic required for routing players based on their ELO, K-Factors and Regiment standings. Matched players receive the allocated Agones server address and connect via Unreal's client travel.

### 14.3 Persistent Backend (Cloud Spanner)

- Player profiles, individual ELOs, Regiment rosters, and hierarchical roles are stored in **Cloud Spanner**, offering horizontal scalability and relational consistency.

### 14.4 Post-Match ELO Calculation (Cloud Functions)

- To prevent client-side manipulation, clients never calculate their own ELO. Once a match ends, the authoritative dedicated server (from the server-only `AGameMode`) pushes the raw match result to a secure **Cloud Function / Cloud Run** endpoint. This serverless function executes the K-Factor math and updates the database in Spanner.

### 14.5 Lobby Service (M1, local)

- An ASP.NET Core service in `Backend/LobbyService` (no external packages; runs locally with `dotnet run`, deployable to Cloud Run later). It keeps profiles in a JSON file for now (Spanner later, §14.3).
- **Clients** keep one WebSocket open to it (`/ws`) for the whole session, through matches as well (the connection lives on the game instance), so presence and invites keep working. Sign-in is by player name in M1 (no password; development only); Steam auth tickets replace it later. Messages are small JSON objects (`Backend/LobbyService/PROTOCOL.md`).
- **Dedicated servers** started with `-Lobby=<url>` register with the service, report every second (heartbeat) and receive their match assignment in the reply: map, mode, players with their tickets and teams. Once the map has loaded for that match the server reports *ready* and the service sends the players to it; at the end it reports *finished* and goes back to idle. This stands in for Open Match + Agones (§14.1, §14.2) until they exist.
- Local test: `Scripts/LocalLobby.ps1` starts the service, a matchmade dedicated server and N clients on the main menu.

## 15. Future Scope

- Additional Squad Types (Machine Gun team, Sniper pair, Mortar crew).
- Unit Customisation.
- Additional Maps & further Cover Destruction (weakened walls that can be breached are in, §9.4; destroying other cover such as hay bales, low walls or trees is not).
- Spectator Mode & Replay System (Unreal's built-in Replay/DemoNetDriver is a candidate).

## 16. Projectile Combat (default combat model)

_The game's combat model since v0.67 (server cvar `squad.Ballistics`, default **1**; 0 brings back the hit-chance rolls of §5.3 for comparison). It replaces the hit-chance roll (§5.3) and the flat cover reductions (§9.1) for rifle and machine-gun fire; everything else (sight lines §9.3, movement, grenades, stress tiers, injuries) is unchanged. All values are starting points for tuning and live in `UBallisticsData` (spread multipliers, posture, flight, friendly fire) and `UWeaponData::SpreadMrad`._

### 16.1 Rounds

- Every round is its own projectile, simulated on the dedicated server only. It leaves the muzzle at **850 m/s**, stepped each server tick, and stops at the first thing it touches: the ground, cover, or a soldier. A round that touches nothing is dropped after **60 m**.
- Cover uses the same shapes and heights as grenade collision (§7): walls, windows and bales are slabs across their cells; low walls stop rounds below **90 cm**, hay bales below **75 cm**, window walls everywhere except the opening (sill **90 cm** to top **200 cm**); full walls and corners stop everything; a tree stops rounds on its trunk (radius **22 cm**) below its canopy height.
- Hay is soft: a round has a **50%** chance to pass through each bale cell it crosses (70% until v0.83).
- No bullet drop at these ranges. Clients draw the tracer from the muzzle to where the round stopped, and play the shot when the round lands (about 0.01–0.05 s after firing).

### 16.2 Body and posture

- Each soldier has six hit spheres (head, chest, belly, hips, thighs, shins) placed by its posture: standing, crouched, prone, braced or leaning out. They are worked out from replicated state, so server and clients agree.
- **Braced:** a soldier standing still, not prone, and leaning on low cover (hay bale, low wall, window sill, §9.2) crouches and rests its rifle on top. Its head shows **18 cm** above the top of the cover, its shoulders just reach it, and the rest is hidden. It is drawn crouched. While reloading it **ducks** fully below the cover (**45 cm** lower).
- **Leaning out** past a wall's edge (§9.2): the head moves **62 cm** sideways past the wall's end, the chest 60% of that, the belly 30%, the hips and legs not at all.
- **Up against cover:** a soldier leaning on cover stands with its whole body moved towards it (45 cm, or 15 cm facing a full-height cover square on, §9.2). The braced and leaning-out offsets above are measured from there.
- Injured and stunned soldiers are prone (§5.1), so they lie low behind cover.

### 16.3 Spread

- Each round leaves with a random angular error, normal in both directions. One-sigma spread = weapon spread × posture × stress × injury, widened against a target in cover, plus recoil:
  - Weapon: **20 mrad** for the M1 Garand and Gewehr 43 (40 cm at 20 m, v0.83; was 16), **16 mrad** for the machine guns, 24 / 22 mrad for the Thompson / MP 40 (`UWeaponData::SpreadMrad`).
  - Posture: braced **×1** (×0.6 until v0.83: resting the rifle steadies it, but the soldier keeps its head down), crouched **×0.8**, prone **×0.7**, standing ×1.
  - Stress: × (1 / the tier's accuracy multiplier, §8.1): ×1 / ×1.05 / ×1.33 / ×2 from Calm to Shocked.
  - Injured: **×1.5**.
  - Target in cover (v0.83): when the target has cover against the shooter (§9.2: hay, low wall, window, wall edge or tree, within 60° of its direction), a one-sigma **aim error of 40 cm** at the target is added in quadrature (σ = √(spread² + (400 mm / range)²), e.g. 57 mrad at 7 m, 13 mrad at 30 m): only a small, bobbing piece of the target shows. Half (20 cm) when its back is to the cover. `CoveredTargetAimErrorCm`; `CoveredTargetSpreadMultiplier` (×1) can widen the angular spread as well.
  - Recoil: **+2 mrad** per round, recovering **8 mrad/s**, at most **10 mrad**.
- The soldier aims where most of the target's visible body lies within its spread at that range: a head over a wall, a soldier's chest in the open.

### 16.4 Hit chance shown

- The hit chance in the HUD, used for automatic targeting and by the bots, is an estimate: 64 sample rounds (32 until v0.83) spread in a fixed pattern are traced against the target as it stands now, and the share that reach it is the chance. The readout also shows how much of the target is exposed, e.g. "28% - 14% EXPOSED (BRACED)".
- Automatic target choice (§5.3) ignores enemies with nothing showing, and drops an automatic target that ducks fully out of sight; an explicit attack order still fires at a hidden target.

### 16.5 Hits, friendly fire and stress

- A round that reaches an enemy hits it with the usual effects (§5.1: injured, or killed if already injured or within 5 m). It may hit an enemy it wasn't aimed at.
- **Friendly fire:** a round that reaches a soldier of the shooter's own team injures it if it is unhurt, and never kills. Every friendly and stray hit is recorded in AI test matches (§11.2) so how often it happens can be tracked.
- **Stress (replaces "every round fired at a soldier", §8.2):** every enemy within **1.5 m** of a round's path (including where it stopped) gains **8 stress** once per round (_provisional_, v0.58, `NearMissStress` in `UBallisticsData`; the roll model's 12 per shot, §8.2, would stress more here because one round can pass several soldiers and every round of a burst counts), reduced by its cover against the shooter as before. Casualty stress (§8.2) applies too. Crossfire stress (§8.2) is unchanged.

### 16.6 Open questions

- Spread values per weapon: the machine guns still use the old rifle value (16 mrad).
- Injured-only stalemates (§11.2 review) happened more often than with rolls (6 of 20 test matches timed out, against 2 of 20). Bleed-out (v0.54) and the points victory on a time limit (v0.61) now end every match; prone soldiers behind cover are still hard to hit.
- Whether soldiers should stay braced while being shot at, or duck on their own under heavy fire.
- A prone shooter about 4 m from a low wall or window still has line of sight to a soldier braced behind it, but nothing of that soldier is exposed to its muzzle (the estimate shows 0%) and every round hits the wall. Automatic targeting skips such a target; an explicit attack order fires anyway. Decide whether line of sight should account for muzzle height, or the attack order should refuse ("NO CLEAR SHOT").

### 16.7 Comparison with hit-chance rolls (2026-11-23)

_These findings predate v0.83, which made cover protect much more (§16.3); see 16.8._

Firing-range demo and 40 + 40 AI matches (§11.2), full review in `Docs/Balancing/2026-11-23_combat_modes/`. Findings, not rules:

- The hit chance shown matches what happens in both models (within about 2 points at the firing range).
- Projectile hit rates fall smoothly with range (standing target in the open, standing shooter: 100% at 4 m, 51% at 16 m, 11% at 40 m), where rolls are flat inside each band (about 65% from 8 to 20 m). Target and shooter stance matter only with projectiles: a prone target at 20 m is hit 16% of the time against 36% standing, and a prone shooter hits more.
- Braced behind cover at 12-20 m, soldiers are hit about as often in both models (about 25% rolls, 18-33% projectiles). At 4 m cover does little against projectiles, and beyond 20 m a low wall still lets 5-7% of rounds hit the head, where rolls give 0%.
- Out of cover a hit does the same in both models (about half injure, 10% kill at 5 m or less, 40% finish an injured soldier). A soldier injured while braced behind cover drops prone out of sight and can't be finished from the front in either model. That is the main source of injured-only stalemates, which rose from 6 to 11 of 40 matches with projectiles.

### 16.8 Cover against cover (2026-11-30, v0.83)

Firing range (`squad.DemoCombat duel`) and 20 AI matches, review in `Docs/Balancing/2026-11-30_cover_accuracy/`. Findings, not rules:

- Target braced behind a low wall or window, shooter braced behind the same cover: hit **15%** at 4 m, **8-9%** at 7 m, 4-8% at 10-15 m, 1-5% at 20-40 m (before: 100 / 77 / 77-53 / 36-4%). Behind hay: 16% at 4-10 m, 8-11% at 15-20 m. A standing or prone shooter in the open does about the same. The shown chance is within about 3 points of the real rate.
- AI matches: as quick as before (2.6 min, almost all by annihilation), since most fire is at soldiers in the open; hit rates against targets behind wall edges fell from 22% to 7% and behind low walls from 19% to 7.5%.
