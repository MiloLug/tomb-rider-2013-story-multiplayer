# Scene (cutscene) files, models and bone ids

How a cutscene is stored, how the game applies it to its actors, and how to read and write it. Checked on this install, 2026-12-24, Steam build 9573671. Evidence labels: [README](README.md#evidence-labels).

## Tools

All need only Python's standard library and read the game folder without changing it.

| Tool | Does |
|---|---|
| `tools/tr_files.py <game> list\|extract\|drm\|model\|scene <name>` | finds and copies files, lists a `.drm`, prints a model's bones, prints a scene's actor and bone ids. Also holds `pack_blocks`, the reverse of `unpack_blocks` |
| `tools/scene_dump.py <game> [scene]` | checks all scenes, or decodes one into `<name>.json` and `<name>.f32` |
| `tools/scene_pack.py <game> <scene> --from DIR --out FILE.mul` | encodes the values back into a stream file; `--check` compares the result with the game's own file |
| `tools/scene_check.py <game> [--scene NAME] [--rank KEY]` | checks every scene: each actor's object, how its model fits, its piece of the level and the state that shows it. Lists what is wrong by cause; `--rank` puts the hardest scenes first |
| `tools/scene_fit.py <game> <scene> [object ...]` | tells which object's model each actor was animated for |
| `tools/scene_compare.py <game> <bones.csv>` | compares a test run's live bones with the file |
| `tools/scene_layers.py <game> <scene> \| <level>:<number> \| <level> --level` | tells which level pieces a scene was made for; `--mask` prints them as the test's friend would send them, then 1 if Lara acts in the scene; with `--level` for every scene of the level |

Decoded scenes are game data: keep them in `local-tmp/`, never in the repo.

## What goes where

| Thing | File | Why it matters |
|---|---|---|
| Movement of every actor, camera, triggers, subtitles, sound | `pc-w\cinstream\<name>.mul` | streamed, so sound and movement are cut into alternating pieces |
| Real actor ids and bone ids | resource in `pc-w\cinstream\<name>.drm` | the stream holds only local numbers |
| Scene number to name | level data: count at `+0x74`, list of names at `+0x80` | scripts name a scene by unit and number |
| Model of an actor | `pc-w\<object name>.drm`, resource type 12 | bones, parents, places, bone ids |
| Object number to name | `pc-w\objectlist.txt`, lines `number,name` | an object's number is also the id of its main resource. The lists agree, later ones only add to the first; `patch3` has other numbers and is not used |

Streams with speech are in the language archives (`bigfile_ENGLISH` and so on), the others in `bigfile`. File lookup and the name hash (CRC-32, polynomial `0x04C11DB7`, most significant bit first, start `0xffffffff`, inverted at the end, lower-case path): [archive-format.md](archive-format.md).

## Resource collections (`.drm`) (local)

Little-endian. Version 22.

| Offset | Content |
|---|---|
| 0 | eight `u32`: version, sizes of two name lists, three unused here, resource count, number of the main resource |
| 32 | per resource 20 bytes: size, type (low byte), flags, id, spec mask |
| after that | the two name lists (objects the collection needs, ending in a zero byte each), often empty |
| after that | per resource 16 bytes: unique id, packed offset, packed size, offset in the unpacked collection |

- Packed offset: part in bits 0 to 3, archive id in bits 4 to 10, place in the rest (`& 0xFFFFF800`).
- Low byte of the flags is the kind; the rest (`flags >> 8`) is the size of the relocation table that comes before the data.
- Types used here: 7 data, 12 mesh. A mesh of kind `0x34` is a model.
- The packed data is `CDRM`: tag, 0, block count, 0, then per block `size << 8 | kind` and packed size, then the blocks, each on a 16-byte boundary. Kind 1 is stored, kind 2 is zlib.
- Relocation table: five counts, then `count[0]` pairs (place of a pointer, its target), both inside the same data. The other four kinds point to other resources and are not decoded. The pointer's own value names its target, though: type in the high byte, id in the rest, or the id alone.
- The main resource leads to everything else. Object: data at `+0`. Level: unit number `+0x18`, unit data `+0x2c`, placed data `+0x30`.

## Models (local)

An object's data has the count of its models at `+0xe0` and the list at `+0xe4`; the first is the default. A model's data names its mesh resource at `+0x6c`. The file holds meshes of other objects too, and an object can have models of different things: `tt_helicopter_rescue` has the helicopter first and a passenger second. So follow the list, do not take the largest mesh.

In the mesh resource (kind `0x34`) the segment list is a count and a pointer to the next 16-byte boundary. A segment is `0x40` bytes: place relative to the parent at `+0x20`, parent number at `+0x38`. Right after the last segment comes the bone id map: count, capacity, pointer, then pairs of `u16` (bone id, segment number). Segments without an id are cloth points.

The pointer at `0xC` leads to a list of cloth pieces, not to the segments: pointer and count, one entry per piece, then their points and links. In a model without cloth it is empty and the segment list follows at once. In people with cloth (`reyes_cine` has 5 pieces) it lies far behind, so `read_model` finds it by its shape. That gave exactly one list in every model resource of every object's file, 14452 with the shared ones counted each time.

Bone ids mean the same joint in every human model (17 is the head joint, 30 to 32 the spine), while the segment numbers differ. That is why the game matches by id.

## Scene stream (`.mul`) (local; header fields from analysis)

`0x2000` bytes of header, then segments: 16 bytes (`u32` type, `u32` size, two zeros), the data, zeros up to a 16-byte boundary. Type 0 is sound, type 1 is the scene. The scene data is the type 1 pieces joined together. The first piece holds the header and frame 0; every packet lies whole inside one piece in the files checked.

### Header

| Field | Size |
|---|---|
| `ENIC`, version, header size | 12 |
| frame count, level name | 4 + 64 |
| unit (local number), anchor count | 8 |
| per anchor: unit, marker, first channel | 12 |
| actor count | 4 |
| per actor: local number (-1 is the player, or something she holds, told apart by the section number), section, bone count, first channel | 16 |
| per bone: rest matrix, rotation only | 64 |
| light count, first channel, 24 bytes per light | 8 + |
| custom channel count, first channel | 8 |
| camera count, first channel of each | 4 + |
| trigger unit, trigger count, per trigger id and channel | 8 + |
| one unused int | 4 |
| per actor, when the header size leaves room: end place, end rotation, end unit | 28 |

Channels: 9 per anchor, `bones * 14 + 3` per actor, 10 per light, 16 per camera, 1 per trigger and custom value. The numbers have no gaps; `scene_dump.py` stops when they do.

### Frames

A packet is size, frame number, channel entries, subtitle length, subtitle, zeros up to 16 bytes. Packets follow the header without a gap. The last one has frame number -1.

Channel entries are run-length coded. A channel whose run is over stores a `u32`: low 28 bits length, high 4 bits "varies". Then:

- does not vary: one float for the whole run, nothing in later frames;
- varies: one float in this frame and in every later frame of the run.

The game's files use a constant run for three or more equal values and a varying run for everything between. With that rule `scene_pack.py` reproduces the four scenes tried byte for byte.

### A bone

Bone `b` of an actor starts at `first + 14 * b + 3`: scale (3), rotation as angles (3), place relative to the parent (3), flags (1), 4 not decoded. Flag 1: undo the parent's scale. Flag 2: not relative to the parent. Flag 4 is set on most bones, meaning unknown.

The place is in the parent's own axes. The model's segment places are not turned, so `rest rotation of the parent * place` is what compares with them.

## How the game applies it (analysis)

1. The script object starts the stream. Nothing moves until every actor has an instance or a loaded object (`0x117550`). While eight streams run, sounds included, the game stops the least important one and leaves the new one in state 1 (`+0x88`), out of which nothing takes it (`0x2D6DD0`); it has to be stopped and asked for again (local: 49:1 right after 49:0).
2. On the first frame (`0x118670`) missing actors are created, and for each actor a table is built from model segment to scene bone, by bone id (`0x1153a0`).
3. Every frame (`0x113ef0`), for every segment: the scene's scale, rotation and place replace the model's own. A segment without a scene bone is not written: what it shows then was not looked at in the game. Segments past the animated count follow their parent.

When an actor's first bone id is negative (props), step 2 matches by position in the list instead.

Point 3 is the important one: **the scene brings its own bone lengths**. It was made for one skeleton, and nothing adapts it to another. Arms and legs are the same in all men, faces are not.

The ids are the one resource of type 0 in the scene's `.drm`, which is often but not always the second.

### Does a model fit? (local)

`scene_fit.py` compares the first frame with the model, joint by joint:

- **off**: the scene puts the joint more than 0.5 units from the model's own place. Places over 50 units from the parent, and joints directly below the root, are not compared.
- **left**: joints of the model that the scene does not hold.
- **lacks**: joints of the scene that the model does not have.

`scene_check.py` measured 320 actors with 10 bones or more that are placed in a level, in all 149 scenes with actors. 319 have 0 to 34 joints off. One has 67: actor 10741 of 49:3. So the limit is 50, halfway. 254 of the 320 share more than 50 joints with their scene; the other 66 (props, animals) cannot reach the limit, so for them the check says nothing.

The mod uses only the limit: an actor beyond it keeps the joint places of its own model, and only the turning comes from the scene.

`scene_check.py` also names, for an actor beyond the limit, the object it was probably animated for: of the objects that share at least 9 of 10 joints with the scene, counted from both sides, the one with the fewest joints off wins; on a tie one that is placed in the level, then the lowest number. Without the 9 of 10 a piece of cloth would win, having nothing to be off. For 49:3 three objects tie with 8 off: `scavenger_melee_cine` (790), `scavenger_nikolai` (791) and `scavenger_lieutenant` (1710). The last one is placed in `mountain_climb`, so it wins. This tells what a scene was made with, not who belongs in it: the story's man there is 985, see the worked example.

To look at in the game: 33:5 `qt_bossfight_stumblepistol` leaves 76 of the 156 joints of the boss (actor 11022) alone, most of the face among them, and 47:1 `chaosbeach_test2` leaves 18 alone of actor 10667, whose object lacks 69 of the scene's 147. All others leave 5 or fewer.

### Actors the scene leaves out (local)

An actor is not created when the save holds a later state of it (`HasSavedIntro`, `0x2962b0`): in 49:0 a body and an arrow were missing for a player past that point. `IntroduceInstance` `0x2f7880` with force creates it anyway. Object component flag `0x400` (`+0x38`) then keeps it out of the save, and skeleton `+0x38` removes it with the scene.

### What a script changes on an actor (local)

A scene file moves bones only. Wounds, clothes and hidden parts are set by the level's script, so an actor of a scene that starts without its script looks wrong. The parts of a mesh are **draw groups**, up to 64, and a set bit hides one:

| What | Where |
|---|---|
| Hidden groups of an instance | mesh component `+0x20` (`0xdd6490` + index * `0x40`), 64 bits |
| Mask put in its place | drawable `+0x50` (`0xc825d0` + index * `0x110`), used when the byte `+0x4c` is set |

Example: the mesh of the man Lara shoots before 49:2 (actor 10831) has two heads, bit 0 whole and bit 1 with the bullet wound. Script nodes of `mountain_climb` hide the wounded one when he is born, and swap them at the shot. A watcher's game ran no shot, so his man had a whole face. The mod sends the mask of every actor from the acting player's game (`scene_looks.cpp`).

Scripts change more than that. Found in the script nodes of all levels, and carried by the mod unless noted:

| What | Where |
|---|---|
| Swapped material | mesh instance (drawable `+0x48`, or the current of its list): per part `0x70` bytes from `+0xc`, the current material first. The mesh's own: `0x50` bytes per part from header `+0x74`, material at `+0x38`. The id field in a material's data is 0 at run time; ids stand only in the table of loaded materials (`0x1cdcde8`, size `0x1cdcdf4`: next, id, material) |
| Dirt, blood, water | X and Y of the bone constants, drawable `+0x3c` |
| Lara's clothes | outfit manager: request `0x348b20` with number, state and version for scenes. `mountain_climb` puts the version for scenes on at 49:1 and takes it off again |
| Picture colour, hair look, placed effects, another model | not carried: [why](../progress/shared-world.md#not-carried-into-a-scene-the-mod-starts) |

Around 49:0 to 49:3 the scripts set only the wounded head at 49:2 and the clothes at 49:1. Blood and dirt on Lara come from play there, not from a script.

## The level around a scene (local)

A scene file moves actors only. Walls, crates and grass come from the level, and a level is cut into **stream layers**: named pieces, on or off, up to 127 per unit. The level's script switches them as the story goes on. A scene started at another point of the story plays among the wrong pieces: 49:0 had no crates behind Lara, because `Gate_Content` was off.

| What | Where |
|---|---|
| Layers on, ready, in memory | unit `+0xd0`, `+0xd4`, `+0xd8`: pointers to 128 bits, bit = layer + 1, bit 0 is the part that is always there |
| Unit data (level `+0x2c`; in the file the data resource with pointers at `0xdac` and `0xdbc`) | scenes: count `+0x74`, names `+0x80`. Layers: list `+0xdac` of `0x18` bytes (name, on by default `+4`), count `+0xdb4`. States: list `+0xdbc` of 8 bytes (state it builds on, action graph), count `+0xdc0` |
| Placed data (level `+0x30`) | objects: count `+0x14`, list `+0x18`; place `+0x10`, object id `+0x50`, unique id `+0x58`, layer `+0xb8`. Meshes: count `+0xb0`, list `+0xb4`; matrix at 0, mesh id `+0x4c`, layer `+0xb0` |
| Action graph in a file | counts of nodes and edges, then pointers to both. Node, 16 bytes: kind (`u16`), pointer to its values `+4`, made at all `+8` (0: switched off by the developers, the game leaves it out). Edge, 8 bytes: from, to, output, input |
| Layer switch in an action graph | node type 425: unit (`u16`), layer (`+4`); input 0 on, 1 off, 3 load, 4 unload, 5 hide |
| The same node in memory | run by `0x4afb10`: fired inputs `+0x14` as bits in that order, unit `+0x1c`, layer `+0x20` |
| Engine calls on `0x322e90` | on `0x322790`, off `0x322ba0`, hide (stays in memory) `0x323060`; done in the next frame |

Meshes are stored in the unit's own coordinates, while the running game shifts the unit: subtract that before comparing with Lara's place.

A checkpoint names a state, and the state's graph sets the layers for that point of the story. A state fits a scene when it has the layers of all the scene's actors on. That needs no knowledge about the single scene: it holds for 135 of 149 scenes. The other 14 have only part of their actors' layers on in the best state (`split` in `scene_check.py`). Three levels have no layers, and some have no states: there the pieces that are on by default count. 49:2 to 49:5 fit several states that differ in other layers. The tool then prefers the state that shows the actors of the scenes this one shares an actor with, then the one with the fewest changes; that can still be wrong.

Scripts also switch layers of neighbouring units, and bit 0 of them.

What is on in a level that began at a checkpoint (measured, runs of 2026-12-27): the layers that are on by default, then every switch a script made since, the state's graph among them. Nothing else changes them. So the pieces of the story can be checked without knowing a scene: `src/selftest/story.cpp` hears every switch and compares all loaded units.

A level that is left for a checkpoint (`0x318b10` names it, then the level change of kind 2) begins in its state. A level change of kind 4 keeps the pieces of the story before it, which is how 5:0 came to miss a rock.

An event of a script can have several outputs that lead to the same scene. In 49:2 output 0 of the man (he is there) and output 22 (he is shot) both do, and only 22 swaps his head for the wounded one. `tools/scene_story.py` takes the output that also changes looks.

The mod does not use the states. The player who starts a scene sends the layers that are on in their game, of all loaded units, and the others show the same ones until the scene is over. The states stand in for that player in the self-test.

Placed objects and what is drawn of them (local, runs of 2026-12-27 and 28):

- The order of a unit's placed objects is that of its file, so a bit per object means the same in every game. Scripts remove, hide, make and move them.
- Draw groups: `mesh component +0x20`, 64 bits, set = hidden. An object with a set of variants draws lots when it is made (`0x433c00`, `0x433c50`), so two games show different variants of the same crate until one is told.
- Ropes and cables belong to no object: they are drawn from one point to another, with a thickness and a material.
- 13 of 151 scene files name materials without naming all shader libraries those use. When the level that brought the library is dropped first, such a material keeps a pointer to freed memory, and the game crashes at `+0x234bc6`, `+0x234bc9` or `+0x229da3` as soon as it is drawn. See [the crash of 52:0](../progress/scene-library-crash.md).

### Actors that are placed nowhere (local)

39 actors in 16 scenes are in no level of the game, in no version of the archives checked. The start waits until each actor exists or its placed entry is found (`0x117550`), so such a scene does not start unless something was already born under that id (analysis, not tried): 9:4, 9:5, 27:8, 34:0, 38:0, 60:0, 61:2, 68:0, 74:0, 74:2, 75:0, 75:1, 80:1, 130:0 to 130:2. `scene_check.py` lists them with the objects that would fit; for the actor of 130:1 there is none. Unit 130 is a multiplayer level.

### Checking another scene

1. `scene_check.py <game> --scene <name>`: do the models fit, is every actor placed, does a state show them all?
2. `run.ps1 -Slot N -Level <level> -Scene <number> -Set scene`: plays only this scene, behind the other windows and without sound. The step fails when an actor is missing, the scene stands among other pieces than it was made for, or the own ones do not come back; `scene_compare.py` checks the bones.
3. Look at `local-tmp/runs/<time>/shots/`, one picture every two seconds, for what no number shows: things that float, a missing cover, a wrong time of day. Look at the pictures just before and after the scene too: that is where Lara fell through a missing floor.

Before calling something a fault of the mod, check what the file says:

- **Is Lara in it?** `scene_dump.py` lists the actors, Lara is a `-1` with 179 bones. 49:4 (`molotov_house`) has none: it runs in the background while the player stays in the level. The game's own test is `IsCinematicDirectingPlayer` (`0x115be0`). The mod borrows level pieces only for scenes with Lara, because the others would lose the ground she stands on.
- **Is it used?** 49:5 (`firstblood2_e3edit`) is a cut for a demo: at its end the game goes to the main menu. 49:3 is not the scene the story shows at that point, going by a recording of the normal game.
- **Is it the same without borrowed pieces?** The dark slab before the camera in 49:3 is.

## Worked example: the deformed man in scene 49:3

`tools/scene_fit.py` on the scenes of unit 49 (`mountain_climb`), bones more than 0.5 units from the model:

| Scene | File | Actor | `scavenger_vlad` | `scavenger_nikolai` |
|---|---|---|---|---|
| 49:1 | `mountainclimb_chaos` | 10977 | 3 of 148 | 69 of 146 |
| 49:2 | `firstblood2` | 10831 | 15 of 148 | 67 of 146 |
| 49:3 | `bad_scavenger` | 10741 | **67 of 146** | **8 of 146** |

The actor of 49:3 is an object 985, `scavenger_vlad`, in the running game. The scene was animated for the face of `scavenger_nikolai`: his head joint sits 3.3 units higher, and the joints of eyes, nose and mouth are placed from there. On the other face everything bound to the head joint moves up and the rest does not, which is the picture seen: hollow eyes, teeth below the chin.

The man himself is right: the level places him, and he wears the same mesh (`0x12eb5`) as the man Lara shoots before 49:2. So the mod leaves him there and puts his own joint places back (`src/core/scene_fit.cpp` has the rule, `src/features/scene_models.cpp` the engine side): as the scene's first frame is over it compares each actor with the model it wears in the running game, and beyond the limit it adds the difference to the scene's places of these joints, for every frame. Giving the role to another object was tried first. 790 and 791 have a face that fits, but it is a stranger with a wool hat; 1710 was not to be seen at all (run `20261224-162308`).

In the running game the rest matrices of an actor (`+0x10` of its entry) are the inverse of those in the file.
