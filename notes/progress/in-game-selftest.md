# In-game self-test (Autotest build mode)

2026-12-15. `pwsh tests/ingame/run.ps1` starts the game and tests the local F11 preview lifecycle without a person. Usage and exit codes: [dev-context](../dev-context/README.md#automatic-run).

## What it does

- Build modes (`tools/build.ps1 -Mode`): Release (players, no F10/F11), Dev (adds F10 models and F11 preview keys), Autotest (adds `src/selftest/selftest.cpp`, runs once per game start, writes `trcoop-selftest.txt`).
- Runner: builds Autotest, ends a running `TombRaider.exe`, installs the DLL, starts the game through `steam://rungameid/203160`, sends Enter to the launcher window as a message, without taking the focus. With `-Foreground` it uses `SendInput` (scancode, only while the game window is in front).
- DLL: at the main menu it calls the menu's select handler (`UiMenuStateMainMenu::OnUiSelect`, vtable slot 1) with Continue, then the save list's handler (`UiMenuStateSelectSaveSlot::OnUiSelect`) with the entry of the least complete save (`SAVE_GetProgressDataForSlot(slot).m_percentComplete`; list index = slot - 1 + last-camp entries). Layouts and RVAs fit Steam build 9573671; an unexpected vtable or handler gives `RESULT SKIP`.
- Steps (pure logic in `src/selftest/selftest_steps.h`, covered by `tests/selftest_test.cpp`): preview on (visible 1, animated 1 and the draw counter in `ApplyBones` advancing), hold 4 s with the draw counter advancing, models off, models on, preview off, spawned == removed.
- After the model steps it runs the shared-world steps (pure list in `src/selftest/shared_steps.h`, engine side in `src/selftest/sharedtest.cpp`). A simulated friend inside the process (`src/selftest/simpeer.cpp`) is connected through the mod's own packets, first as the deciding game, then as the following one. Steps: enemy pairing, movement, damage both ways, death, creation, removal, the reverse role, a held scene with its fence, a released scene, watching, an item, disconnect. Results: [shared-world.md](shared-world.md). Scene and item steps are skipped, with a note in the result, when the level has no scene or the save has every known item.
- The game runs **behind the other windows**: the Autotest DLL answers the game's question for the front window itself, opens the window at the bottom and leaves the cursor alone (`src/selftest/background.cpp`). Music, effects and speech are set to 0 while it runs; the volume in the profile is not touched. Steam's own start dialog still takes the focus for a moment. `-Foreground` gives the old behaviour.
- Pictures: the DLL saves the drawn frame every 2 s (`src/selftest/shots.cpp`), named by time. In a scene it saves every 60th frame of the scene and names it by that frame, so two plays of a scene give pictures of the same moments. `run.ps1` puts them as JPEG into `local-tmp/runs/<time>/shots/`. Let an agent look at them; no number shows a missing wall.
- `-Set basic` (default) runs the steps above, `-Set moves` turning, walls from many sides and interruptions, `-Set scene` only the scene `-Scene N` of the level `-Level <name>` (about 90 s). `-Seed N` repeats the random choices. The random part stays within about 200 units of its start, because Lara once walked off a cliff there. Every fixed step starts by putting her back where the save left her when she is more than 100 units away; the log says so (`stage: put back`).
- `-Script FILE` plays a script instead of a set: walking, jumping, aiming and shooting, up to three simulated friends, scenes, saving and dying, with checks. Commands and examples: [tests/ingame/scripts](../../tests/ingame/scripts/README.md). The language is pure (`src/selftest/script.cpp`, tested by `tests/script_test.cpp`); `scripted.cpp` carries the commands out, `hands.cpp` is Lara's controls and the camera, `stage.cpp` what scripts and sets share.
- `run.ps1 -Slot N` continues from save slot N instead of the least complete one.
- Saves. Slot 1 is the player's own: `run.ps1` compares it with the copy in `local-tmp/backups/slot1-keep/` after every run, and before the next one when a run was killed, and puts it back when it differs. When it was written outside the time of a run, the player has played: the next run stops until the copy is renewed by hand. `lastcamp.dat` and `profile.dat` are only backed up. Slot 2 is the test slot: before every run it is set to the copy in `local-tmp/backups/slot2-start/`, because levels save on their own when they begin. Without a copy nothing is compared. `-CopySlot1` puts the copy of slot 1 into slot 2 for one run and the copy of slot 2 back afterwards (after a killed run, before the next one), so a script can use what the player owns (the bow) without loading slot 1. `-GoOn` leaves slot 2 as the last run left it, for scripts that check what a save holds after the game was ended. A free slot does not work: the game lists only saves Steam knows, and a `save3.dat` put there by hand is not among them (run `20261225-121538`). `remotecache.vdf` is not put back: Steam found the restored `save2.dat` different from its list, uploaded it and kept it (`cloud_log.txt`, change numbers 14 and 15).
- The end of `run.ps1` puts things back first (it ends its own game, waiting up to 3 minutes, then the player's save, slot 2, the DLL) and copies the log, pictures and bones afterwards. Each step runs whatever the others did; a failed one is named and gives exit code 2. When the game cannot be ended, the Autotest DLL stays installed and the message says so.
- Scenes of other levels: a script goes there with `level NAME`. `-Level NAME` only names the save's level. A scene number the level does not have fails the run.
- Level pieces (`src/selftest/scenery.cpp`): `run.ps1` writes `trcoop-selftest-pieces.txt`, one line per scene of the levels in the run (`scene_layers.py LEVEL --level --mask`). The simulated friend sends these pieces, the test switches them on before it asks for a scene itself, as a level's script does, and every tick of a scene is compared with them. For a scene whose actors stand in no switchable piece (all of `ac_forest` but the first) the files do not tell; there the own pieces count as right. In a scene without Lara a watcher keeps the own pieces, and an acting player has both. When no state of the level has the pieces of all actors on, the missing ones are added to the best state: one that shows the actors of the scenes this one shares an actor with, then the one that needs the fewest changes. What a script of the level switches meanwhile is heard at its script node (`fn::RunPiece`) and expected from then on. A scene the level's own script starts is not compared.
- Scenes as in the story (`src/selftest/story.cpp`, `witness.cpp`, `track.h`): `story LEVEL N` begins the level at the checkpoint the scene belongs to and fires the events that lead to it in the level's own script, both read from the game's files by `tools/scene_story.py`. Every tick the pieces of all loaded units are compared with what the state and the scripts gave. Meanwhile everything the mod tells a friend is recorded with what is on screen. `watch` then begins the level at another checkpoint, where the simulated friend plays the record back, and compares every frame, and Lara's own looks afterwards. Colour, blur, light and effects are not compared. What a clean start does not give her but the scene puts in her hands is given to her and named in the log. The level itself is compared too (`src/selftest/things.cpp`): every placed object of the loaded units, drawn or not and where, and every group of ground. What swims, flies or swings is compared only while it stands still in both games; people are left out.
- A scene may last its own length (30 frames a second) and 30 s more. The bone check takes up to 32 actors; a pose in memory belongs to the frame drawn before, which the recording names (`before` rows); parts that the scene's file shrinks to nothing are compared by size only, and what hangs on them by distance and by the turn against the nearest visible part above (`turn not compared` where there is none). Bones that are off, a missing actor, or a scene with actors that could not be compared give exit code 1 and a line `BONES FAIL` in the run's result.
- When the game crashes the Autotest DLL first writes the registers, the memory they point to and the loaded objects into the log (`crash:` lines, `src/selftest/crash.cpp`); the game's own dump lies in the run's folder as `*.dmp`. With `hold-libraries` in a script the test also compares the loader's counts of materials and shader libraries (`refs:` lines, `src/selftest/shared_refs.cpp`).
- `watch` waits for the friend's scene until 60 s after its length, and until 60 s after the last scene the level played by itself. While she is in a struggle meanwhile, the test rocks left and right, as the game asks its player to.
- What the comparison covers and what it only lists stands at the head of [cutscene-story-tests.md](cutscene-story-tests.md). What hangs on somebody is also compared by how far its joints are bent, up to 15 units of difference let pass. A message that tells of frame 0 after the scene has run is a fault of the acting side, found while the scene is recorded.
- Two scenes of the demo versions (49:5, 57:3) end in the main menu, where no level goes on. A script whose game has been there for 30 s fails at once instead of waiting out its steps.
- A pass shows the lifecycle runs without a crash, the puppet is drawn and every created actor is removed. It does not show the model looks right.

## Findings (spike, this machine)

- The launcher ("Играть" window) is part of `TombRaider.exe`; the DLL ticks only after Enter there. This was why an earlier launch never reached `tick: first`.
- Menu keys are unreliable: a held-input block (0.3 s after a selection change) drops presses, the menu wraps, and it starts on an unknown item. The runner therefore sends no menu keys.
- A lone Alt tap (first focus helper) opens the launcher's system menu; the helper now taps F24.
- Continue opens a save list when saves exist ("From last camp", slot 1 at 40%, slot 2 at 4%). The DLL picked slot 2 (4.2%).
- The game parks its window off-screen (32767,32767) after losing focus to another window; the runner then aborts at the foreground check.

## Runs

| Run | Result |
|---|---|
| `run.ps1`, build 20261215-1235 | exit 0: all six steps pass, draw counter +280 over 4000 ms, spawned 2 removed 2; about 40 s from launch |
| `kExpectedAnimated` mutated to 2, build 20261215-1236 | exit 1, `FAIL preview-on` after the 20 s limit |
| game gone before the test started (earlier build, 12:33) | exit 2, result stayed `RUNNING` |

Level changes, 2026-12-24, build 20261224-1347, slot 2 (`mountain_climb`):

| Run | Result |
|---|---|
| `20261224-134858`, `other-level.txt` | pass: `ac_forest`, 10 s, scene 2:1 to its end, then `ww2sos_04`, 10 s; about 5 s per level change |
| `20261224-135112`, `ww2sos_04` and its scene 57:2 | pass: 47 s to the end, 0 bones off, own pieces back |
| `20261224-135326`, `scene-leaves.txt` | pass: scene 49:5 ends in the main menu |
| `20261224-135522`, the same without `may-leave` | fails as it must: `the level was left` |
| `20261224-135718`, `-Set scene -Scene 7` in a level with 6 | fails as it must: `the level has no such scene` |

The first two runs each saved slot 2; slot 1 had the same hash after each, also after Steam had synced. The first call tried, `0x33FA70` with `levelDone` 4, worked, so the other two were not tried.

Events that leave the players free, 2026-12-24, slot 2:

| Run | Result |
|---|---|
| `20261224-230510`, `walkable-event.txt` | pass |
| `20261224-231123`, the same with a build in which no scene counts as open | fails as it must: `loose is 0.0, wanted = 1.0` |
| `20261224-230812`, `walkable-event-acting.txt` | pass |
| `20261224-225127`, `camera-event.txt` | pass: 57:1 has no Lara but a camera, and the friend keeps watching |
| `20261224-222425`, `scene-unknown.txt` | pass: own controls back after 14 s while the friend's scene goes on |
| `20261224-225350`, `friend-asks.txt`; `20261224-225810`, `scene-looks.txt` | pass |
| `20261224-230111`, `ask-interrupted.txt` | failed: the test took a friend's open event for no scene at all and switched on the pieces of its own. Fixed in the test |
| `20261224-232234`, `ask-interrupted.txt`; `20261224-231416`, `-Set basic`; `20261224-232619`, `-Set moves` | pass |

`camera-event`, `scene-unknown`, `friend-asks` and `scene-looks` ran before the final changes to the rules in `scene.cpp`, which the unit tests cover.

Strict scene checks, 2026-12-24, slot 2, builds 20261224-1504 to 1524:

| Run | Result |
|---|---|
| `20261224-151732`, scene 49:0 asked for without its pieces (test code changed for this run) | fails as it must: `the scene stands among the wrong level pieces` |
| `20261224-152257`, `friend-asks.txt` | pass: four scenes, 27614 bones, 0 off; a silent friend's scene lets go after 3 s |
| `20261224-152625`, `scene-unknown.txt` | pass: the start is given up after 10 s. The own controls came back only when the friend ended its scene |
| `20261224-154625`, `both-ask.txt` | pass; actor 10832 was missing as scene 49:2 began, see below |
| `20261224-154907`, `ask-interrupted.txt` | pass |
| `20261224-154404`, `-Set basic`; `20261224-152818`, `-Set moves`; `20261224-155341`, `-Set scene -Scene 0` | pass |

Actor 10832 of scene 49:2, a rope, stands in level piece 32. In these runs it hung still for the whole scene, and a player could meet that too: hold 49:2, then watch the friend's 49:3. For the friend's scene the mod switches piece 32 off. The rope then stays, flagged for removal with a delay (flags `0x2001`; what sets the delay is not known). When 49:2 takes control, the engine's `0x2f0e60` flips the delay instead of setting it, the old rope goes, the piece makes a new one, and the scene does not know it. The mod now lets such leftovers go before a scene starts (`LeftoversGone` in `scene_models.cpp`). Without that the rope is lost at frame 1 (run `20261224-164528`), with it its 23 bones follow the file to the end (`20261224-165149`).

How the actors of a scene look, protocol 7, 2026-12-24, slot 2, build 20261224-1814:

| Run | Result |
|---|---|
| `20261224-181519`, `scene-looks.txt` | pass: the man of 49:2 has the wounded head from the first picture that shows him, follows two changes in the middle of the scene, keeps the look when the friend falls silent and has his own again at the end; another mesh is skipped |
| `20261224-182005`, `own-places.txt` | pass: the man of 49:3 has 67 joints off, keeps his own places and has a normal face; 2840 bones, 0 off |
| `20261224-180832`, `own-places-own-script.txt` (build 20261224-1805) | pass: the same when this game's own script starts the scene; the friend is told how the actors look |
| `20261224-182222`, `friend-asks.txt` | pass: 49:1, 49:2, 49:4, 49:3; 27614 bones, 0 off |
| `20261224-182714`, `both-ask.txt` | pass, the rope of 49:2 included |
| `20261224-183057`, `scene-leaves.txt`; `20261224-183344`, `-Set scene -Scene 0` | pass: 49:5 and 49:0 as before |
| `20261224-183604`, `many-actors.txt` | pass: 33:11 with its 18 actors. The bones check first reported four bones turned wrong: it did not allow for the blend of two frames in a fast turn, and does now; 22608 bones, 0 off |
| `20261224-181101`, `own-places.txt` with the rule taken out | fails as it must: `an actor has the joints of another man`, 67 bones off |
| `20261224-181806`, `scene-looks.txt` with the looks not applied | fails as it must: `lent-looks` stays 0 |

Scene 49:2 stood still at frame 626 once, until the time limit (run `20261224-164847`, an older build). It did not come back in 25 runs of that scene before it or in the later ones, and the cause is not known. The Autotest build now logs `the scene STANDS STILL` with the state of the stream when a frame lasts 5 s; that line has not been seen yet.

Climbing and the bow, 2026-12-25, build 20261225-1208 unless named:

| Run | Result |
|---|---|
| `20261225-123258`, `climb.txt` (slot 2) | pass: a running jump catches the eave of the pagoda, then up, sideways 88 units to the right and 128 to the left, up by the jump button, and a drop of 262 units. `busy` is 1 and no friend is solid while she hangs, both change back when she stands |
| `climb.txt` with one thing broken | fails as it must: `busy` never set (`20261225-123608`), no direction for ledges in `hands::Walk` (`20261225-123902`: she climbs up instead of moving sideways), friends solid while she hangs (`20261225-124204`) |
| `20261225-124457`, `bow.txt` with the hits not told to the friend | fails as it must: `friend-hits` stays 0 |
| `20261225-125123`, `climb.txt` with `ledges 1500` (build 20261225-1247) | pass, 60 parts listed |
| `20261225-130652`, `bow.txt` with `-CopySlot1` (build 20261225-1247) | pass: lowering a drawn bow takes no arrow, five shots take five, the enemy dies and the friend's game hears of the hits and the death. Slots 1 and 2 have the same hashes as before |
| `20261225-125433`, `friend-moves.txt`; `20261225-130019`, `-Set moves` (build 20261225-1247) | pass with the changed `hands::Walk`. The first `-Set moves` (`20261225-125805`) failed at `npc-behind`: the enemy ended 204 units off at the far end. The step gives Lara no walk input; it failed the same way once before (`20261224-005715`), cause not known |
Ledges to climb come from the engine's own list, written to the log by the command `ledges N`: 211 parts within 3000 units of the save in slot 2. Lara hangs 145 units below a ledge. A standing jump reaches none of those tried; a running jump, or a fall past the ledge while she faces it, does. After a catch she sometimes hangs by one hand first, and sometimes pulls herself up at once when the stick still pushed forward.

Faults of the test itself, 2026-12-26, slot 2 (entries of [cutscene-oddities.md](../dev-context/cutscene-oddities.md)):

| Run | Result |
|---|---|
| `20261226-100822`, 49:3, 2:4, 59:1, 32:0, 67:2 as the campaign plays them | the scenes pass with the pieces their level scripts switch (entry 14); the run ended on a limit of the test, since raised |
| `20261226-102044`, 17:1, 5:2, 48:0, 33:7, 63:0, 61:3 and three arrivals in 49:1 | pass: 55540 bones, 0 off (entries 1, 14, 36) |
| `20261226-120547`, 72:1, 53:0, 9:1 | the scenes pass; 34 bones off at frame 5, a wrong note of the frame drawn before, since corrected: the same recording has 0 off |
| `20261226-122201`, 37:1, 33:8, 3:0, 34:1 | pass: 28026 bones, 0 off (entry 14) |
| `20261226-103843`, 26:1; `20261226-110941`, 26:2 after the level's own chain | the friend's scenes play (entry 16); both runs ended later on faults of the campaign's script, since repaired |
| `20261226-123858`, `20261226-124430`, 32:0 | fail: `own-pieces is 0.0` after the scene, a fault of the mod (entry 56, open) |
| `20261226-104943`, 49:3 with the lent pieces not switched on; `20261226-105252` and `20261226-123543`, with one hidden after frame 100 | fail as they must: `the scene stands among the wrong level pieces` |
| `20261226-113412`, `20261226-123210`, `friend-next-level.txt`; `20261226-113747`, with the friend's old place told | pass; fails as it must: `x is -140.5` (entry 31) |
| `20261226-114123`, `costumes.txt` | pass |
| `costumes.txt` with one thing broken | fails as it must: any object taken for a costume (`20261226-105604`), a denied costume shown (`20261226-105914`), no regard for free room (`20261226-110227`), costumes never given back (`20261226-114513`: 13 more loaded). Free address space does not show the last one: -46 MB, and -38 MB without the fault |
| `20261226-114922`, `place 0 0` after the story has walked on from `ptboat_cine` | fails as it must: `Lara has walked on into another level` |

## Failures that chance can cause

`-Set moves -Scene 4` always fails at `cut-hold` (run `20261224-140338`): that step asks for scene 4, and a scene the friend has already played is not held. Leave `-Scene` out there.

The test's enemy is real and fights. Its fire can burn itself: in run `20261224-031724` it took two more hits during `npc-damage-out`, both games agreed on its health, and the step failed because it counted exactly one. The steps now allow more hits; what must not come back is a hit as large as the friend's own (100). In run `20261224-033029` it knocked Lara back three times into its own path, and `npc-drive` ended 1 unit over the limit; the step now has 25 s instead of 12. Look at `damage events` in the result and at the pictures before searching for a fault in the mod.

Lara stumbles a step or two on her own while she stands, up to 75 units. A friend placed at her start is then not where the script means it to be: use `place 0 0` before `friend-at 0 0`.

Seen once each, cause not found: the previewed model went away 0.7 s after it appeared and `hold` failed (`20261224-152732`, the next `-Set basic` passed); twelve shots at the enemy behind the bridge rail did no damage (`20261224-153609`, two later runs passed that step).

## Not verified

- Exit 1 when the game vanishes after a step was logged (the code path exists, not run).
- A stale result from another build id (the pre-run delete and the `RUNNING` marker were not tested against a planted file).
- Foreground abort inside `run.ps1` (the guard fired in manual probes).
- Putting back slot 1 itself: tried on made-up folders only, and with slot 2 in the game. Loading a save sets the profile's current slot, which can change what Continue loads afterwards.
- Checkpoint reload while connected is out of scope (see [README](README.md)).
