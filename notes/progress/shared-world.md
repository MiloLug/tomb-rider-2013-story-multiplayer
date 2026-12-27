# Shared enemies, scenes and story items

Status 2026-12-25: written, tested on one computer with a simulated friend. Protocol 14. **No two-player test has run**, so every statement about two real games agreeing is unverified. How it works: [architecture](../dev-context/architecture.md#shared-world).

## Rules the user set

- One game decides the enemies of an area; damage and deaths count for everyone; each player loots every body once.
- The first player to reach a scene acts, the others watch their own copy, and their buttons do nothing. If the actor dies, all restart.
- Every cutscene is watched by everyone. Only an event during which the acting player can walk leaves the others free, and it always does.
- A scene waits, without a key or time limit, only while a friend can come. Lara is only kept from passing the spot.
- Players must be within about 1.7 m of each other, 170 game units: four solid players do not fit into less.
- Friends are solid while walking, always. They are passable only while they overlap, in cutscenes, after a respawn, and in climbs and struggles. Shots pass through friends.
- Shared: story weapons, tools and abilities. Everything else is separate.
- Each Lara has her own costume, picked at a camp and as worn as in that player's game. A costume this player does not own is shown as the standard one. In cutscenes everyone sees their own; in one the mod starts itself, as torn, dirty and bloody as the acting player's.
- With three or four players the first acts and the rest watch; the lowest Steam ID wins a tie; every pair must be connected.

## Experiments (one computer, save slot 2 unless stated)

| Question | Result | Run |
|---|---|---|
| Move a live NPC while its AI runs | Engine position sync (`0x3ae370`, type 8): mean error 69 units, worst 324. Instance position setter (`0x2f96c0`): mean 1.3, worst 4.2. Lara was hurt during both; which of the three loaded enemies hurt her was not recorded | `20261223-201705` |
| Create a missing NPC | Object 300 (human) and 146 appear within a frame when loaded; 146 loaded in 125 ms. A human is two instances: a holder and an NPC section. Killing the copies and looting them is unverified | `20261223-201131` |
| Hook the scene start | The type init slot fires after the DLL loads and the script table then holds the mod's function. A request made by a real level script was not seen yet | `20261223-201131` |
| Hold and release a scene | Lara walked 563 units while the start was held for 2.5 s. After release scene 3 of unit 49 ran 13.3 s and control came back | `20261223-202438` |
| Injected actions while the player's own input is off | Movement works. Struggles and script prompts are untested | `20261223-200945` |
| Stand close to the puppet | Least distance 1 unit: the puppet does not block, measured while the models were passable | `20261223-201705` |
| Give a story item | Object 68 (type 0) was owned 79 ms after `LoadItem`, whose return value was false. A second call is untested | `20261223-202438` |

A scene starts only when its actors are loaded: the test had to activate their stream layers.

Run `20261223-202438` ended in a crash 30 s into a forced scene 2, in the renderer (`0x22d32e`, null buffer), with no mod code on the stack. Windows logged a PCI Express hardware error two seconds earlier and the user reported that the GPU dropped. Run `20261223-202957` repeated the scene and passed the frame of the crash (831) up to about frame 1290 of 1389, where the test's time limit ended it.

### Scenes started without the player's own script

A watcher whose own script does not ask for the scene within 3 s gets it started by the mod. Such a scene plays at another point of the story, and these things were wrong, most of them seen in 49:0 (`archer_intro`, the scavengers find Lara):

| Fault | Cause | Now |
|---|---|---|
| A body and an arrow were missing | The save held a later state of them, so the scene left them out | Created for the scene only and kept out of the save |
| No crates behind Lara, no grass, no wreckage | The level's pieces for that part of the story were off | The acting player's game sends which pieces are on, the watcher shows the same ones and gets the own ones back when the scene is over. A save made meanwhile gets the own ones too |
| Lara hung in the air for up to 0.9 s before the scene | Her own pieces went off while the friend's were still loading | Pieces are added first, the others go off when the scene is ready to start; the same on the way back |
| In 49:4 Lara lost her ground for the whole scene | She is not in that scene and stays where she is | Pieces are borrowed only for scenes with Lara |
| Lara once stood 122 lower after the scene | The game puts her back and looks for ground; the bridge was one of her own pieces and not yet back | She is held at her old place while pieces are exchanged, unless the scene took her more than 200 units away |

The scene now runs with all actors and with the friend's pieces, and the own pieces were back 27 ms after its end (run `20261223-233746`). The pieces are only borrowed when the acting player's game has sent its list. In the self-test the simulated friend gets that list from the game's files through `tests/ingame/run.ps1`; before 2026-12-24 the set `moves` got none, played the scene without crates and grass, and passed. It fails without the list now. How to check any other scene the same way: [scene-format.md](../tr2013-modding-knowledge/scene-format.md#checking-another-scene).

The collapsed face in 49:3 came from a scene file animated for another man's face. The mod now lets the man keep his own joint places ([how](../tr2013-modding-knowledge/scene-format.md#worked-example-the-deformed-man-in-scene-493)). No script of `mountain_climb` starts that scene, so the story does not seem to play it.

The dead man of 49:2 stands where the file puts him, but his face was whole although Lara had shot him: the level's script shows the wounded head at the shot, and the watcher's game had none. Since protocol 7 the acting player's game sends which parts of each actor are hidden ([details](../tr2013-modding-knowledge/scene-format.md#what-a-script-changes-on-an-actor-local)). Swapped materials, blood and clothes: protocol 13 below.

## Self-test

`pwsh tests/ingame/run.ps1 -Slot <N>`, run on the final code:

| Run | Save | Result |
|---|---|---|
| `20261223-212910` | slot 2 | PASS, all 20 shared-world steps |
| `20261223-213128` | slot 1 | PASS; the scene steps were skipped (no scene in this level) and so was the item step (nothing was missing) |

Controls, each with one deliberate fault, fail at the step that guards it: enemy pull off (`20261223-210255`, `npc-drive`), wall off (`20261223-205603`, `scene-fence`), Lara thrown back at the wall (`20261223-212716`, `scene-fence`, drift 19 against 0).

What the run found and what was changed:

- **Enemy put back every frame.** A walking enemy's motion control restores its own copy of the position. The mod now moves the body (`0x2f96c0`) and updates that copy (`0x3ae370`).
- **Trembling against walls** (seen by the user). The mod pushed the enemy into rock and the game pushed it out, every frame. An undone pull is now followed by one second of rest. An enemy more than 2 m off for 1.5 s is placed directly; if that does not hold, the wait doubles up to 12 s. The self-test fails when ten or more pulls are undone.
- **Lara drifting when blocked** (seen by the user). Each step past the spot of a held scene threw her 20 units back, and she walked on into it. She is now put back at her last place in front of the spot, so she stands still. Whoever walks round the spot is left alone. The self-test steers Lara itself in this step, so some movement there is the test.
- **Deaths counted twice after a reconnect.** Both sides send their records at every connect, and the copies would have killed one more enemy each. A record is now stored once.

What the review found by reading the code, fixed and covered by unit tests unless noted:

- Alone, kills since the checkpoint were repeated by the mod after a reload.
- Story items of one save could be given to another save.
- A scene start pulled in players who were in another level or had seen the scene.
- A scene asked for during a reload could be lost, and one held before a level change stayed held (engine side, no unit test).
- After watching, the own controls could stay off when play stopped for a moment (engine side, no unit test).
- A game slowed down in the background, or one long frame, counted as a reload.
- Deaths during a lost connection were never told, and two friends who offered the same enemy gave two copies (both found by `tests/soak_test.cpp`).
- A friend's model got shorter bones while turning, because two poses were averaged. The bones are now turned instead.
- An enemy that died while its copy was still loading was created anyway, and one killed before the other game listed it came back.

Found on 2026-12-24 by a second reading and by `tests/soak_test.cpp`, whose sessions now let several scripts ask for a scene in the same moment. All are fixed, each with a unit test that failed before or fails when the rule is taken out (15,000 random sessions pass, pauses included):

- With three players, two who asked for a scene at once could each take the third one along, or watch each other.
- When the acting player died before the scene began, the others stayed held until a time limit.
- A paused game went on deciding, and its frozen enemies undid the damage of the others. It sends no lists now, gives way to whoever takes the area over after 3 s, and still counts the hits it is told of.
- When all players reloaded and one reload fell into a connection gap, the enemies killed before stayed dead. A reload is now told again after the gap (`ReloadedEvent::age`, protocol 6), and only what died before the first of these reloads is forgotten.
- A watcher who missed the end of a scene kept watching without end while another player waited for the same scene.
- A kill during the pause of the deciding game got lost, or was told by two games under two ids and then took a second enemy nearby. Deaths of one type within 600 units and 5 s, told by different games, now count as one, at most once per game, so a second death nearby stays a second one.
- Friend models were solid, also when they appeared on Lara's place. A friend on Lara's place pushed her 37 units away when standing and 56 when crouching in a fight, so a held scene could wait for ever for everyone to be within 50 units (run `20261224-024941`). A model is now solid only once it stood clear of her: see "Solid friends" below.
- After a reload during a borrowed scene, the list of borrowed objects could be used again for the next scene and keep the player's own objects out of a save. Read from the code; the wrong save was not seen.
- An answer to one scene request could end the watching of another scene.
- A kill lost in a short gap was never repeated, so the enemy lived on in the other games.
- One failed setup of a friend's model, as happens right after a reload, turned friend models off until the game was restarted. It is tried again now, first after 1 s, later up to 30 s apart (runs `20261224-010546` with the failure forced: passed; `20261224-011011` with the old behaviour: failed).
- After a reload of the deciding game, offers made before its first list gave a second copy of an enemy.

### Health and kills when the deciding game changes, protocol 8

Two faults of the random test, both explained by the logs and replayed by unit tests that fail on the old code:

- Run `20261224-011125`, "the two sides disagree on an enemy's health": the friend came back, decided, and had one death on record. 5 s later it killed the only living enemy of that type, which was another one.
- Run `20261224-012018`: Lara hit an enemy for 40 (2103 to 2063) 0.1 s before the friend's game took over, and the hit was undone.

How it works now is in [architecture](../dev-context/architecture.md#shared-world). `EveryHitCountsOnce` in `tests/world_test.cpp` plays random fights with pauses, lost lists, delays and stalled connections for three and four players and demands the exact sum of all hits. In 3000 such fights five missed a hit, all for the last reason in the first entry under Limits: with that rule changed for the test, none did.

Found on the way and fixed: a paused game whose friend fell silent changed its deciding game on every tick, because a claim older than 3 s still counted there.

A second save at one camp now counts as a new save. Runs on slot 2:

| Run | Result |
|---|---|
| `20261224-194013`, `save-twice.txt`, build 20261224-1936 | pass: the save's time changes at the second save and not at a partial one; after the reload the enemy killed before the second save is dead, the one killed after it lives |
| `20261224-193801`, `handover.txt`, same build | pass: hits of 30, 70 and 40 around a change of the deciding game count once; the living neighbour of a dead one lives |
| `20261224-194221`, `-Set basic`, same build | pass |
| `20261224-192401`, `-Set moves`, build 20261224-1919, before the last two fixes of the rules for kills made apart | pass, the random minute included |

### Solid friends, protocol 9

How it works: [architecture](../dev-context/architecture.md#solid-friends). For bullets and arrows the second run is the same test without the line it guards, and it fails.

| Question | Result | Run |
|---|---|---|
| Is it enough to make the model collide? | No, Lara walks through (y 377 behind a friend at 150): its limbs only take hits | `20261224-200238` |
| Is she stopped, from both sides, and can she get off a friend who appears on her place? | Yes. She slides round, at the nearest 35 units away | `20261224-204249`, `20261224-211623` |
| Does a bullet pass a friend? | Yes. Without the line flag the shot stops at the friend | `20261224-204249`, `20261224-204644` |
| Does an arrow pass a friend? | Yes. With the filter off four arrows stop at the friend | `20261224-204105`, `20261224-204451` |
| Stopped by a friend who then steps aside: can she walk on the same way? | Not at first: she stood still in 5 of 7 tries. With the shapes marked as gear 10 of 10 | `20261224-211300`, `20261224-212104`, `20261224-212316` |
| Two run at each other, 100 ms late | Both are stopped, 8 of 8, though their true places are then less than 5 units apart. Stepping back and going round works, 8 of 8 | `20261224-214245`, `20261224-214507` |

### Events that leave the players free, protocol 10

How it works: [architecture](../dev-context/architecture.md#shared-world). By the scene files three scenes of the game direct neither Lara nor the camera: 49:4 (`molotov_house`, 701 frames), 61:2 (`sh_rope_crossing_midpoint`, 301) and `oni_butchering_scavs` (121, in the files of three units). None loops, so a scene that waits for the end of such an event does not wait for ever. Only 49:4 was played.

| Question | Result | Run |
|---|---|---|
| Is a friend free during 49:4? | Yes: controls off for 21 to 30 ms until the scene was read, not moved, friend's model solid, own request held. With the rule taken out the run fails | `20261224-230510`, `20261224-231123` |
| Lara acts, the friend follows by the mod's rules | Free too. While a script locks Lara's walking, in either way, the friend watches. A scene the friend asks for comes after the event | `20261224-230812` |
| A scene without Lara that takes the camera (57:1) | The friend keeps watching | `20261224-225127` |
| The friend's scene is not loaded here | Controls back after 14.0 s while the friend's scene goes on; before, only at its end | `20261224-222425`, before: `20261224-152625` |

Found on the way and fixed, each with a unit test that fails without the rule:

- Level pieces could still refuse a scene that already played, which broke its stream. A scene the mod starts is now loaded first and played only when everything is there. The fault itself was not seen in a run.
- Changes of an actor's look in the last moments of a scene were not sent once the script had asked for the next one. No test: it is an engine-side rule and was only read.
- A scene could stay held for ever when two games each named the other as the acting one, or when an old request still named a friend who had given up. Random sessions of 2 to 4 players found it (`NothingStaysHeldTogether`).
- A scene asked for near a player who was still in another one started without that player.
- A scene's actors counted as enemies, so a friend whose event started late or never could have got copies of them.

### Costumes, protocol 11

How it works: [architecture](../dev-context/architecture.md#costumes). One computer, simulated friends, save slot 2, `costumes.txt` and `costumes-level.txt`. The costume's numbers and objects are in the log of an Autotest build (`costumes: outfit`).

| Question | Result | Run |
|---|---|---|
| Can a friend's model wear another costume than Lara? | Yes: the mesh of an object loaded beside hers, 238 bones like hers. Loading took 0.08 to 0.3 s | `20261224-234928` |
| Three friends in three costumes, one of them dirty | Each shows its own; the dirt shows only on that one, without a new model | `20261224-235201` |
| Not owned, not a costume, 399 MB of space (all forced) | The standard costume, and the friend's own once there is room | `20261224-235917` |
| Lara changes | The friends hear of it, the other models stay as they are | `20261224-235917` |
| During scene 49:3 | Lara keeps her costume. A friend's change meanwhile is loaded and shown right after the scene | `20261224-235917` |
| Death and reload | The friend's costume stays; Lara has the one of the save again, and the friends hear of it | `20261224-235917` |
| Another level, and Lara wearing the friend's costume for a moment and changing back | The friend's costume stays | `20261225-001012` |
| The final code: the first script again, and `solid-friend.txt` | pass; Lara is drawn in her own costume during the scene | `20261225-002844`, `20261225-000742` |
| `costumes.txt` with one thing broken | fails as it must: the friend's costume received but not put on the model; Lara's change not sent; Lara drawn in another costume in a scene; Lara changed by a scene; costumes never unloaded | `20261225-001801`, `20261225-001955`, `20261225-002202`, `20261225-002358`, `20261225-002600` |

Six costumes need a DLC licence (outfits 2 to 7). This PC owns all of them, so "not owned" was forced; the game's check does refuse a made-up licence (`20261225-001012`). Over 2100 MB of address space were free in every run, so the limit was only forced too.

- A costume whose file is broken leaves a new friend without a model for 10 s, then the standard one is used. Not tried.

### Weapons, tools and hair, protocol 12

How it works: [architecture](../dev-context/architecture.md#weapons-tools-and-hair). Scripts `gear.txt` (slot 2) and `gear-bow.txt` (slot 1, which has the bow); the simulated friend holds what Lara holds.

| Question | Result | Run |
|---|---|---|
| What hangs on Lara? | Pistol, axe, radio, hair; later bow, quiver (the same object twice) and, while the bow is drawn, an arrow on the bow. The unlit torch and helpers hang there too but are not drawn | `20261225-003924`, `20261225-010217` |
| Does a thing sit on the friend as on Lara? | Yes: its distances to all bones differ by 0.5 to 5 units while she stands or aims, once 8 for a moment, because the pose arrives a little later. Measured on the matrices the engine drew with | `20261225-010949`, `20261225-011229` |
| Two instances of the hair object | Share one simulation: the friend had no hair | `20261225-004608` |
| A simulation of its own | Works, 43 ms once per friend; Lara's hair looks as before | `20261225-005712`, `20261225-005946` |
| Hair setting off and on again while playing | Plain hair with ponytail on the friend, then simulated again | `20261225-010454` |
| Friend tells a costume as it was with the other hair setting | The model shows the hair of this game's setting | `20261225-020945` |
| Three friends at once, one leaves | Three simulations, the one not needed is freed after 12 s, the others go on | `20261225-020945` |
| Another level, four players, costumes, solid friends | pass | `20261225-025230`, `20261225-022203`, `20261225-021820`, `20261225-024916` |
| `gear.txt` and `gear-bow.txt` with one thing broken | fails as it must: drawn at the old matrix; not moved to the shown pose (caught narrowly, 5.2 against 5); the hair data shared; nothing hung on; the hair setting of the sender sent along; both kinds of hair shown; data never freed; the arrow on the bow left out | `20261225-023958`, `20261225-024201`, `20261225-022713`, `20261225-022909`, `20261225-023118`, `20261225-023324`, `20261225-023525`, `20261225-023756` |

- A bow does not bend and slides do not move on friends' models: a thing is drawn in its rest pose.
- The wind in a friend's hair is the one at the local Lara.
- A lit torch and other weapons than pistol and bow were not tried.

### Blood, clothes and neighbouring pieces, protocol 13

How it works: [architecture](../dev-context/architecture.md#shared-world), "Looks" and "Lara's clothes". Slot 2; scripts in `tests/ingame/scripts/`.

| Question | Result | Run |
|---|---|---|
| Do pieces of a neighbouring unit show, change with the friend's story, and go back? | Yes (`scene-neighbours.txt`, scene 0 of `sh_scavenger_hub_2`, unit 74). The part of a unit that belongs to no piece is switched by scripts too, so it is carried | `20261225-170816` |
| Dirt, blood, hidden parts and swapped materials on Lara and an actor | Shown and returned; a material her own script had swapped before stays hers (`scene-lara.txt`). A second friend who follows late gets the swaps too | `20261225-173620` |
| Clothes: torn as the friend's, version for scenes, own script changes them meanwhile, save, reload | pass (`scene-clothes.txt`). A change takes one frame; loading a mesh took 16 to 650 ms | `20261225-170045` |
| Too little address space, friend in another costume, death in the scene | pass (`scene-clothes-2.txt`) | `20261225-170452` |
| Two scenes without a break, a level change in the middle of a scene | Nothing lent stays (`scene-chain.txt`) | `20261225-174022` |
| Costumes, looks of actors, weapons, climbing, the scene set, on the final build | pass | `20261225-171843`, `20261225-172229`, `20261225-172612`, `20261225-172932`, `20261225-173255` |
| Save during the scene, game ended before the scene, start from that save | Own clothes and the same own pieces as before (`scene-cut-off.txt`, then `scene-cut-off-2.txt` with `-GoOn`) | `20261225-171212`, `20261225-171543` |
| The same scripts with one thing broken | fails as it must: no dirt on Lara; hidden parts not lent; no dirt on an actor; swaps not read; clothes for scenes left out; save not corrected for clothes; pieces of neighbours skipped; only one unit told; swaps not returned; a lent material taken for hers; swaps not told again; own swap not put back; a refused swap left on; save not corrected for pieces (the next start shows other pieces) | `20261225-151052`, `20261225-151406`, `20261225-151802`, `20261225-152500`, `20261225-152750`, `20261225-153052`, `20261225-153453`, `20261225-153811`, `20261225-161911`, `20261225-165703`, `20261225-162659`, `20261225-163059`, `20261225-174418`, `20261225-163732` |
| 49:2 asked for by a script after it had played as the friend's scene | Given up after 10 s, in the build before this work as well. The cause is not known | `20261225-142926`, `20261225-164030` |

### Not carried into a scene the mod starts

Counted over the script nodes of all 57 levels, in the newest version of each level file.

| What | Why not |
|---|---|
| Entries of effect lists that call a script (11) | They can change the story of the watcher's game |
| A second light on an actor who has one of the watcher's own | An actor has room for one |
| The time in which the look of hair fades | The look changes at once |
| Picture blocks, effects and meshes that are not loaded in the watcher's game | They are left out and logged; nothing is loaded for them |
| Effects of a node whose name fits two scripts of the level | The node cannot be told from the other |

The look of hair is set by 13 nodes in 4 levels, and the mesh of one actor by 3, a pistol in the last fight (11020).

### Picture, hair, uneven blood, effects and rumble, protocol 14

How it works: [architecture](../dev-context/architecture.md#shared-world), from "Colour and blur of the picture" on. Slot 2, scripts in `tests/ingame/scripts/`, the friend is simulated. A broken copy is the same build with one line changed; each fails at the line that checks it.

| Question | Result | Run | Broken copies that fail |
|---|---|---|---|
| Colour and blur follow the friend's frame by frame, with fades; own changes meanwhile are there afterwards; a menu; a block that is not loaded; blood on one bone, and gone afterwards (`scene-extras.txt`) | pass. The scene is visibly brighter than without the lent picture (pictures of an earlier run) | `20261226-014444` | picture not given back `20261225-221630`, own changes not kept apart `20261225-222752`, a menu's change not seen `20261226-001525`, blood spread evenly `20261225-223454`, blood left `20261225-223806` |
| This game acts: picture and blood reach the friend, also one who comes late (`scene-extras-led.txt`) | pass | `20261225-224159` | picture not told `20261225-224551`, blood not told `20261225-224857` |
| Effects by the own copy of the friend's script node, not twice when the own script plays it too, gone afterwards; look of hair; the same told to a friend (`scene-effects.txt`) | pass | `20261225-225504` | `20261225-214058`, `20261225-214422`, `20261225-215132`, `20261225-215455`, `20261225-215756`, `20261225-220117`, `20261225-220413`, `20261225-225859`, `20261225-230211` |
| Another mesh on the pistol of the last fight, and its own one afterwards (`scene-pistol.txt`) | pass | `20261225-230922` | no mesh `20261225-231336`, mesh left `20261225-231725` |
| Everything goes back at the reload after Lara's death, when her own script asks for the scene, when the next scene follows at once, at a level change (`scene-extras-ends.txt`) | pass. Until the reload the scene goes on behind her death, and so do picture, hair and effects | `20261226-010233` | picture not given back `20261226-010632` |
| The friend hangs up in the middle; the scene ends by itself (`scene-extras-left.txt`) | pass: it goes on with what was told last, then all goes back. The checksum of the whole picture is the one of a run without a friend's picture (`20261226-003406`) | `20261226-011315` | effects kept `20261226-011641`, picture kept `20261226-014918`, hair kept `20261226-012005` |
| Rumble with a pretended controller: strength 100 while the friend's plays, 0 after it ends, in a pause, when the friend hangs up; an own shake and own effects go on (`scene-rumble.txt`) | pass | `20261226-013732` | never ended `20261225-234754`, own shake ended too `20261225-235121`, own effects ended too `20261226-002215`, goes on in a pause `20261226-014109` |
| Rumble when Lara dies (`scene-rumble-death.txt`) | pass: the motors are at 0 after 300 ms. The game shakes a little by itself at her death (12 after 100 ms, 0 after 200 ms, control `20261226-005901`) | `20261226-012329` | never ended `20261226-012701` |
| Rumble when the friend falls silent (`scene-rumble-silent.txt`) | pass, within 3.5 s | `20261226-013027` | not stopped `20261226-013358` |
| Save during the loan, game ended, start from that save (`scene-extras-cut-off.txt`, then `scene-extras-cut-off-2.txt` with `-GoOn`) | no lent picture or look of hair is there; not looked at: blood, meshes, effects | `20261225-212252`, `20261225-212552` | |
| Two own scenes without a friend, against a build without the replaced script calls | the same picture, effects and hair at every point | `20261225-212845`, `20261225-213304` | |

A scene's own script can play the node the friend told of; that ends the lent play, so a test that wants one lent to the end tells of several.

Not tested: a real controller; rumble at the end of a scene, at the hand-over to the own script and at a level change (the same function ends it as in the cases above); the hand-over with a real script of a level; two real games.

### Things in Lara's hands, the black that stays, and the net, protocol 15

How it works: [architecture](../dev-context/architecture.md#shared-world), from "Things in Lara's hands" on. Slot 2, scripts in `tests/ingame/scripts/`, the friend is simulated. A broken copy is the same build with one line changed or taken out.

| Question | Result | Run | Broken copies that fail |
|---|---|---|---|
| Scene 5:1 needs the radio, told 2 s late, and 2:0 the bow; Lara owns neither (`scene-props.txt`) | pass. Both are in her hands in the pictures, and she owns neither afterwards | `20261226-162016` | no stand-ins: given up, `20261226-162521` |
| Save while the stand-in is in her hands, game ended in the scene, start from that save (`scene-props-cut-off.txt`, then `-2` with `-GoOn`) | pass: she owns no radio, and the only one in the level is the level's own | `20261226-180140`, `20261226-180515` | stand-in not marked as kept from saves: a second radio is there after the start, `20261226-172409`, `20261226-172739` |
| Her own story hands her the radio in the middle of the scene (`scene-props-own.txt`, then `-2`) | pass: she keeps it, also in the save; the stand-in goes | `20261226-180812`, `20261226-181212` | |
| An object this game cannot make; the friend hangs up; Lara dies; the level goes (`scene-props-ends.txt`) | pass: the first is given up after 10 s, no stand-in is left after the others | `20261226-143411`, `20261226-175104` | |
| Black at the end of 57:3, then 57:4 (`scene-black.txt`) | pass: gone 3 s after the scene | `20261226-171345` | never taken off `20261226-142016` |
| A black of the level's own from before or after the scene (`scene-black-own.txt`) | pass: stays | `20261226-174656` | every black taken off `20261226-142422` |
| A scene asked for again within seconds, by the mod and by the own script (`scene-twice.txt`) | pass | `20261226-170840` | `20261226-132202`, `20261226-132741` |
| Lara falls after a scene and after a start that was given up; she stands near, walks and jumps on her own; the friend has no ground (`scene-net.txt`) | pass: put to the friend; left alone; put there three times, then no more | `20261226-175559` | no net `20261226-163911`, `20261226-171930`; falling not seen `20261226-173608` |

The net's limit: [entry 55](../dev-context/cutscene-oddities.md).

During 2:0 the watcher's screen says that a bow was received. The level's own script opens that line when a message comes, probably from Lara's animation (not proven). It should be right in a real game, where the acting player gains the bow: with a simulated friend that reports this gain, Lara has the bow 5 s after the scene (`scene-xp-more.txt`).

Not tested: the axe, torch, machine gun, shotgun and pistol as stand-ins; a black with a real script of the story behind it; two real games.

### Experience for a scene, protocol 16

How it works: [architecture](../dev-context/architecture.md#shared-world), "Experience for a scene". In the level files five scenes are followed by experience from a level script: 1:0 and 2:0 250 each, 5:0 an objective worth 300, 52:0 and 59:2 100 each. 2:3 only gives an award, and awards are worth none. The script behind 17:1 has a giver without a player, which pays nothing. Signals that pass through placed objects were not followed, so there may be more; the mod does not use this list.

Slot 2, simulated friend. The scene is started by the test, so the script's branch after it is set off by `node-out`.

| Question | Result | Run | Broken copies that fail |
|---|---|---|---|
| 1:0, 250 from the script (`scene-xp.txt`): the acting player gets it and the friend is told; a gift without a scene pays nothing; the watcher is paid at the end and not before, once, however often it is told; dying takes experience and mark back, and the scene pays again; the own script takes the scene over; the own script gives it later | pass | `20261226-215354` | mark not written `20261226-205857`; own script not lowered `20261226-210302`; paid before the end `20261226-210809`; paid without a scene `20261226-211214`; both guards of a takeover removed `20261226-211605`; gift not sent `20261226-211859`; lowered amount taken for the gain `20261226-220359` |
| 5:0, an objective (`scene-xp-more.txt`): paid to the watcher; beginning the objective leaves the mark; the own script then adds nothing. And the bow of 2:0 | pass | `20261226-215720` | mark written without a gain `20261226-212508`; total not lowered `20261226-212924` |

Not tested: a save with these marks was never loaded in the game without the mod. The save of run `20261226-204214` holds both kinds of marks. To try it, with the game closed:

1. Copy `save2.dat` from Steam's folder `userdata/<number>/203160/remote` and `faultrep.dll` from the game folder to a safe place.
2. Put `local-tmp/campaign/t22/saves/marks-save2.dat` over that `save2.dat`, and delete `faultrep.dll` from the game folder.
3. Start the game, choose Continue and then the second save, not the first. It should load in the bunker of the first level. Walk on to the next checkpoint, leave to the main menu and load the same save again.
4. Close the game and put both files back.

Also not tested: 52:0 and 59:2, which use the same node as 1:0; a real script's own way from the scene to the gift; two real games.

### Scenes in a row, protocol 16

A friend is shown every scene the acting player goes on to without a break, and is not let go in between. How it works: [architecture](../dev-context/architecture.md#shared-world), "Scenes in a row". Before, the watcher missed all but the first unless their own script asked for them (run `20261226-222446`: 33:7 after 33:6 was not shown). Rows in the level scripts: 2:4 2:5, 8:2 8:1, 11:1 11:0, 17:0 17:1, 26:1 26:2 26:0, 27:1 27:2, 27:4 27:5, 33:6 33:7 33:8, 51:0 51:1, 54:0 54:1, 61:0 61:1, 72:1 72:2, 74:3 74:4. The mod has no such list.

| What was tested (build 20261226-2351) | Result | Run |
|---|---|---|
| 33:6, 33:7, 33:8 (`scene-row.txt`) | pass: all three in order, controls back once, after the last; 0.32 s from one to the next, twice | `20261227-000220` |
| 5:0, then 5:1 before the own copy of 5:0 was over (`scene-row-xp.txt`) | pass: the 300 experience for 5:0 came, once | `20261226-235725` |
| The own script asks for the next scene just after it began here; then the friend goes on to a scene already seen (`scene-row-own.txt`) | pass: once on screen, then controls back | `20261227-000624` |
| The friend gets into a scene in a struggle; Lara stands 1000 units away, then hangs on a ledge (`scene-struggle.txt`) | pass: shown both times; off the ledge she stands and walks as usual afterwards | `20261227-000908` |
| The looks of 49:3 are told while 49:2 still shows (`scene-row-looks.txt`, build 20261227-1124) | pass: hidden parts, dirt by bone and materials of each scene only in that scene | `20261227-113138` |
| Two scenes and a level change (`scene-chain.txt`, now to the end of the first) | pass | `20261227-001146` |

The run of `scene-row-xp.txt` and two earlier ones of `scene-row-own.txt` (`20261226-224218`, `20261226-230013`) ended with exit 1 because the bone check found 2 to 8 bones off by up to 6 units in a sample taken between two pictures (`tick`); the pictures themselves had none off. The same happened before this change (`20261223-232154`).
Not tested: two real games in a row, a row with a real script's timing on both sides, and lag beyond what `scene_test` plays through.

## What a scene costs

No cutscene data crosses the network: every game plays its own scene file, and only the order to start, the acting player's inputs, health and level pieces are sent. A game whose script did not ask starts 0.2 to 0.35 s after the order, and 0.65 s when level pieces have to load (logs of 2026-12-24, one PC, NVMe disk). Loading pieces ahead would show the other point of the story early, so it was left out. The poses (up to 137 kB/s per friend) stop between two players who are both in a scene, because models are hidden then (`InScene`, `NeedsPoses`).

## Limits

- A hit is lost when the player who made it leaves or reloads before the next deciding game heard of it, when Steam drops it in a gap of the connection without a change of the deciding game, and when it is made in the moment before the first list with a copy of an enemy this game had offered. A hit in the same frame in which the mod raises that enemy's health counts only as far as it goes below the old value.
- An enemy that was hit in two games before they met keeps the health of the game that decides.
- After the deciding game reloads and repeats an earlier kill, an enemy of that type which only its script creates near that place shows up in the friend's game after 10 s instead of 5 s, until the next reconnect.
- A death on record that no enemy matched can still kill one of the same type that a script creates later near that place, while no friend has it alive. Counting the survivors instead would bring killed enemies back.
- After the players die together, kills are forgotten only when all reloads happen within 30 s.
- Enemies follow the shared place loosely: up to 1 m is left alone, and the self-test accepts up to 2 m.
- Friends block a narrow way, and only the friend can clear it. No narrow passage was tried.
- After running into each other over a slow connection, a side step in place of a step back can be blocked once more, because the friend's true place is the same as hers (1 of 3, run `20261224-214028`). Enemies were not watched against solid friends. `Busy` was never read while a real Lara hangs, climbs or struggles; the tests set it for the simulated friend.
- A friend who is connected and in the area but never comes keeps the scene waiting. Hanging up (F8) ends it.
- Scripted sequences of the "hosted" kind are not held, only the acting player's inputs are copied. No such sequence was tested.
- Struggles with animals in open space stay with the attacked player.
- Experience for a scene that was given before this version left no mark, so a friend with an older save can get it once more, at most once.
- A friend gets nothing for a scene that was cut off or never shown, and loses a gift still on its way when she dies, reloads or changes the level. A gift already paid but not yet saved goes the same way when she dies or reloads, and nobody sends it again.
- A gift names every scene of its unit from the last 5 s. When two follow each other and a friend joins during the first, she can get the first one's experience for watching the second.
- What came with an objective shows the usual line with the whole amount, also when only a part is added.
- An objective that completes its parent too is marked as one gift, and one that asks for a save of its own would write the whole amount into it. The only one known to follow a scene (5:0) asks for no such save.
- What a level script sets for a scene and the watcher still does not see: [list with reasons](#not-carried-into-a-scene-the-mod-starts).
- Hidden parts and swapped materials of Lara are shown only when both wear the same mesh, since they name parts of that mesh; otherwise the watcher keeps their own, and the log says so.
- Lara's clothes get torn as in the friend's game only when her own costume has that state. With less than 400 MB of free address space they stay as they are, and everything else is still carried.
- Loading another save by hand while a look is lent was not tried.
- A save during a scene is corrected on the next frame. A game that ends between its own write and that one keeps a save with the friend's pieces and the friend's state of the clothes.
- When the watcher's own script changes the clothes during the scene to exactly what is lent, the change is taken for the lent state and lost.
- A level piece the watcher's own story switches on during such a scene is off again afterwards, if the friend showed it too. The two cannot be told apart.
- In scenes without Lara, such as 49:4, the watcher sees their own level pieces, not the friend's.
- A friend misses a scene that began without waiting when they are in a struggle or in a scene of their own for longer than it lasts, when they are dead or loading while it runs, or when they connect in the middle of it. A friend who misses a scene gets no experience for it.
- When a scene begins without waiting, a friend anywhere in the area is taken to the acting player and stays there afterwards.
- A friend's event a player walks through is replaced by the cutscene the acting player goes on to.
- When the acting player goes on to the next scene before the watcher's own copy of the first has begun, the first is shown without the wounds, blood, dirt and swapped materials of the acting player's game. The watcher has to be later than the first scene is long; the shortest known one, 27:4, lasts 2.5 s.
- When the acting player begins the third scene of a row while the watcher still sees the first, the first loses its picture, effects and new things in Lara's hands, and the second its looks. No known row has a middle scene short enough.
- The same friend gets the acting player's lock with the network's delay, so for a moment they can walk on.
- A player who is free during a friend's event and dies reloads alone. When the acting player dies, everyone restarts.
- In 17 of the 146 scenes no single state of the level holds all actors. An actor standing in one of the watcher's own pieces could then vanish when that piece goes off. Not seen in a run.
- A checkpoint object inside a borrowed level piece, touched while the scene runs, would become the watcher's checkpoint. Not seen in a run; Lara is led by the scene during that time.
- A save made during the scene is told from an older one by its level pieces. If the friend's pieces equal those of the watcher's older save, but not the pieces shown before the scene, it is not corrected.
- A scene asked for in the first 0.2 s after two games connect starts alone, because the friend's place is not known yet.
- Inputs in struggles and script button prompts on the watcher's side are written but were never seen working in the game.
- The main-menu hang after a reload ([notes](../tr2013-modding-knowledge/placed-npcs-and-kills.md#main-menu-hang)) has no known cause. The listener of protocol 4 is gone, which may or may not matter.

## Two-player test list

Both players: same `faultrep.dll`, same story point, connected before the first enemy. Keep `trcoop.log` of both.

1. Hunting area: the same animals in the same places? One player kills, both can loot. Does any enemy tremble or jump?
2. Fight with people: damage by both, deaths on both sides, a friend who joins in the middle.
3. The three wolves scene: "too far" text, free walking, Lara stops at the spot, start when close, watcher's buttons dead, control back afterwards.
4. In that scene, faces, blood and wounds: compare both screens, and look for `started without its own script` in the watcher's log.
5. A failed button sequence: both die and restart. In `mountain_climb`, the house that burns (49:4): the friend can walk during it.
6. First bow and first pistol: both have it, once.
7. Checkpoint reload on one side only, then on both: no enemy missing or killed twice.
8. Disconnect and reconnect while watching: control comes back.
9. A third player.
10. Run at each other, squeeze past in a corridor, stand on one spot and reload, climb a ledge the friend hangs on, shoot past each other with pistol and bow: nobody stuck, nobody pushed, no shot stopped.
