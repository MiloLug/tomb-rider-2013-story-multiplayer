# Placed NPCs, kills and a main-menu hang (live session, 2026-12-15)

One solo play session of about 17 minutes with a temporary Dev build (20261215-1529) that logged every listener death, every replay outcome, XP and the kill counter, and a census of all NPCs (id, object id, flags, position, hp) every 30 s and around kills and reloads. That logging has been removed again; areas `ac_forest`, `ac_bunker`, `ac_main`, `connector_acmain_to_mountainclimb_a`, `mountain_climb`. Raw logs and a memory dump of the hung game: `local-tmp/runs/hang-20261215/`. Label **observed** = seen in this run; **analysis** = read in the code or the dump without further runs; everything else is **unverified**.

## NPC identity

- **observed**: no NPC with `introUniqueID` below `0x40000000` (a level-placed id) appeared in any of 48 censuses (228 NPC rows, 13 object ids, up to 14 NPCs at once). Every NPC, including the human enemies of `mountain_climb` (object ids 300, 301) and the animals of `ac_forest` (146, 173), had a runtime id. With placed-only sharing, none of the 18 kills of this session would have been sent.
- **observed**: runtime ids rise monotonically through the session (`1073743839` in `ac_main` to `1073744345` in `mountain_climb`) and a checkpoint reload does not reset them.
- **unverified**: whether any area has placed NPCs (a hunting camp, a later chapter, scripted bosses).

## Listener coverage

- **observed**: the fake `PlayerActionListener` saw 18 of 18 kills (the Lara kill counter rose by 1 after each), and also the death of the player (`dtype 6`, class `player`, filtered). Damage types seen: 1, 2, -1, 15, 16, 17, 21. Types 1, 15, 16, 17 follow a `shot counter` increment within 0.5 s; types 2, -1 and 21 do not (melee, finisher or non-weapon kills).
- **observed**: kills of object 835 (hp 200, `dtype 21`) gave 0 XP; kills of 201 and 204 gave +10 XP; kills of 300 and 301 gave +15 XP. XP also rose between kills (+20 to +400 at a time) from sources other than kills.

## Reload

- **observed**: after a death and checkpoint reload the Lara kill counter and XP went back to the checkpoint values (`kills 19 -> 17`, `xp 3270 -> 3240`). A replayed kill therefore earns its XP and kill credit again.
- **observed**: the first NPC census after a reload (0 s and 2 s) showed 0 or 1 NPCs; whether the enemies come back with the same ids after a reload was not seen (the game hung 2 s after the second reload).

## Creating and moving NPCs (single-computer runs, 2026-12-23)

- **observed**: `BirthInstance` (`0x48DDC0`) with a null intro creates NPCs of objects 300 (human) and 146. Object 146 was not loaded; `LoadObject` (`0x1CFAE0`) had it ready after 125 ms.
- **observed**: a human is two instances. The created one is a holder without the NPC flag; its NPC section has the next id and points to the holder at instance `+0x60`.
- **observed**: `Instance::MovePosition` (`0x2F96C0`) moves a live NPC while its AI runs. Small steps toward a place behind rock are undone every frame by the game's own movement, so an enemy held up like that has to be placed there in one step.
- **observed**: an NPC pulled over a cliff edge falls and slides like one that walked there.

## Main-menu hang

- **observed**: after death (`15:51:55`), checkpoint reload (`15:52:00`), pause and "go to main menu" the game stopped responding. The main thread (the same thread that runs the mod's tick and engine updates) ran at 100% CPU. A first death and reload at `15:47:10` caused no hang, but no menu was opened after it. The game's own log ends with `Player object RemRef laracroft 4 => 3 => 2 => 1` at `15:52:06`.
- **analysis** (live thread samples and the dump): the spinning instruction is in `cdc::Heap::Free` (RVA `0x2e75b5`), reached from `GameHeapAllocator::Free`, the `PCDX11Texture` scalar deleting destructor, `CommonRenderDevice::ResolveDeferredReleases`, `PCDX11RenderDevice::BeginFrame`, `RenderG2_BeginScene`. It is the bin-insertion walk at the end of `Free` (`do { if (size(p) <= n) break; p = p->fd } while (p != head)`), inserting a 0x510-byte chunk.
- **analysis** (dump): of 77 bins only one is broken. In the bin whose head is at absolute address `0xd017c8` (exe loaded at `0x80000`), the free chunk at `0x1ecd4808` (size `0x530`) has `fd = 0x18ece388`, a 0x7e0-byte chunk that sits in another bin (its `bk` is `0x1b70f678`, a member of the head at `0xd01820`). The walk follows that link into the other bin's circular list and never reaches its own head. The chunk contents after `fd` and `bk` are old object data (floats, a self pointer), so it is a freed chunk with a stale or overwritten forward link, which is what a double free or a write into freed memory leaves.
- **analysis**: nothing of the mod is in the damaged structures. `faultrep.dll` (base `0x6bff0000`) is not on the spinning thread's stack. The only reference to the mod's listener object in the whole dump is slot 2 of the game's listener array (`PlayerActionDispatcher::s_actionListenerArray`, 3 entries, the array lives in the game heap and is not damaged as far as the walk showed). The mod's own code allocates from the game heap only for puppet models (`models.cpp`, not active in a solo session); the listener registration allocates inside the game's `RegisterListener`.
- **unverified**: who wrote the bad link, and whether the hang happens without the mod. The test that decides it is the same sequence (die, reload, pause, main menu) with the mod DLL removed, then with the Release DLL.

## Method notes

- Bin heads of `cdc::Heap` are an array in the exe's data (`av_`), 8 bytes apart; a chunk's `fd` is at `+8` and `bk` at `+12`. A consistency walk (`fd->bk == self` for every chunk of every bin) finds the break in one pass.
- `comsvcs.dll MiniDump <pid> <file> full` writes a readable dump of the 32-bit game from a 64-bit shell; the file's access list excludes the user, so `icacls <file> /grant <user>:(R)` is needed before reading it.
