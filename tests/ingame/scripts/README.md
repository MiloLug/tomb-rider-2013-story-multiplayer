# Test scripts

A script plays in the running game: it moves Lara, aims, shoots, makes the simulated friend act, and checks what comes of it.

    pwsh tests/ingame/run.ps1 -Slot 2 -Script tests/ingame/scripts/weapons.txt

`-Level NAME` is the level of the save (`mountain_climb`). `run.ps1` reads from the game's files which level pieces the scenes of that level, and of every level the script goes to, were made for.
One command per line, `#` starts a comment. The first command that cannot be done, or check that fails, ends the run as failed and is named with its line.

Angles are degrees in the world (0 is +x, 90 is +y). Places are game units from where the save put Lara; z is up.

| Command | Does |
|---|---|
| `wait ms` | waits |
| `until NAME < N ms` | waits until it is so, at most `ms`; `<`, `>`, `=` or `!` (not equal) |
| `expect NAME < N` | must be so now; in both, N may be another NAME |
| `show NAME`, `note TEXT` | writes to the report |
| `mark` | remembers all values; `+NAME` is then the change since |
| `repeat N` ... `end` | plays the lines between N times; `leave-if NAME < N` goes on after the `end` |
| `walk angle ms`, `go x y [ms]` | walks that way, or to a place within `ms` (8000); steers her in a jump, and along a ledge she hangs on |
| `ledges N` | lists the ledges, poles, ropes, ladders and ziplines within N units in the log, with their places from home |
| `face angle`, `place x y [z]` | turns by short steps; puts her there |
| `press ACTION [ms]`, `hold ACTION`, `release ACTION` | a game action by name (table in `script.cpp`) or number |
| `look angle [up]`, `look-at enemy\|friend\|home`, `aim enemy\|friend\|home [height]` | turns the camera; `aim` also raises the weapon and looks at that height above the feet (110) |
| `friend N` | the lines below and the values `friend...` mean friend N of three (1) |
| `friend-joins`, `friend-leaves` | this friend connects, or hangs up |
| `friend-at x y [z]`, `friend-late ms` | puts the friend there, on the height of home or z above it; delays what all friends send to this game |
| `friend-locks 1\|0` | the friend's level script keeps the friend from walking, or no longer |
| `lock-walking 1\|2\|0` | the same for Lara, in one of the two ways scripts have: 1 all input, 2 the groups of actions; 0 undoes both |
| `friend-busy 1\|0` | the friend struggles, or no longer: what it asks for then does not wait for the others |
| `friend-climbs 1\|0` | the friend climbs, or no longer: a friend who does is not solid |
| `friend-walks angle ms` | the friend walks that way at Lara's pace, and stops where it touches her |
| `enemy [object]`, `same-enemy` | an enemy to test with (makes one, takes the nearest); gives the friend the same one |
| `enemy-at X Y` | puts that enemy there, in the friend's game too |
| `hurt N`, `friend-hurts N`, `friend-kills` | takes health from the enemy, in this game or in the friend's |
| `ask-scene N`, `drop-scene` | asks for a scene as the level's script does, which switches on the scene's level pieces first; forgets a held one. After the scene the own pieces return and Lara is put where she asked. A scene within 2 s of the last one is not held. While a friend's scene is watched the script goes on, and the ask follows that scene |
| `ask-scene-now N [HOW]` | asks at once and leaves the level pieces alone; for a scene that is dropped or that needs none. HOW: 0 no script stands behind the call, and the mod plays the scene (as without it), 1 a level script that has the call load the scene, 2 one that has loaded it itself |
| `friend-scene N`, `friend-scene-ends` | the friend starts a scene of this level at once; the friend's scene is over, also one it asked for |
| `friend-scene-raw UNIT N` | the same for scene N of any unit, also one that is not loaded |
| `friend-asks N` | the friend's level script asks for a scene that cannot wait, so it starts at once; from then on this friend holds, starts and watches scenes by the mod's own rules |
| `friend-waits N` | the same for a scene that waits for everyone |
| `friend-point 0\|1\|2` | what the friend's script does when Lara waits with a scene: asks for it too, does not (behind), or has passed it |
| `friend-away 0\|1\|2` | the friend is in play, in a menu, or in another level |
| `friend-draws 0\|1` | who acts in the next held scene with one friend: Lara or the friend |
| `own-asks [WHICH] [HOW]` | after a `story`: comes back to the scene and asks Lara's own script for it. WHICH: 0 where the scene belongs, 1 at an earlier point of the story. HOW: 0 fires the trigger directly, 6 goes through the rules, with a friend beside her who waits. Other values: `OwnAsks` in `scripted.cpp` |
| `friend-follows` | from now on this friend follows scenes by those rules, without asking for one |
| `friend-looks ACTOR OBJECT LOW HIGH` | in the scene the friend acts in, this actor of this object hides these draw groups there: the 64-bit mask in two halves |
| `friend-looks -1 0 LOW HIGH` | the same for the friend's Lara |
| `friend-actor-dirt PERCENT`, `friend-scene-version 1\|0` | how dirty the actor of the last `friend-looks` is there; whether the friend's Lara has the clothes for scenes on. Both come after a `friend-looks` or inside the friend's scene |
| `friend-swap ACTOR I J`, `own-swap I J` | there, the actor (-1: Lara) shows the material of part J of the mesh in place of that of part I; the same on Lara here, as her own script does it. J = I undoes it, J = -1 is a material that is not loaded here |
| `friend-piece UNIT LAYER 1\|0` | the friend's level shows, or does not show, this piece of a neighbouring unit |
| `friend-picture BLOCK PERCENT FADEMS [FRAME]`, `own-picture BLOCK 1\|0\|MS` | the friend's scripts lay this block of the level over the picture in its scene, at that strength; block 0: none. The own script puts one on, or takes it off |
| `picture-slot KIND PRIORITY`, `menu-picture 1\|0` | the place of the picture that the `picture-` values read; a menu takes that place, or lets go |
| `friend-bone-dirt BONE PERCENT [BONES]`, `actor-bone-dirt BONE PERCENT [ACTOR]` | one bone of the actor of the last `friend-looks` is that dirty there; the same here, as play does it. BONES: how many the mesh has, for an actor of a scene that has not come on here; the log tells it as `model bones` once it has |
| `actor-looks ACTOR LOW HIGH` | this actor of the scene here hides these draw groups, as after a node of the level script |
| `friend-hair N` | the look of hair there: 0 the game's first one, else 1 + the number in Lara's data |
| `own-hair N MS` | Lara's own script changes the look of hair to number N, fading for that time |
| `friend-node ACTOR INDEX [AGEMS] [1]`, `friend-nodes-over` | in its scene, the script node made for this actor, number INDEX in its script, plays its effects or shows its mesh, begun that long ago; with a 1 the friend's script is another version, with a -1 it plays on Lara instead. None does any more |
| `friend-holds THING OBJECT [MODEL] [HIDDEN]` | in the scene the friend acts in, its Lara holds this object as thing 0 to 6: radio, axe, torch, machine gun, shotgun, pistol, bow. The radio is object 17, the bow 15 |
| `give-item OBJECT` | Lara gets this item, as from her own story |
| `friend-hangs OBJECT MARKER [ACTOR]` | in the scene the friend acts in, only this object hangs on its Lara, by that marker of hers; with ACTOR, on that actor. Object 0: nothing hangs there |
| `friend-rope x y z` | there, one rope hangs 200 units down from this place, counted from Lara, and the level shows no other |
| `friend-gains OBJECT TYPE` | the friend tells that it owns this story item from now on; the bow is object 15, type 14 |
| `node-out SCRIPT NODE OUTPUT`, `node-in SCRIPT NODE INPUT` | in the level script made for the placed object SCRIPT, this node sends its output, as at the end of a scene; or does what that input asks |
| `objective SCRIPT NODE STATE` | the objective this node names is not begun (0), begun (1) or completed (2) |
| `friend-gives`, `gift-unmark` | the friend's script gives for its scene what this game's script gave last; what was heard last counts as never given |
| `own-node ACTOR INDEX` | the own script plays that node |
| `pad 1\|0`, `pad 2` | plugs in a pretended controller and turns vibration on; `pad-strength` is what the game hands to its motors, 0 to 100. 2: an own shake of 3 s |
| `wear OUTFIT STATE` | Lara changes into this costume, as at a camp; the log lists the costumes with their objects at the start (`costumes: outfit`) |
| `friend-wears OUTFIT STATE`, `friend-wears-object N`, `friend-dirt PERCENT` | what the friend says it wears; without these, the same as Lara. The object may be one that is no costume |
| `deny-costume OUTFIT` | from now on this costume counts as not owned here; -1 for none |
| `simulated-hair 1\|0` | as if the player switched this graphics setting, until the game ends |
| `room MB` | as if so much address space was free; 0 for the real amount |
| `keep-loaded MS` | how long an object the mod loaded stays after its last use, 10000 without this |
| `hold-libraries 0\|1` | whether the shader libraries of a scene's file are held (they are without this), and from here on `ref-faults` counts materials whose library is gone; with 0 the game crashes when one is drawn |
| `friend-dies`, `friend-reloads` | the friend is dead from now on; reloads its checkpoint, which takes 1.5 s. Its enemies stay as they are |
| `friend-quiet ms` | nothing arrives from this friend for that time; afterwards only what may not get lost comes late |
| `die`, `save` | kills Lara; saves the game |
| `pause 1\|0` | the game stands still as it does for a tutorial, or goes on |
| `save-part` | saves the way the game does between checkpoints: progress and collectibles only, a reload goes back to the last whole save |
| `level NAME [CHECKPOINT]` | leaves for that level, by its file name (`ac_forest`), and waits until Lara stands in it; what she owns and the story's progress stay. With a checkpoint the level begins there in the state of the story, and nothing of the level before stays |
| `story LEVEL N [1\|2]` | begins the level at the checkpoint scene N belongs to and lets the level's own script start it; records what the mod tells a friend and what is on screen. With `1` it is played the same way again and compared with the record; with `2` the event nearest to the scene comes first, for a script that crashes the game on the whole way. Never fails the script: read `story-ran` and `state-faults` |
| `watch [0\|1\|2\|3]` | after `story`: the same level at another checkpoint (0 the one with the most different pieces, or the scene's own when the level has no other; 1 an earlier, 2 a later one, 3 one that the last `watch` did not take), where the friend plays the record back and Lara watches. Every frame is compared with the record. Read `mod-seen`, `mod-faults`, `mod-not-here` |
| `may-leave` | from here on, leaving the level does not end the run as failed; Lara's death still does |

The names of the values are in `kSeen` of `src/selftest/scripted.cpp`. `state` is the engine's number of Lara's movement state. `scene-number` is the scene of this level on screen, -1 for none; `controls-back` counts how often her controls came back after watching. `missing-actors` and `given-up` count over all scenes the mod started; compare them with `mark`. `level-gone` is 1 once Lara has walked on and the level the script arrived in is no longer loaded: its scenes and places from home are refused then. `story-ran` is 1 when the level's script started the scene, 2 when no script starts it and the test did, 0 when it did not play, -1 when it is not in the list; `state-faults` counts differences from the state of the story, `mod-seen` the compared frames of a watched scene, `mod-faults` the differences in them, `mod-not-here` those that have a reason named in the log. `own-ran` is the result of the latest `own-asks`: 1 the own script played the scene, 2 no trigger, 3 its object is not there, 4 refused or behind, 5 the level started it by itself, 6 nothing came, 7 already past; `own-differs` counts the things that then stand differently. `waits-for` says what a held scene waits for: 0 nothing, 1 away, 2 dead, 3 another level, 4 distance, 5 behind, 6 soon; `behind` is 1 while a friend waits and Lara is behind. `scene-passed` is the mark of the scene asked for last, `unit` the level unit Lara is in, `origins` the number of loaded units (the log tells where each stands). `scene-rest` is the time without any scene, `borrowed-scene` 1 while the mod shows the friend's. `costume-objects` counts the costumes the game has loaded, Lara's own too: compare it with `mark`. `own-places` counts the actors that kept the joint places of their own model because the scene was made for another man's; `deformed-actors` those that began a scene with the joint places of another man. `lent-looks` is the number of actors that show the friend's draw groups now, `friend-seen-looks` how many this game last told the friend about. `neighbour-pieces` is 0 while the unit of `friend-piece` shows the own pieces, 1 while it shows the friend's, else -1; `units` is the number of loaded units, `friend-seen-units` how many this game last told the friend about, `pieces-sum` one number for the pieces of all units, to compare two starts. `lara-dirt` and `actor-dirt` (the actor of `friend-actor-dirt`) are percent, `lara-hidden` the low half of her mask, `actor-hidden` that of the actor of the last `friend-looks` or `actor-looks`, `swapped` the parts that show another material than their own, on all characters, `friend-seen-swaps` the swaps told to the friend. `outfit-state` and `outfit-scene-version` come from the game's outfit manager; `costume-drawn` says whether that mesh is the one drawn. `watching` is 1 while a friend's scene takes her controls, `loose` while a scene plays, or a friend's one is about to, that leaves her free; `friend-loose` is the same for a friend that goes by the rules (`friend-asks`, `friend-follows`), `locked` 1 while a script keeps Lara from walking. `gear` is the number of things to be seen on Lara (weapons, tools, hair), `friend-gear` how many the engine drew on the friend in the last 0.3 s, so the friend has to be in view. `gear-drawn` is what is drawn on Lara now, whoever put it there, `gear-lent` how many things on her and the actors the friend's scene has added or hidden; `ropes-drawn` and `ropes-lent` are the same for the level's ropes. `gear-off` is the largest difference, in units, between how far a thing was drawn from the friend's bones and from Lara's. `friend-plain-hair` and `friend-scalp` are 1 while the friend's model is drawn with the plain hair and with what lies under the simulated one. `hairs` is the number of friends' hair simulations in memory. `hair-off` is the distance between the friend's head and where the engine last simulated the friend's hair. `scene-actors` is their number in the scene that plays, Lara and what she holds included. `solid` is the number of friends' models that stand in Lara's way, `let-through` how often an arrow met such a model and was not stopped, `attached` 1 while she hangs on a ledge, pole or rope, and also on a beam or in cover, `busy` 1 while Lara climbs, struggles or is in a scripted move (on a ledge, pole or rope it follows `attached` a moment later), `friend-nearest` the least distance to the friend, seen from above, since `friend-at`. `ammo` belongs to the chosen weapon. `deaths` is the number of enemies on record as killed, `checkpoints` how many checkpoints and whole saves the mod has noticed. `stand-ins` is the number of things the mod has made because a scene needs them and Lara does not own them, `stand-ins-taken` how many of those a scene has been given; `has-radio` is 1 when she owns the radio herself, `radios` how many there are in the loaded level, on whomever, `friend-seen-props` how many things in Lara's hands this game last told the friend about. `stands` is 1 while she is on ground or on something that moves, `caught` how often she was put to the friend after a scene.

These end the run as failed at any moment, without an `expect`:

- a scene the mod or the test started stands among other level pieces than it was made for, for longer than 0.5 s, or its pieces are not known. A piece that a script of the level switches during the scene is expected as the script wants it, and may take 10 s to load, also when the friend's level still shows it otherwise;
- an actor begins a scene with more than 50 joints away from its model's own places;
- a scene lasts 30 s longer than its own length;
- the own level pieces do not come back after `ask-scene`;
- deformed bones on a friend's model. After the run also bones of a scene's actors that are off, and missing actors (`bones.txt`).

A value of something that is gone (`enemy-health` without that enemy) is no number, and no `<`, `>` or `=` holds for it.
A death without `die`, or a level change without `level` or `may-leave`, ends the run as failed. After a level change, places count from where Lara arrived, scene numbers are those of the new level, and the test's enemy is forgotten; the simulated friends stay connected. While Lara is dead or the level loads, commands that need her wait. A level change saves the game, like `save`. `run.ps1` looks after slots 1 and 2 (see [in-game-selftest.md](../../../notes/progress/in-game-selftest.md)) and refuses `save`, `save-part`, `level` and `may-leave` unless `-Slot` names another slot than 1.
A script that needs what the player's own save has, such as the bow, runs with `-CopySlot1`: the game then plays a copy of slot 1 that stands in slot 2 for that run.
