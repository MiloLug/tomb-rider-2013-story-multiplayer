# Open work on shared scenes

Written 2026-12-29, when the work was stopped after the scenes in the state of the story ([cutscene-story-tests.md](cutscene-story-tests.md)). Entry numbers are those of [cutscene-oddities.md](../dev-context/cutscene-oddities.md). "Likely" and "unknown" are not proven: check them before a repair.

How to work, learnt from the last task:

- One kind of fault per task, committed when it is proven. That task took in every new find, changed 67 files and added 41 without a commit, and one wrong rule made 15 good scenes fail.
- Repair against 2 or 3 short scenes of a cause, then prove it on other scenes of the same cause. No replay of the whole table.
- "Same" in the table means the same in what is compared. The second bell, the double vision and the rain were found by eye.

## Next: scenes start only together

Decided by the user on 2026-12-29, before everything below: a scene is not shown to a friend who is at another point of the story. It waits until everyone connected is close and their own level script asks for the same scene; then each game plays it from its own script, and every player's own story moves on. A friend in another level, in the menu, loading or dead is waited for as well. No key ends the wait; only hanging up (F8) does. A friend who has passed the scene is not waited for. A level is left only together, too. The plan is written and reviewed, nothing of it is built. Proof still needed first: which event of the friend's own level may be fired so that the script asks.

What this changes below: a friend at the same point has the right level pieces, rain, fire, light and things of the own story. The code that shows a scene to a friend and lends pieces, things and looks stays (decided by the user): it switches itself off when a game plays the scene from its own script, and serves the scenes that cannot wait (as a level opens, in a struggle or scripted move, right after another scene). So look at 3 and 5 again after it is built, and repair only what is still seen.

## Order after that

| # | Task | Players meet it | Size | After "only together" |
|---|---|---|---|---|
| 1 | List what the check does not compare | - | small | stays |
| 2 | Double vision | yes | small | the acting player's side stays |
| 3 | Fire, smoke, light, fog, rain | only in scenes that cannot wait | large | likely not worth it |
| 4 | Lara falls while a scene waits | open | small | matters more: more scenes wait, and longer |
| 5 | Enemies of another point of the story in a scene | likely | medium | the test's part stays; for players, look again |
| 6 | Camera and friends close together | yes | medium | stays; players will stand close more often |
| 7 | Unexplained oddities | mostly unknown | medium | stand-ins drop out, the rest stays |
| 8 | Review and documents | - | medium | stays |

The two-player test ([list](shared-world.md#two-player-test-list)) depends on none of these. No two real players have tried shared enemies, scenes and items yet.

## 1. What the check does not compare

List every kind of thing the game draws or changes in a scene, and mark each: compared, listed only, carried but not compared, not carried. Known gaps: colour and blur of the picture (carried, not compared), double vision and the camera's focus, everything of task 3. Then compare what is carried.

## 2. Double vision (49:2 firstblood2)

- Seen in run 20261229-002821: the scene played by the level's own script is doubled in nearly every picture from frame 60 to 1380. The friend's view is sharp up to frame 1080 at least.
- The game keeps strength and speed of the double vision, and the camera's focus, beside the colour and blur blocks. Camera triggers and a script function set them. `PictureEvent` carries none of them.
- Measured in run 20261229-004241 (62): in the struggle before the scene the strength climbs to 0.458, falls to 0.22 and rises to 0.8; nothing sets it afterwards until the next level opens. For the friend it is 0 throughout. The mod was not seen to set it.
- Unknown: whether the real story lowers it, for example by a step of the struggle that the test skips, or shows it that long.
- To do: settle that first, then carry the three values as the picture blocks are carried, and compare them.

## 3. Fire, smoke, light, fog and rain

- Seen in 2:1 bunker_peek (64), run 20261229-002821: for the friend it rains inside the shack, the torch does not burn, the room is dark and cold. In 49:0 and 63:0 the friend lacks the fires. All scenes: rows with `differs: fire/light` in the table.
- Unknown: why it rains under the roof, and whether the weather belongs to the checkpoint.
- Light: a unit has groups of lights. A group that belongs to a level piece is switched with it, so the lent pieces bring those already. Scripts switch the others and change brightness and range. Baked light has a colour factor per group.
- Fog: a flag, colour, near and far in the loaded unit, set by scripts. Fog that a scene's script lays over the picture is carried already.
- Fire, smoke and sparks: effects without a mesh, started by script nodes. The mod hears those that play on an actor during a scene, not those the level started before.
- Where a rule would join: lights and fog like the level pieces (`level_pieces.cpp`), effects like the ropes (`level_ropes.cpp`): hide what is too much, make what is missing, own things back afterwards, nothing in a save.

## 4. Lara falls while a scene waits (34:1 tombraider, shipendcinematic; entry 63)

- Seen in run 20261229-002821: the level opens with Lara in the air over the sea. The test starts the scene 8 s later, the mod then holds it 3 s for the friend. She falls about 20000 units; then the scene plays.
- A scene asked for in the first 0.5 s of play does not wait (entry 61).
- Unknown: how soon the real story starts this scene. If at once, only the test is wrong: it should fire a start that is due as the level opens without its own waits. If later, the mod must not hold a scene while she has no ground under her.

## 5. Enemies of another point of the story in a scene (67:1 himikostomb)

- Seen in run 20261229-010800: enemies stand in the tomb during the scene, played by the level's own script. The same scene right after 67:0 had 4 enemies, none shared; started for itself it had 14, all shared.
- Cause in the test (sure from the log): the simulated friend keeps its enemies when the test starts the level anew. It decides for the area, so the mod creates its enemies here, 5 s after arrival. To do: the friend's list starts empty with each level start. In 50 of the 133 rows of the table the mod created enemies before or during the played scene, 1 to 18 each; which of them belong there was not looked at (entry 65). So "right" in the table says nothing about enemies standing by.
- Players: likely. Enemies are shared by area, not by the point of the story. A friend who still fights in the same level can so put enemies into another player's scene. To do: decide what happens to shared enemies while a scene plays, for example hide them and keep them from acting until it ends.
- The picture of that play is also grey and too bright. Likely it is the look of the tutorial that had stopped the world (task 7).

## 6. Camera and friends close together

The missing actor (17, 19) and the level pieces taken away after a scene (56), once planned here, are settled.

- **Camera inside a friend's head** (49). The user decided: hide that friend's model, with hair and gear, while the camera is inside it; the friend stays solid. No flicker at the border. In scenes and in play. `src/features/models.cpp`.
- **Camera looks straight down before a scene.** Seen in run 20261229-002821 before the friend's view of 5:0 and 49:2, not of 2:1 and 66:0; the scene itself has the right camera. In 5:0 it came right after the test had moved Lara 11000 units. Likely the camera is not set anew after such a move. Players can meet it only where the mod moves Lara: when a friend is taken to a scene, and in the safety net after one (`coop::SceneNet`). Check both, then set the camera by one rule for every such move, the test's `place` and `watch` included.
- **Empty space far off before a scene** (37:0 tomb_entrance_, chasm_entrance, run 20261229-010800). In the 8 s before the friend's view, where the test had put Lara, a bare sky and flat mountains stand behind an open gate. The scene itself looks as in the acting player's game but for some haze. Before the acting player's scene Lara looks the other way, so nothing shows whether that game has the same gap. Likely a neighbouring part of the level is not loaded or not shown yet: the friend arrived with units 37 and 43, the acting player's game had 36, 37 and 44. To do: look the same way in both games. If only the friend's has the gap, players meet it where the mod moves Lara, as with the camera above.
- **Two Laras in one place.** Before 44:1 both hang from the same hook, one inside the other (run 20261228-200623). The simulated friend copies Lara's pose, which makes it exact in the test. Two real players would likely hang there too, as the level fixes the place. What the player should see is the user's choice.
- **Safety net without ground.** It puts Lara to the acting player up to 3 times. Where only the acting player has that ground, she falls on without dying.

## 7. Unexplained oddities

- Sure, cause unknown: 3 (49:2 stood still at frame 626, once in about 39 plays), 5 (`npc-behind` failed twice), 6 (side step blocked after two players collide, 1 of 3 runs), 9, 57 (twigs of a campfire).
- Sure, cause likely: the button prompt "push the enemy" stays on the screen through the friend's view of 67:0 (ma_run_out, run 20261229-010800); the acting player's game has none there. The tutorial for pushing opened when the test put Lara next to an enemy, before the scene. It stops the world until its key is pressed. The test only lets the world go on after 2 s (`EndPauseWorld`), and the prompt remains. Players can meet it when a scene is shown to a friend whose own tutorial or prompt is open. The same prompt stands in 67:1 in that run, played by the level's own script 17 s later. To do: the game's own way to hide prompts for a scene, applied when the mod starts one, and the prompt back afterwards if it still holds; in the test, end the tutorial by its key.
- Sure, cause unknown: 49:1 mountainclimb_chaos, the rope on Lara's tied hands hangs in another pose for the friend (66). The mod stops telling a pose after 40 changes, but telling it ten times a second did not remove the difference (runs 20261229-005020 and 20261229-022647); that repair was taken out.
- `pad-strength is 0.0` in five older runs of 48:0 (4): later builds passed, never explained.
- Unsure, from pictures: 7, 13, 20, 27, 28, 41 to 45, 47, 48, 50 to 54. Look again first: many go away in the state of the story, and those that the played scene shows too are the game's own.
- From the code only, never run: nothing lent reaches a save for blood per bone, another mesh and effects; a real script of the level takes over from the mod; rumble ends at a level change; an actor with more than 64 emitters.
- Stand-ins never played: axe, torch, machine gun, shotgun, pistol, and 2:3 with the bow to its end.
- Scenes 44:0 and 44:1 are not judged: the friend's Lara hangs in a move that waits for keys. Idea of the user, not planned: her Lara follows the acting player's keys there, and a scene waits until both are close and at the same point of the story, so that it counts in both games.

## 8. Review and documents

- Six scenes were not replayed since a repair: 2:2, 2:4, 2:5, 37:1, 74:4, 9:1. The same repairs are proven on others.
- A save made during a scene while a level thing sits on an actor in the lent way may keep that. Not run.
- More than 96 things hanging on actors in one scene would show wrong; the most seen is 47 (59:0).
- Review the whole change since `238db51`, with `aad533c` and `238db51` themselves.
- `scene-row.txt` may fail by chance: the mod takes back a piece that the friend's own script switched after 500 ms (`kHeedMs`), and the test calls it wrong after 500 ms too (`kSwitchMs` in `src/selftest/scenery.cpp`). In run 20261229-024621 20 ms were left. Give the test a clearly longer limit.
- The test also keeps its goal fixed for scenes without Lara, where a piece switched by the own script is right. It can fail wrongly there, not pass wrongly (`src/selftest/scenery.cpp`). Not run.
- `npc-damage-out` accepts a hit counted twice when the enemy burns.
- The shot counter is read during a level change from memory being freed: false shots for 0.3 s.
- `run.ps1` takes the first game process after its start for its own, and removes its marker when the game does not appear within 60 s, so a game or save of the player can be mistaken for the test's.
- On an unknown build the log says only "shot detection off", although everything that touches the engine is off.
- A game that ends between its own save and the corrected one keeps lent things in that save.
- A tutorial prompt or the map screen may turn a free friend into a watcher. Not tried.
- 30 MB of address space per gear load is a guess, and a load that failed is not tried again in the session.
- Not run: the game without the mod on a save with experience marks (the user tests that), 52:0 and 59:2 with their experience, the story's own way out of `mountain_climb`.

## On this machine

The graphics settings were lowered for the tests, and Windows starts the game on the Intel graphics. To undo, with no game running: `reg import local-tmp/backups/graphics-settings/tombraider-graphics.reg`, and remove the value named after `TombRaider.exe` from `HKCU:\Software\Microsoft\DirectX\UserGpuPreferences`.
