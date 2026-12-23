# Scene (cutscene) files, models and bone ids

How a cutscene is stored, how the game applies it to its actors, and how to read and write it. Checked on this install, 2026-12-23, Steam build 9573671. Evidence labels: [README](README.md#evidence-labels).

## Tools

All need only Python's standard library and read the game folder without changing it.

| Tool | Does |
|---|---|
| `tools/tr_files.py <game> list\|extract\|drm\|model\|scene <name>` | finds and copies files, lists a `.drm`, prints a model's bones, prints a scene's actor and bone ids. Also holds `pack_blocks`, the reverse of `unpack_blocks` |
| `tools/scene_dump.py <game> [scene]` | checks all scenes, or decodes one into `<name>.json` and `<name>.f32` |
| `tools/scene_pack.py <game> <scene> --from DIR --out FILE.mul` | encodes the values back into a stream file; `--check` compares the result with the game's own file |
| `tools/scene_fit.py <game> <scene> [object ...]` | tells which object's model each actor was animated for |
| `tools/scene_compare.py <game> <bones.csv>` | compares a test run's live bones with the file |
| `tools/scene_layers.py <game> <scene> \| <level>:<number> \| <level> --level` | tells which level pieces a scene was made for; `--mask` prints them as the test's friend would send them, then 1 if Lara acts in the scene |

Decoded scenes are game data: keep them in `local-tmp/`, never in the repo.

## What goes where

| Thing | File | Why it matters |
|---|---|---|
| Movement of every actor, camera, triggers, subtitles, sound | `pc-w\cinstream\<name>.mul` | streamed, so sound and movement are cut into alternating pieces |
| Real actor ids and bone ids | resource in `pc-w\cinstream\<name>.drm` | the stream holds only local numbers |
| Scene number to name | level data: count at `+0x74`, list of names at `+0x80` | scripts name a scene by unit and number |
| Model of an actor | `pc-w\<object name>.drm`, resource type 12 | bones, parents, places, bone ids |
| Object number to name | `pc-w\objectlist.txt`, lines `number,name` | numbers in `patch3` differ from the other archives |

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
- Relocation table: five counts, then `count[0]` pairs (place of a pointer, its target), both inside the same data. The other four kinds point to other resources and are not decoded.

## Models (local)

In a mesh resource of kind `0x34`, the pointer at `0xC` leads to the segment list: count at `+8`, pointer to the segments at `+12`. A segment is `0x40` bytes: place relative to the parent at `+0x20`, parent number at `+0x38`. Right after the last segment comes the bone id map: count, capacity, pointer, then pairs of `u16` (bone id, segment number).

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

1. The script object starts the stream. Nothing moves until every actor has an instance or a loaded object (`0x117550`).
2. On the first frame (`0x118670`) missing actors are created, and for each actor a table is built from model segment to scene bone, by bone id (`0x1153a0`).
3. Every frame (`0x113ef0`), for every segment: the scene's scale, rotation and place replace the model's own. A segment without a scene bone keeps its parent's position. Segments past the animated count follow their parent.

Point 3 is the important one: **the scene brings its own bone lengths**. It was made for one skeleton, and nothing adapts it to another. Arms and legs are the same in all men, faces are not.

### Actors the scene leaves out (local)

An actor is not created when the save holds a later state of it (`HasSavedIntro`, `0x2962b0`): in 49:0 a body and an arrow were missing for a player past that point. `IntroduceInstance` `0x2f7880` with force creates it anyway. Object component flag `0x400` (`+0x38`) then keeps it out of the save, and skeleton `+0x38` removes it with the scene.

## The level around a scene (local)

A scene file moves actors only. Walls, crates and grass come from the level, and a level is cut into **stream layers**: named pieces, on or off, up to 127 per unit. The level's script switches them as the story goes on. A scene started at another point of the story plays among the wrong pieces: 49:0 had no crates behind Lara, because `Gate_Content` was off.

| What | Where |
|---|---|
| Layers on, ready, in memory | unit `+0xd0`, `+0xd4`, `+0xd8`: pointers to 128 bits, bit = layer + 1, bit 0 is the part that is always there |
| Unit data (level `+0x2c`; in the file the data resource with pointers at `0xdac` and `0xdbc`) | scenes: count `+0x74`, names `+0x80`. Layers: list `+0xdac` of `0x18` bytes (name, on by default `+4`), count `+0xdb4`. States: list `+0xdbc` of 8 bytes (state it builds on, action graph), count `+0xdc0` |
| Placed data (level `+0x30`) | objects: count `+0x14`, list `+0x18`; place `+0x10`, object id `+0x50`, unique id `+0x58`, layer `+0xb8`. Meshes: count `+0xb0`, list `+0xb4`; matrix at 0, mesh id `+0x4c`, layer `+0xb0` |
| Layer switch in an action graph | node type 425: unit (`u16`), layer (`+4`); input 0 on, 1 off, 3 load, 4 unload, 5 hide |
| Engine calls on `0x322e90` | on `0x322790`, off `0x322ba0`, hide (stays in memory) `0x323060`; done in the next frame |

Meshes are stored in the unit's own coordinates, while the running game shifts the unit: subtract that before comparing with Lara's place.

A checkpoint names a state, and the state's graph sets the layers for that point of the story. A state fits a scene when it has the layers of all the scene's actors on. That needs no knowledge about the single scene: over the 60 level names found in the scene files it holds for 129 of 146 scenes. The other 17 have only part of their actors' layers on in the best state. Four scenes have unusual actor lists and could not be read, nor could five names: three levels without a layer list (one of them listed twice) and `unknown`; and 49:2 to 49:5 fit several states that differ in other layers, so the tool's first choice can be wrong there.

The mod does not use the states. The player who starts a scene sends the layers that are on in their game, and the others show the same ones until the scene is over. The states stand in for that player in the self-test.

### Checking another scene

1. `scene_layers.py <game> <level> --level`: does a state fit all actors?
2. `run.ps1 -Slot N -Level <level> -Scene <number> -Set scene`: plays only this scene, behind the other windows and without sound. The step fails when an actor is missing, the friend's pieces are not shown, or the own ones do not come back; `scene_compare.py` checks the bones.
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
| 49:2 | `firstblood2` | 10831 | 12 of 148 | 67 of 146 |
| 49:3 | `bad_scavenger` | 10741 | **67 of 146** | **7 of 146** |

The actor of 49:3 is an object 985, `scavenger_vlad`, in the running game. The scene was animated for the face of `scavenger_nikolai`: his head joint sits 3.3 units higher, and the joints of eyes, nose and mouth are placed from there. On the other face everything bound to the head joint moves up and the rest does not, which is the picture seen: hollow eyes, teeth below the chin.
