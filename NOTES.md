# Notes

Measurements, what was changed and why, build by build, and what other ports can use. The builds before 0.1.0 were tests; the numbers of
them are kept, so what an older section says may have changed since. "PC" is the same engine built for a PC in 32 bits (`tools/b.sh`). MB is 10^6 bytes.

## The badge build

`make DEVICE=tanmatsu` gave `build/tanmatsu/application.bin`: 2,443,680 bytes (release build 2,293,600) of the 3,276,800 that fit; since the ninth build the game code is no longer in it. The first build ran on
the badge on 2026-12-29: `forge5` loaded in 21.0 s, then a median of 12.5 pictures a second, slowest tenth 8.2, lowest free PSRAM 2.27 MB. The second and third ran there the same
day (results under "Third build"), and so did the fourth (under "Fourth build"); the fifth was played by hand on 2026-12-29 (under "Fifth build"); the sixth has only run on the PC. The P4 on the badge runs at 360 MHz.

- **Raven's two modules were in the app** until the eighth build, each linked into one object with its names hidden (`components/engine/module.cmake` of that time; since then: "Ninth build"). A mission loads one as `dlopen()` would:
  its variables get their start values again and its constructors run (`port/ef_modules.c`).
- **Memory** (`tools/badge-memory.py`; fixed part from the app's file, blocks counted on the PC with the badge's pools):

  | | MB |
  |---|---|
  | Game module 1.65, menu module 1.30, engine and drawing 2.24, start values 0.13, code that runs from PSRAM 0.33 | 5.64 |
  | Pools and blocks, highest in the tour (while `stasis2` loads): hunk 10.49, zones, sound 1.63, textures and store, the rest | 22.88 |
  | **Together, of 31.7** | **28.5** |
  | Left | 3.2 |

  The table is about 1.3 MB too hopeful: for the first build it said 3.6 MB left, and the badge had 2.27 MB at the lowest moment. So expect about 2 MB in `stasis2`.
  Hunk: `stasis2` 10.27 MB of 10.49, `forge5` 9.65, `borg1` 7.7, `scav5` 5.6, `voy5` 4.9.
  While `stasis2` loads, 1.8 MB of its curved surfaces go through the zone; the zone may grow by 3 MB for that (`ZONE_REGIONS_MOST`). Internal RAM: 0.25 MB is fixed.
- **Loading** needs no more than play: the map is read by lumps (`CM_LoadMap()`), of a crew model only what is not poses, sounds come ready.
- **The data**: `tools/make-data.sh <folder of the game's paks>` makes `run/card/eliteforce` (in the first builds other scripts did, with fewer missions). Textures and sounds are in it as they lie in memory. No films.
- **The map's checksum must be the original one.** The game compares it with the `.nav` and `.sqd` files. With another it makes those anew at each start and writes them to the card.
- **A run by itself**: `tools/tour.txt` on the card as `/sd/eliteforce/autorun.txt`; `components/engine/port/ef_tour.c` has the format. `tools/tour.sh` is the same run on the PC.

Faults found on the way, both in the game or our cuts: `NPC_FindPathToGoalPos()` looked up a route with an index of -1 (it read what lay before the table, and with our shorter table
that was a crash); the ring of unpacked poses kept its frames over a change of mission.

## Second build

- **`borg1` stood on five dots.** They are the screen for skipping a scene, not the loading screen. A picture ran game ticks for at most 12 ms; a tick on the badge takes
  longer than that, so each picture ran one tick of 50 ms and the skip was slower than the scene. On the PC, one tick a picture at 15 pictures a second: 87 s. With 300 ms a picture: 0.7 s.
  No snapshots are built during a skip but the last two.
- **Commands from the game to the player's side were lost** (subtitles, objectives, changes of music): the first badge build copied a snapshot only up to its entities, and the
  number of the last command lay after them.
- **Snapshots.** Per tick and per picture all entities were copied, 21,000 of 48,000 cache lines (PC simulation, `tools/lines.sh`, `forge5`). Now an entity has a version, and only changes
  are copied. The boxes of the entities lie side by side for the traces. L1 lines a picture 117,800 to 62,300, L2 lines 48,100 to 30,100. 0.44 MB less in the game module.
- **Drawing.** The black bars beside a mission's picture were 19,200 of 133,000 pixels in the slowest loop, and are gone. Detail textures are off (`r_detailtextures 0`).
- **Code from PSRAM.** 404 functions that run in 5% or more of the pictures but are never busy were added (`tools/calls.sh`, `tools/add-functions.py`): 304 KB of the 320.
- **Loading.** `forge5` unpacks 61 MB for a map of 10.5 MB, as each part is looked up from the start of the compressed file. A map that is stored and not compressed is read
  directly (`unzSeekStored()`). The loading screen is drawn three times a second, no more once for each file; the CRC is gone. The log has a line `load:` for each part.
- **Tour.** Pictures without the mission in them are not measured, and it says BAD. `reload <name>` loads a saved game.
- `pak1.pk3` leaves out all voices and two pieces of music: 26 MB in place of 54. Those sounds play in silence, so lips and scripts keep their time.

## Third build

The second build on the badge, 2026-12-29, median pictures a second and slowest tenth: `forge5` 16.4 / 10.6, `borg1` 9.0 / 7.3, `stasis2` 9.7 / 6.4, `scav5` 19.0 / 10.1,
`voy5` 14.6 / 10.4. Loads 9.6 to 15.1 s. Lowest free PSRAM 2.05 MB. The third build ran there the same day: `borg1` 12.0 / 9.0,
`stasis2` 13.2 / 8.6, `borg3` 18.5 / 10.8, `voy16` 13.2 / 7.9, loads 9.1 to 12.7 s, lowest free PSRAM 1.30 MB (while `stasis2` loaded).

**Where the 105 ms of `borg1` went** (badge counters and profile): core 0 was busy the whole time, 42 Mcycles for the engine and 45,000 to 55,000 lines of the L2 cache. Game 18.5%, float
library 11, corners of triangles 10, the bridge 10, its share of the drawing 9, marks and shadows 10, collision 6.6. In `stasis2` drawing was the larger part, a third of it in the loop for pixels
that no fast loop covers.

- **Shadows of the crew.** For each figure, also out of view, the engine cut the shadow out of the floor again in every picture. Now figures out of view have none, and a shadow that stays
  where it is keeps its polygons (`tr_marks.c`). `R_BoxSurfaces_r` 2,142 to 711 lines a picture.
- **Float math.** Raven's code calls `sqrt`, `sin` and the like in double precision; the P4 has no such unit. `port/ef_math.hpp` sends them to the single-precision ones.
- **The entity.** What `G_RunFrame` reads of each entity lies side by side: 7,267 to 3,515 lines. Boxes for touch and link lie in their own table.
- **Drawing.** Own loops for four ways of blending, a depth loop by four, a filter with less arithmetic, and triangles that are wholly hidden are left out. Six pictures in the simulator
  (`tools/raster/price.sh`): 33.3 to 24.9 M instructions.
- **The picture**: blending and filter differ by rounding, menu pictures at their edges by half a texel at most. Nothing else is meant to differ.

**Loading.** "models, pictures" had 1.6 to 2.8 s that were neither card nor unpacking. One cause is found: 1,100 to 5,800 calls of `fopen()` for each mission that fail, most of them for voices that a
figure does not have, each looked up as a loose file beside the paks. Now the engine knows which folders are there at all (`FS_FolderIsThere()`), and 0 to 8 are left. **On the badge that was only about a
quarter of it**: 1993 to 1550 ms in `forge5`, 1814 to 1372 in `borg1`, 1604 to 1295 in `stasis2`. The remaining 1.3 to 1.6 s are not explained yet. The curves of `stasis2` were each compared with all
others (5 s); now only those whose boxes meet. A save had a picture of 256 KB, always black; now 100 x 60 in 16 bits, and with the mission on it.

**Keys, pad, menus.** Every menu was walked through on the PC with the keys alone, and again with a made-up pad alone, whose
reports go through the decoder of badge_hid (`port/ef_usb_test.c`). `tanmatsu.cfg` has the keys; the game reads it once, and "Default settings" reads it again. The engine turned 720 degrees a second at full
stick and knew no slow walk; now 245, and walking follows the stick. In the load menu the chosen line, pressed again, loads. "Video" is grey, as nothing in it works here.
A slider goes from end to end in 20 steps, no more in 100.

**Saves.** Saved by hand from the menu, walked away, loaded from the menu: the same place, direction, health and ammunition, and the same picture. A save is Raven's structures as they lie in
memory, so those of the PC game and of the builds before this one do not fit; they are left out of the list and refused.

**The campaign.** The paks got the menus and all other missions, speech and music: 642 MB. All 66 maps load and
run 9 s with the badge's pools, none is short of memory; `stasis2`, `borg3` and `stasis1` are the tightest, with 2.9 to 3.0 MB left by `tools/missions.py`, so about 1.6 MB on the badge. The films are left out.
**Raven's own faults** found by loading all missions in one session: `Q3_SetPrecacheFile()` wrote past the end of its string (it broke the heap in `voy7`), and the table of sounds was full after 21 missions, as
nothing ever left it.

## Fourth build

On the badge, 2026-12-29, median pictures a second and slowest tenth: `borg1` 13.0 / 9.7, `stasis2` 13.1 / 8.8, `borg3` 19.4 / 11.5, `voy16` 13.8 / 8.6. Mission loads 9.0 to 12.7 s, the change from
`borg1` to `borg2` 9.8 s, a saved game 13.7 s. Lowest free PSRAM 2.09 MB (third build: 1.30). No crash, no late refresh of the panel in 13,900. `stasis2` gained little or nothing, the others 5 to 8% in
the median. Health, armour, weapon and ammunition went along to `borg2`.

Aim: the slowest tenth of the pictures (8 to 9 a second), more free PSRAM at a load, and the way from one mission to the next.

- **One tick of 100 ms in place of two of 50** when two are due for one picture (`sp_longticks 1`, 0 turns it off). Not in scripted scenes and not while a scene is skipped. The player still moves in
  two steps of 50, things whose time came in the first half are run first with that time (`G_ThinkDue()`), and turning speeds and animations count double. Raven's enemies decide
  every 100 ms anyway. L2 lines a picture at 12 a second (PC, `tools/lines.sh`): `borg1` 39,100 to 34,700, `stasis2` 23,500 to 21,000. The gain is larger the slower the picture is.
  Fights compared, 8 to 10 runs for each of 8 kinds of enemy (`npc spawn` in front of the player; the other kinds under "Fifth build"): six
  kinds take the same health in 9 s, 11 to 64 points, within 9 of each other. The melee of `StasisShooter` stopped in
  4 of 10 runs with long ticks and in 0 of 10 without. From 16 different places it was 1 of 16 and 0 of 16. The cause is Raven's: `NPC_FacePosition()` takes a yaw error of -0.003 degrees for 359.997, so
  an enemy that ends up a hair to the wrong side swings without a hit. Left as it is.
- **Alpha-tested surfaces** (grids, the walls of `stasis2`) have their own loop, `cut_out()`, and the depth tests for them go by four. Six pictures in the simulator: 21.23 to 19.82 M instructions; colours differ
  by one step of 5 bits at most.
- **The list of triangles is sorted into bands by the first core that is free**, no more always by the engine's core.
- **Pool of 8 MB in place of 10** (`com_hunkMegs`). The hunk goes on in pieces of the heap, so a mission takes what it needs. Worst mission on the PC (`tools/missions.py`, `stasis2`): 2.94 to 3.67 MB free;
  `borg3` 3.03 to 5.04. The badge had 1.6 MB less than this table for `stasis2`, so expect about 2.0 MB. What holds it at that moment: hunk 8.4 MB, 1.9 MB of curved surfaces in the zone, 2.9 MB of textures.
- **Every change of level that the maps name** was made on the PC by its own trigger, 168 of them, from a fresh start of its map, with all weapons and 200 / 200. All arrive (from `voy4` and `tour/deck08` by `_brig`; `voy13` without firing first, as a shot there hits the crew and leads to the brig). Health, armour and
  ammunition go along each time; weapons too, except where the start point has Raven's flag NOWEAPON (15 maps: most Voyager decks, `_brig`, four holodecks). Found by it:
  - `voy13` crashed in its first picture if no picture had been drawn before it. The test for a portal leaves its surface in `tess` (`R_MirrorViewBySurface()`), also in the original engine.
    On the badge the loading screen is drawn first, which hides the crash.
  - `voy4` and `tour/deck08` name a map `brig` that is not in the game, beside `_brig`: an error and the main menu. It is skipped now.
  - `tour/deck02` names a start in `tour/deck01` that is not there: also an error. The map's own start now.
  - After such an error every later change was refused, as one was still "pending".
- **Crouch, use and zoom by the pad**: seen in pictures; "use" on a weapon terminal filled the ammunition from 286 to 300.
- **Timers inside "models, pictures"**: a second line `load: of it, card included:` for models, skins, shaders, sounds and files. On the badge: models 1.2 to 2.0 s in 256 to 534 calls, shaders
  about 0.5 s, skins 0.1 to 0.5, files 0.1 to 0.2, sounds under 0.1.

## Fifth build

Played by hand on the badge on 2026-12-29 with a USB mouse: "works great, sounds good, plays well too", saving and loading work. The F key and a controller work too.
What did not work was to find out how the story at the start is skipped: nothing on the screen said so.

- **Opening a pak again took about 20 ms each time.** The engine opens a pak anew for each file that it reads in pieces, and on the badge an open walks the whole chain of the file on the
  card (`CONFIG_FATFS_USE_FASTSEEK`; `pak3.pk3` has 560 MB). The badge's log shows it: 5 such files 114 ms, 7 files 142, 9 files 206. It is in no timer for reading. One load of `borg1` opened `pak0.pk3` 47 times, mostly
  for models and animations. Now each pak keeps one spare handle (`FS_KeepHandle()` in `files.c`): 107 openings became 8 in a run of `borg1` and `borg3` (`strace` on the PC). Expected on the badge: loads about 1 s
  shorter, and no stop of 20 ms when a long sound begins (worked out, not measured). Up to four more files stay open, each with a sector of 4 KB: expect up to 24 KB less free internal RAM (81 KB in the fourth build). Byte order, normals and allocation are not the cause: `R_LoadMDR()`
  is 3,462 of 552,000 cache lines of a load. The line `load: of it` now has the card's part of the models.
- **A leg of `scoutbot` was plain white.** Its skin names 54 surfaces and the table held 32, so the rest fell back to a plain colour. The table holds 64 now. It is the only skin of the game with more than 32.
- **Long ticks, all 12 kinds of enemy.** Health and armour lost in 13 s, 20 runs from different places, with long ticks / without: `Klingon` 63 / 65, `Malon` 73 / 74, `Species8472` 54 / 56, `warriorbot` 96 / 98, `scoutbot` 16 / 13
  (each ± 4), `StasisShooter` 82 / 79. No kind hits clearly less, so there is no rule for short ticks near enemies.
  `warriorbot` had not attacked because `npc spawn` gives it no orders, the crew drew its attention, and it stood with its back to the player. `runscript <who> <script>` gives it the campaign's own.
- **The yellow line round an opening in `borg2` is Raven's**: the border of a force field, 4 units wide, `textures/borg/forceborder3`, always bright. It is there with the original paks at full texture size too.
- **The second core: nothing taken.** Its profile (`borg1`, `stasis2`): `draw_world` 44 to 52% of the busy samples; by inlined function the triangle's own code 31%, the depth test 13, eight pixels at a time 11, the light map 7.
  No line has more than about 3%, so no single repair gives 5%. The one large waste left is in `stasis2`, where 2.3 to 3.2 pixels of the walls are drawn for each one that shows (`borg1`: 1.0 to 1.3). Tried: where that is so,
  the depth of the band first and the colours after it. In the simulator 1.5 and 2.9% MORE instructions for the two pictures it applied to, and 9 and 2 pixels differed. Taken out again.
- **The log says how long a save took to write.** The fourth build's log only bounds it: 1.7 s at most by hand, 0.2 to 0.4 s for the one at a mission's start.
- Checked on the PC: the tour, all 66 maps (least left: `stasis2`, 3.67 MB by the table), the 168 changes of level, `fs_restart` in a mission.

## Sixth build

Only run on the PC so far.

- **The start of the campaign.** After New Game and the load: 65 s of story in rolling text, 37 s of a scene with the camera, then play. F, or down on the pad's cross, skips both at once (Raven's "Skip cinematic").
- **A line says how**, for the first 7 s of each scene: "Skip: F, PAD DOWN, or click twice" (`SP_DrawSceneHint()` in `sp_integration.c`). It names the keys as they are bound at that moment. Shots of one conversation, less than 3 s
  apart, count as one scene.
- **The mouse alone**: a second click within 2 s skips; the first one shows "Click again to skip". Not one click, as the button also fires, and a player who still shoots when a scene begins would lose the story. Not holding,
  as nothing on the screen would show that something is going on. For the same reason clicks in the first 1.5 s of a scene do not count. No click in a scene reaches the game.
- Tested on the PC in `borg1`: F, pad, two clicks in the text, two clicks in the scene, two clicks 0.1 s apart. Each ends at the same place, direction, health and ammunition as watching it all; a save made there loads at that place. Not skipped by:
  three clicks in the first 1.5 s, and then single clicks 3 s and more apart.
- **`make RELEASE=1`**: no log, profiler or run by itself, in `build/tanmatsu-release`. Both builds use the same name in the launcher's store (slug), so one replaces the other.

## Seventh build

Run on the badge: the figure in Configure is whole. One fault, found by the port of Return to Castle Wolfenstein, which took this renderer.

- **After a clear of the depth in the middle of a picture, triangles were left out.** `hidden()` compares with the farthest depth of 16 columns before it asks whether that value is old, as depths only come nearer. A clear makes them far again,
  and the table kept its values. The in-game page Configure showed the legs of the figure only; pictures with a mirror or a second view lost up to a few hundred pixels (`voy16`, `tutorial`, `forge2`, `scav2`). The table is emptied at a clear now.
- `tools/raster/test-clear.sh` tests it with four made-up pictures (two failed before). With `DEFS=-DSGL_CHECK` the PC build draws every band without `hidden()` too and tells of each picture that differs: all 66 maps, the tour and the menus, 0 now.
- Six pictures in the simulator: 19.82 M instructions before and after, and the same pixels.

## Eighth build

No change of the game: only memory. On the badge without a fault: "Panel 480x800, PPA, one buffer", 0 late refreshes, 0 triangles dropped. Nobody has looked for a seam yet.

| Mission | Load, ms | Median, slowest tenth (fifth build) | Lowest free PSRAM (more than the fifth build) |
|---|---|---|---|
| `borg1`, with the change to `borg2` | 10,963 | 15.3, 10.4 (14.6, 10.0) | 5,234,920 (+1,303,268) |
| `stasis2` | 8,711 | 14.5, 9.2 (13.9, 8.9) | 2,850,960 (+768,044) |
| `borg3` | 9,051 | 20.0, 11.6 (19.1, 11.5) | 4,250,532 (+770,252) |
| `voy16` | 8,494 | 14.7, 8.8 (13.9, 8.5) | 5,042,028 (+779,596) |

The medians are 4 to 6% higher; one copy of the picture less is the likely reason, not proven. The larger gain of `borg1` is not only the buffer: the fifth build's run began with the menu, this one did not.

- **`num_fbs = 1` saved nothing until now.** The kit's `tpk_display` asked the driver for two buffers, was refused, and made a scratch buffer of the same 768,000 bytes; our logs say "drawing into a scratch buffer and blitting".
  Port kit v0.2.1 draws into the one buffer, right after the panel's refresh. The log then says "Panel 480x800, PPA, one buffer". A picture may show a seam while it changes.
- The kit's `CONFIG_TPK_PICOLIBC_FIX` takes the place of our `components/picolibc_put_fix`.
- `tools/tour-memory.txt`: `borg1` (with the change to `borg2`), `stasis2`, `borg3` and `voy16` as in `tools/tour.txt`, in about two and a half minutes.
- **What the memory could buy**, worked out for all 66 maps: free on the badge = the PC's count - 1.6 MB (the difference measured in `stasis2`, `borg3` and `forge5`) + 0.77. With 1 MB to spare as the limit:
  - Textures of full size (still 4 bits, with a store of 1.5 MB in place of 0.64) take 2.4 to 6.1 MB more with the store, 4.0 in the middle. 8 maps have too little (`stasis2` -1.7, `tour/deck04` -1.3, `stasis1`, `tour/deck08`, `borg3`, `forge5`, `dn6`, `voy16`), 11 would have less than 1 MB left,
    21 between 1 and 2 MB, 26 more than 2 MB. So never for the whole game, but by mission for 47 of 66.
  - Finest models (`r_lodbias 0`) cost 0.66 MB at most, so they fit in every map. Their time: `tools/tour-lod.txt`, which plays `stasis2` and `borg3` with 1, 0 and 1 again, the last to show
    the spread between equal runs. `r_lodbias` counts from the next load, so no build is needed. Not run on the badge yet. They stay as they are if the median falls by more than about 5%. On the PC they draw 3% more triangles in `stasis2` and 11% more in
    `borg3`; at 400x240 a man beside the player has a rounder shoulder and a better hand, and little else differs.
  - Finer curves (`r_subdivisions 4` in place of 12) cost 0.4 MB at most, but `stasis1` to `stasis3` stop in the load, because the zone of 4 MB is full. Not looked into.

## Ninth build: the game code in files of its own

The game code is under Raven's agreement and the engine under the GPL (`LICENSE.md`), so they are separate files, as in the original.

On the badge, 2026-12-30, by script, without a fault: 0 late refreshes, 0 triangles dropped. Both files loaded in 111 and 25 ms.

| Mission | Load, ms (eighth build) | Median, slowest tenth (eighth build) | Lowest free PSRAM (less than the eighth build) |
|---|---|---|---|
| `borg1`, with the change to `borg2` | 10,797 (10,963) | 15.3, 10.1 (15.3, 10.4) | 4,833,524 (-401,396) |
| `stasis2` | 8,721 (8,711) | 13.9, 8.8 (14.5, 9.2) | 2,427,020 (-423,940) |
| `borg3` | 8,965 (9,051) | 20.5, 11.9 (20.0, 11.6) | 3,819,672 (-430,860) |
| `voy16` | 8,620 (8,494) | 14.7, 8.8 (14.7, 8.8) | 4,610,140 (-431,888) |

A saved game loaded in 9.5 s. `stasis2` is 4% lower in the median, `borg3` 2% higher, the others are equal: one run each, so whether that is more than
the spread between equal runs is not known.

- `efgame.plg` (the game, what the player sees of it, scripts) and `efui.plg` (menus) lie on the card, in `/sd/eliteforce` or in the app's folder of the app repository. `components/modules` makes them,
  after the app and for that one build of it; `port/ef_modules.c` loads both before the engine starts and refuses files of another build, with a screen that says so.
  Before each mission the start values of the variables are read from the file again (33 KB; the menus' 116 KB when a menu opens after a mission).
- Sizes: app 1,432,656 bytes (2,444,432 before), `efgame.plg` 652,928, `efui.plg` 316,288. In memory with their variables 2,304,832 and 1,383,472.
- **It costs 423,936 bytes of PSRAM**, from the app's file. The modules' code and constants are 0.8 MB, but 0.13 MB of the game's functions ran from PSRAM before, and rooms kept for them and for start values are gone.
  By the PC's count and what the eighth build measured, every mission fits: all 46, and all 66 maps. Least left: `stasis2` 2.4 MB (eighth build: 2.85), `dn6` 3.0, `stasis1` 3.2, `forge5` 3.4, `borg3` 3.8; the rest more than 4.
- **What crosses the border**:
  - From the module into the app: 88 names for the game and 34 for the menus, all of the C and C++ library, the compiler's helpers or the chip's ROM. `link_module.py` stops at any other, and
    `efgame.plg.border.txt` lists them.
  - While it runs: the tables of functions that the original has too (`GetGameAPI`, `dllEntry` and `vmMain`, `GetUIAPI`), and the structures in them.
  - In the app, from Raven's tree: only headers. `sp_bridge.cpp` and `sp_ui_bridge.cpp` (GPL, AwayTeamEF) read `g_public.h`, `cg_public.h`, `ui_public.h`, `q_shared.h`, `tr_types.h`, `surfaceflags.h`, `channels.h`, `keycodes.h` and
    `vmachine.h`, 2182 lines of types and numbers, and `ef_android_compat.h` (124 lines). No function of them is in the app. To do without, the bridge would need declarations of its own for these tables.
  - In the modules, from here: `module_head.c`, `module_head.h` and `ef_math.hpp`, MIT. No GPL code. `bg_*` and `q_math.cpp` are Raven's own copies; the engine has its own `q_math.c` (GPL).
- **Checks on the PC**: `tools/modules/run.sh` loads the files beside the app's real code in the simulator, runs the constructors, asks for the tables, runs the destructors, and loads again: the second load equals the first to the byte.
  It does not play. `tools/raven-lines.py` looks for lines of Raven's in the GPL part of the repository: none.
- **Code out of PSRAM, another way** (not made): the chip runs code from flash through pages of 64 KB. A module in the badge's flash (AppFS), mapped to an address of its own, would take no PSRAM for
  its 0.8 MB of code and constants. It needs a place in AppFS beside the app, and a new loader. The code would be slower than from PSRAM when it is not in the cache.

## 0.1.0

- **The app looks for the full game**: `FS_NeedFullGame()` in `files.c` wants the maps of all 45 missions in the paks, by their names' hashes, without opening them. `tools/pack.py --maps` does the same for the paks of the PC.
- **`overbounce_prediction` is gone**, a display for speedrunners that came with Elite-Reinforce and has no licence of its own. It was off by default. `tools/getengine.sh` leaves the folder out.
- **`tools/make-data.sh`** makes the paks in one go, from the game's paks to what goes on the card: about 5 minutes on two cores of a PC. Compared with the paks of the test builds: the same 4,991 files and 3,825
  textures to the byte, and the same 4,560 sounds. Of those, 1,207 differ in their bytes, nearly all of them MP3 files, for which the decoder adds a little noise that depends on what it decoded before.

## 0.1.1: port kit v0.4.2, and why it stays on ESP-IDF v6.0.2

- **The volume at the start** is the launcher's (`tpk_audio_launcher_volume()`, read in `app_main()`: the engine's task has its stack in PSRAM). In 0.1.0 it was the kit's 100. The game stores no volume for the speaker, so there is no old value to sort out.
  The mix is loud enough for it. 67 s of a run by script on the PC (menu, `borg1`, `stasis2`; effects 0.8, music 0.25, the engine's own values): median -19.5 dBFS for a second, the loudest tenth from -12.4, 69 samples at the limit.
  The launcher at 70 is about 27 dB below the 100 of before. How that sounds has to be heard on the badge.
- **The stall detector** was empty in 0.1.0: `sdkconfigs/release` had switched `CONFIG_FREERTOS_USE_TRACE_FACILITY` off. It is on now, as in the test builds, which ran on the badge with it. After 60 s without a sign of life the app restarts, and that start goes to the launcher.
  The release has no log, so the cause is not written down anywhere.
- **A tap of a pad's button or a click**: nothing to change. `ef_pad_sample()` collects the pad's buttons every 10 ms in a task of its own, and `badge_hid_take_state()` gives every press and release of the mouse since the last look.
- **ESP-IDF v6.1.1 was tried and taken out again: too little internal RAM stays free.** The test build of d23adc1 played the whole script on the badge (2027-01-01: menu, `borg1`, saved and loaded, `stasis2`; no error, 0 late refreshes,
  12.5 and 16.2 pictures a second), but it had 48,775 bytes free at the least. Test builds with v6.0.2 had 78,843, 80,803 and 81,607 in the same missions. The limit for a move is 60 KB. A mouse and a pad were connected, one device more than in the older runs.
- **Where the 33 KB went** (81,607 to 48,775; the older build is 45f9a83, port kit v0.2.1, same settings). Free on the badge, from the two logs:

  | | v6.0.2 | v6.1.1 | less |
  |---|---|---|---|
  | "At start" | 188,415 | 175,479 | 12,936 |
  | "Before the engine" | 159,731 | 146,787 | 12,944 |
  | After 8 s, the four paks are open | 156,507 | 137,387 | 19,120 |
  | In the menu | 81,895 | 53,275 | 28,620 |
  | The least | 81,607 | 48,775 | 32,832 |

  - **FatFs, about 20 KB.** `ff_memalloc()` was `malloc()`, which is PSRAM here (`CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL=0`). In v6.1 it asks for DMA memory first, which is internal RAM (`fatfs/port/freertos/ffsystem.c:30-31`,
    `CONFIG_FATFS_ALLOC_PREFER_ALIGNED_WORK_BUFFERS`, on by itself), because this project sets `CONFIG_FATFS_ALLOC_PREFER_EXTRAM=n`. Each file open for reading takes 1,544 bytes: a sector of 512, a fast-seek table of 1,024, two heap heads.
    The four paks are 6,176 bytes, to the byte what is missing after 8 s. The game keeps 9 such files open in the menu and 10 in a mission (counted on the PC): 15,440 bytes. The tables of the mounted card are about 4,900 more (worked out).
  - **Code and data, 2,080 bytes** (from the two ELF files): v6.1.1 1,344, port kit v0.2.1 to v0.4.2 736. Task stacks have the same sizes, and the trace facility was on in both test builds.
  - **Not explained: about 6,000 bytes at the start and 1,800 up to the menu.** The second pad or mouse may be in the 1,800. The last 2,800 of "the least" are short: probably files that are opened while a mission loads. Both are guesses.
  - **For the next try:** `CONFIG_FATFS_ALLOC_PREFER_EXTRAM=y` asks for PSRAM, where these buffers are with v6.0.2 too. Worked out, about 69 KB would stay free. Not tried. With v6.0.2 it changes nothing.

  | Release build | 0.1.0 | 0.1.1, v6.0.2 | tried: v6.1.1 |
  |---|---|---|---|
  | `eliteforce.bin`, bytes | 1,279,408 | 1,282,880 | 1,296,864 |
  | `efgame.plg`, `efui.plg`, bytes | 650,368, 316,288 | the same | the same |
  | Internal RAM of the app's sections, bytes | not looked at | 286,016 | 287,056 |

- **`Sys_Mkdir()` is repaired all the same** (`port/ef_mkdir.c`): the first test build with v6.1.1 stopped on the badge with `FS_CreatePath: failed to create path "/sd"`, because `mkdir("/sd")` gives EINVAL there and not EEXIST. It asks `stat()` now.
  The PC build uses the same function, with a `mkdir()` that answers as the card does (`host/card.c`): it stopped with the same message before the repair and ran the whole script after it. On the badge the repair works with v6.1.1.
- **Run on the PC by script** (67 s; the badge's pools, the files of the badge's card, the game code of 0.1.0): main menu and "Configure" by a made-up pad, `borg1` with a saved game made and loaded, `stasis2`. The load brought back the ammunition and the time. The player stood at a wall, so the place was the same before the load already, and this run says nothing about that.
- **The module files** of the release build went through `tools/modules/run.sh`: both load, and the second load is the same as the first.
- **On the badge with v6.0.2, 2027-01-01, by script** (test build of 69b4414, `autorun.txt`, a mouse and a gamepad connected as in the run with v6.1.1): menu, `borg1` (median 12.7 pictures a second, slowest tenth 9.9), a saved game made
  and loaded in 9,694 ms, `stasis2` (16.2 and 9.6), "all maps seen", 0 late refreshes of 6,361, volume 97 from the launcher, no `crash.txt`. Least free internal RAM 80,971 bytes, so neither the port kit nor the second USB device
  explains the loss with v6.1.1. Time in the "load:" lines 24.6 s, 8.8 of them the card (v6.1.1: 24.9 and 8.9). The release build: main menu at 25 pictures a second.

## Lessons for the skill

- **From ESP-IDF v6.1 on, `mkdir("/sd")` fails with EINVAL, not EEXIST, and an engine that makes each folder of a path stops at its start.** FatFs R0.15 (v6.0.2, `ff.c:5117`) gave FR_EXIST for the root of a volume, R0.16
  (v6.1.1, `ff.c:5237-5238`) gives FR_INVALID_NAME, which `vfs_fat.c:346` turns into EINVAL. Quake's `FS_CreatePath()` begins with "/sd". After any failed `mkdir()` ask `stat()`: it knows "/sd" as a folder (`vfs_fat_stat()`).
  C++'s `create_directories()` asks for the state first and is not touched. Let the PC build's `mkdir()` answer EINVAL for the first folder of a path (`-Wl,--wrap=mkdir`, `host/card.c`), or the PC cannot show this. Badge: both seen.
- **From ESP-IDF v6.1 on, each open file can cost internal RAM.** With `CONFIG_FATFS_ALLOC_PREFER_EXTRAM=n` its sector buffer and fast-seek table move from PSRAM to internal RAM (`ff_memalloc()`): 1,544 bytes a file with a table of 256 entries,
  15 KB for an engine that keeps 10 files open. Set it to `y` with the move. Before a move, count the open files on the PC (`/proc/<pid>/fd`). Badge: the loss yes (the four paks fit to the byte), the setting not tried.
- **A test that leaves work out needs a switch that leaves it in.** Drawing each picture with and without the culling, in the same run, found the fault in 445 pictures. Two runs compared would not have shown it: half of the pictures
  of the same program differ from run to run. Source: `SGL_CHECK` in `components/softgl/raster.c`. Badge: no, PC only.
- **`cp -r` of a build folder makes its objects newer than your last edit**, and nothing is built again. Use `cp -a`, and look for a string of the new code in the result.
- **Say on the screen how a scene is skipped, in its first seconds.** The key worked from the second build on and was in the guide, and the player still sat through 100 seconds. Read the names of the keys from the bindings. For a button
  that also fires, ask for a second press. Badge: no, PC only.
- **On the card, opening a large file costs, not only reading it.** With fast seek on, FatFS walks the file's whole chain at each `fopen()`: about 20 ms for paks of 45 to 560 MB. No timer around reads shows it.
  Count the openings with `strace` on the PC, and keep a handle. Source: `FS_KeepHandle()` in `patches/engine.patch`. Badge: the cost yes, the repair no.
- **Give a test enemy the campaign's orders.** An enemy put down by a console command may have none, and then "no difference" only says that it stood still. Run its script from the campaign, send the crew away, stand in front of it.
- **Check the engine's fixed tables against all of the data.** One script over all skins found the one with 54 surfaces for a table of 32. The engine only printed a warning.
- **Depth first is no gain by itself in a software renderer.** With 2 to 3 layers of walls it cost as much as it saved, because hidden pixels already end at the depth test. Badge: no, simulator only.

- **When a picture takes longer than two game ticks, run one long tick.** In Elite Force a tick was a quarter of the cache lines of a picture. Let the player still move in short steps, and compare
  fights with both settings by numbers (health over time, many runs), from several places: from one place a rounding error looked like a fault of the long tick. Source: `G_HalfTick()` in
  `raven/game.patch`, `sp_longticks` in `patches/bridge.patch`. Badge: yes, with the other changes of that build 5 to 8% more in the median in three of four missions.
- **Walk every exit of every level by its own trigger.** Read the triggers from the map files, fire each from a fresh start, compare the player before and after. Two minutes on a PC for 168
  changes, and it found a crash and three dead ends that loading the maps by name had not. Badge: no, PC only.
- **A fixed pool sized for the worst level costs every level.** Make it as large as a common one and let it go on in pieces of the heap. Badge: yes, lowest free PSRAM 1.30 to 2.09 MB.
- **Look for failed files after each build.** A script that links whatever objects are there gives the old program without a word. End it with a search for errors.
- **A test must show that it tests.** The first comparison of fights gave 400 points of health in every row: the command to place an enemy was not known, then its script was not in the cut data. Look
  at one picture before the numbers.

- **Count the files that are not there.** Failed `fopen()` calls are in no timer for reading, and a PC hides them. A preloaded library that prints each one showed 1,694 for one mission. List the
  folders beside the paks once, and look no further. Measured on the badge: 0.31 to 0.44 s less for each load. Source: `FS_FolderIsThere()` in `patches/engine.patch`. Badge: yes.
- **A cause that fits is not yet the cause: time it.** The unexplained part of a load was 250 times slower on the badge than on the PC, other parts 90 times, and I took the failed openings for all
  of it. They were a quarter. Put a timer around a suspect in the same build that repairs it.
- **Load every mission in one session.** Each one alone was right; one after the other showed a full table and a write past a block. A guard of 16 bytes behind each block of the heap, looked at when it
  is freed, names the block (`host/stats.c`). Badge: no, PC only.
- **Shadows and marks are cut out of the map again in every picture (id Tech 3).** Keep the result while its place stays the same, and skip figures out of view. Source: `tr_marks.c`. Badge: no.

- **A budget in milliseconds from the PC can mean "one step a picture" on the badge.** Skipping, catching up, streaming: if one step takes longer than the budget, the work never gets ahead.
  Try it on the PC with a budget of 0. Source: `SP_SKIP_BUDGET_MS` in `patches/bridge.patch`. Badge: the fault yes, the repair no.
- **Rebuild every instrumented copy after a change of the data's format.** An old counting build read a new pak and looked like a fault of the port.
- **Choose functions for PSRAM by "runs in most pictures" too, not only by time.** A profile of the PC misses code that runs once a picture, and on the badge that comes from flash each time.
  Source: `tools/calls.sh`, `tools/add-functions.py`. Badge: no, PC only.

- **Put textures and sounds on the card as they lie in memory.** The PC build has the same drawing code and the same structures in 32 bits, so it can write them out after a load.
  Start of `forge5` on the PC: 1.7 s before, 0.4 s after, and the block of 3 to 7 MB for unpacking a long sound is gone. Sounds are read when they first play; at the mission's start only their
  length is needed. Source: `client/snd_mem.c`, `renderergl1/tr_image.c`, `tools/pack.py`. Badge: no, PC only.

- **Skeletal poses can stay on the card (id Tech 3, MDR models).** Poses were 95% of the model memory of Elite Force, 8 to 38 MB a mission. The bones stay in their packed form
  (24 bytes each) in a file; memory holds pages of 8 KB, the ones used longest ago go, and a ring of 4 unpacked frames serves the calls for one picture. With a cache of 1 MB,
  6000 pictures of `borg1` read 121 pages, 49 at most in one picture. The runs since then used 0.5 MB.
  Only the frames that are drawn now are ever needed. Source: `renderergl1/tr_pose.c` in `patches/engine.patch`, in place of the frames in `R_LoadMDR()`. Badge: no, PC only.
- **Halved textures in 4 bits cost as much memory as quartered ones in 16 bits, and look like halved ones.** Blocks like BC1, also for textures with alpha; the
  drawing loops stay as they are, because whole levels are unpacked into a store of 0.64 MB. One picture used at most 0.36 MB of it. Round the colours down as the 16-bit
  textures do: rounded to nearest, near black became grey in every pass that adds light. Place each copy at a multiple of its size and keep small copies in one part, or a store that is
  half empty has no room for a large one. Source: `components/softgl/pack4.c`, `sgl_level()` in `softgl.c`. Badge: no, PC only.
- **Put only the corners of triangles that show into the lists.** The lists of tanmatsu-quake3's softgl take every corner of a batch. Here that dropped heads
  of the crew, without a word on the screen. Leave out triangles that look away, or that lie between two rows or columns of pixels, before their corners are copied. In `dn6` 5800 triangles became 3400, and
  the picture did not change by a pixel (checked in `stasis1`). Look at the counter of dropped triangles, not only at the picture. Source: `draw()` in `softgl.c`. Badge: no, PC only.
- **Count everything together, with its highest moment.** A sum of tables with an allowance for each was 1 to 2 MB off, and it hid a leak of 1.4 MB with every change of mission.
  Count hunk, zone and heap in one number, and run save, load and change of mission before a table is believed. Source: `need()` in `host/stats.c`.
- **"Free at the start" of another app is not the budget.** It is what that app left after its own static tables and panel buffers. A bare app has 33.5 MB.
- **A module that only the menu needs can go out of memory in play.** 1.4 MB here; it came back in 1 to 4 ms on the PC. Badge: no.
- **Read the badge's log for what a setting did, not only the setting.** `num_fbs = 1` was in the budget as 0.77 MB saved for seven builds, while the log said at each start that a scratch buffer of the same size was made. Count the free memory before and after
  each cut on the badge. Source: port kit v0.2.1, `tpk_display.c`. Badge: the fault yes, the repair only with the kit's example.
- **A plugin of someone else's code gets names of the C library only.** `--just-symbols=<app>` offers every name of the app, and a call into the engine then links without a word. Give the module's link a list made
  from what it needs, look up each name's archive in the app's map, and stop at one that is no library. It also ends clashes when app and module have functions of the same name (id Tech 3: `q_math`, `Com_Printf`).
  Source: `components/modules/link_module.py`. Badge: no, simulator only.
- **Run a plugin beside the app's own ELF in a simulator before the badge.** The app's C library, the chip's ROM file and the plugin at their real addresses, with only `malloc()` made by hand: 200 lines on top of `rvsim.c`.
  Source: `tools/modules/harness.c`. Badge: no.
