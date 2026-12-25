# Co-op prototype: how it works

Latest extension: [shared enemies, scenes and story items](../progress/shared-world.md) (`kProtocol` 12). Before it: [remote models and animation](../progress/remote-models-animation.md). Control and state packets are **184 bytes** (24-byte link header plus 160-byte snapshot); separate pose chunks are **1140 bytes**. Player telemetry runs at 10 Hz and skeletal capture at up to 20 Hz. Shared saves are not implemented.

Current transport extension: `peers.cpp` owns three independent links per local player. It routes packets by Steam ID, refuses additional peers at capacity and retains invitation rejection history across slot reuse. The UI lists each link and accepts/dismisses the first displayed invitation; F8 without an invitation disconnects all links. `steam.cpp` queues up to 16 distinct friend requests per callback burst. There is no host, common roster or forwarding: a four-player transport test requires six pairwise connections. See [multi-peer progress](../progress/multi-peer.md) for checks and the remaining story-co-op work. The link wire format below remains unchanged.

How the code in `src/` attaches to the game, which thread runs what, and why each choice was made. Player install and keys: [src/README.md](../../src/README.md). Game facts behind the offsets: [tr2013-modding-knowledge](../tr2013-modding-knowledge/README.md). Test state: [progress](../progress/README.md).

## Attach points

No executable instructions are patched. The mod attaches through an import, method tables, guarded memory reads and a native engine update callback. Only mod-created visual instances receive model/pose writes.

| Point | How | Why |
|---|---|---|
| Load | The DLL is named `faultrep.dll` and sits beside `TombRaider.exe`. The game imports `faultrep.dll` statically, so Windows maps the game-folder copy. `proxy.cpp` loads the system `faultrep.dll` from the system directory and forwards its 18 exports (2 by ordinal) with a bare jump, which needs no signatures. | Windows applies the `AcGenral` compatibility shim to `TombRaider.exe`; it loads the system `version.dll`, `winmm.dll` and `msacm32.dll` before the game's imports bind, so proxies with those names are never loaded. `faultrep.dll` is a static import the shim does not take. |
| Tick | `DllMain` swaps the game's import-table entry for `SteamAPI_RunCallbacks`. The replacement calls the original, then `mod::Tick`. | The tick runs on the thread the game pumps Steam callbacks on, so every Steam call is on the right thread, and it starts only after the game has initialised Steam. |
| Drawing | `overlay.cpp` creates a throwaway Direct3D 11 device and swap chain on a hidden window and replaces slot 8 (`Present`) of the `IDXGISwapChain` method table. The table is shared by the swap chains of the process, so the game's `Present` calls go through the hook. | No inline detour. The back buffer is taken and released on each call, so a resolution change needs no extra hook. |
| Script and update hooks | `engine::SwapSlot` replaces single function pointers in the exe's read-only data: scene start registration, the question whether a scene's actors are ready, three prompt nodes, the ability node, the removal callback, and start, release and cancel of collision meshes. Each expected value and entry point is checked first; on another exe the feature stays off. | No code bytes change. |
| Game state | `game.cpp` reads the local player's shot counter with `ReadProcessMemory` on its own process. An exe check (PE timestamp, image size, the 6 bytes of the counter increment) gates it. | Game pointers go stale across level loads; a failed read means "not firing" instead of a crash. On another exe build only shot detection switches off. |

## Threads and data flow

Current extension (2026-12-15): protocol v3 adds `models.cpp`, `animation.cpp` and `animation_capture.cpp`. A native GameShell callback creates/removes visual instances; a locked mailbox separates it from Steam callbacks. Puppet-only drawable vtables apply received skeletal matrices before rendering, without running a remote Player state machine. Channel 8 streams bounded pose chunks at up to 20 Hz, independently of control/state packets on channel 7. See [remote models and animation](../progress/remote-models-animation.md) for verified layouts, live capture evidence and remaining runtime tests.

Puppets use independent DX11 render instances of the mesh of the friend's [costume](#costumes); Lara's default Object mesh alone produced placeholder geometry. Bone constants are copied by value into native allocations. Skeleton preparation is synchronous for puppets. Legacy physics initialization adds these assets to the trigger tracker, so the mod detaches them. A verified game removal callback table entry also filters only mod-owned salted handles, because that callback otherwise assumes every Lara asset has a Player controller even after component teardown. Both failure paths were identified in crash dumps. Build 0124 passed the user's local appearance/animation/removal test; this does not establish synchronized gameplay or saves.

- Game thread (`SteamAPI_RunCallbacks`): keys, Steam reads and sends, link state, shot detection, panel text. Keys are polled with `GetAsyncKeyState`, only while the game window is in the foreground.
- Render thread (`Present`): draws the panel. It is a different thread from the tick (seen in the log).
- The tick publishes a panel snapshot under a lock with a version number; `Present` copies it only when the version changes. GDI renders the text into a small bitmap (so any Steam name draws with the system font fallback), which is converted to the back buffer format and copied onto the back buffer at 16, 16. RGBA8, BGRA8 (and their sRGB forms) and R10G10B10A2 are converted; a multisampled or other back buffer is logged and gets no panel.

## Steam

- The mod calls the flat C exports of the game's own `steam_api.dll`, resolved with `GetProcAddress`; no SDK files are vendored. Interface versions: `SteamUser019`, `SteamUtils009`, `SteamFriends015`, `SteamNetworking005`. Signatures and struct layouts follow Steamworks SDK 1.42.
- Incoming session requests (`P2PSessionRequest_t`, callback id 1202) arrive through a callback object built by hand for `SteamAPI_RegisterCallback`: method table at offset 0, `uint8` flags at 4, `int` id at 8, and a table of 3 `__thiscall` slots with `Run(param)` in slot 1. MSVC, which built `steam_api.dll`, orders the two `Run` overloads the reverse of their declaration; a C++ class compiled by Zig would not match.
- Transport: the old `ISteamNetworking` P2P API: channel 7 packets, channel 8 pose chunks (unreliable), channel 9 world events (reliable), channel 10 enemy lists (unreliable). The game reads no Steam P2P channel and registers no session-request callback ([steam-and-eos.md](../p2p-knowledge/steam-and-eos.md)). Call and state packets go unreliable; hang-up goes reliable. Relay stays allowed: Steam picks direct or relay, and `GetP2PSessionState` reports which.
- Only Steam friends can ring: session requests and packets from anyone else are dropped.
- The game's `steam_api.dll` exports no `ISteamNetworkingMessages` functions; reaching that interface through the client is unprobed ([steam-and-eos.md](../p2p-knowledge/steam-and-eos.md)).

## Link protocol

`link.cpp` holds the packet format and connection states and makes no Windows or Steam calls, so `tests/link_test.cpp` runs it with two in-memory peers.

- Packet, 184 bytes: a 24-byte header (magic, protocol version, type (call, state, hang up), firing flag, sequence, timestamp, echo of the peer's last timestamp, and how long that echo waited here, so the peer's tick interval does not inflate the ping) followed by the 160-byte player snapshot.
- States: idle, calling, ringing, connected, lost, no answer. One side calls, the other accepts.
- Timing: a packet every 100 ms and on each change of the firing flag; lost after 3 s without packets, recovering when packets resume; a call gives up after 60 s. A dismissed caller stays muted until 60 s after its calls stop.
- A packet with a wrong magic, size or sender is dropped. A different protocol version from the chosen friend shows as "friend runs another mod version". Any layout change bumps `kProtocol`; the build id does not take part in the check, so two builds of the same protocol interoperate.

## Shared world

Each game keeps simulating its own world; the mod aligns the parts the players meet. The pure modules (`src/core/`) make no Windows calls and are tested with simulated machines (`tests/world_test.cpp`, `tests/scene_test.cpp`). The engine side runs in the game's update callback, which was seen on the same thread as the tick; on another thread the engine side switches itself off. Results and open questions: [shared-world.md](../progress/shared-world.md).

| Files | Role |
|---|---|
| `world.h/.cpp` | Wire format, which game decides in an area, pairing of enemies, deaths, story item set |
| `npcs.h/.cpp` | Reads the local enemies, moves, hurts, kills, creates and removes them |
| `scene.h/.cpp` | When a scene waits, starts, and who acts |
| `scenes.h/.cpp` | Holds the script's start call, keeps Lara before the spot, carries out what `SceneGate` decides |
| `forced_scene.h/.cpp` | Starts a scene the player's own script did not ask for, loads and adds its actors, ends it |
| `scene_fit.h/.cpp`, `scene_models.h/.cpp` | Measures whether a scene was made for the model an actor wears; if not, the actor keeps its own joint places |
| `scene_looks.h/.cpp` | Sends which parts of each actor the acting player's level script hides, shows them so in the watcher's scene, and undoes it afterwards |
| `level_pieces.h/.cpp` | Borrows the acting player's level pieces for a scene, returns them, keeps them out of the save |
| `scene_input.h/.cpp` | Sends the acting player's inputs and feeds them to the watcher's Lara, prompts and struggles |
| `costume.h`, `costumes.h/.cpp` | What each player's Lara wears, and the loading of friends' costumes |
| `mesh_users.h`, `mesh_repair.h/.cpp` | Counts the users of collision meshes, so that one a level names twice is freed once ([why](../progress/level-change-crash.md)) |
| `items.h/.cpp` | Watches and grants story items and script-given abilities |
| `engine.h/.cpp` | Guarded reads, instance walk, slot swap, engine calls used by several features |
| `input.h/.cpp` | The controller object: taking it over, setting actions |

- **Enemies.** Ids are local counters, so games match enemies by type and place. The first game in an area claims it and sends its list on channel 10 (unreliable, every 100 ms, up to 24 entries per part). An empty list is still a claim. Of two claims the lowest Steam ID wins; 3 s of silence ends one. A paused or dead player's game does not decide. The other games pair their own enemies instead of replacing them, so their level scripts still see their enemies die. AI stays on everywhere, because the deciding game has no second Lara to attack.
- **Damage.** A health drop the mod did not cause goes to the deciding game on channel 9 (reliable). Deaths use the game's damage path with the local Lara as attacker, so each player gets the credit and a body to loot. Death records stay for the session, so a new deciding game or a reloaded player agrees on who is dead. After a reload with no friend in the area, the deaths since the checkpoint are forgotten. A kill is told again every 3 s while the deciding game still lists the enemy alive.
- **When another game starts to decide.** Every game numbers its own hits, and each enemy list carries a table (`HitMark`): up to which number of each player the health in it contains the hits. A game that takes over keeps the table of the last list it applied. The others compare it with their own latest hits and tell the missing ones again, so a hit around the change counts once ([limits](../progress/shared-world.md#limits)). A hit whose number the table already covers is ignored: Steam can deliver it after a gap, when it was told again. A game without a mark for a player has enemies from its own save; it is told only the hits made since the two connected. A reload empties the table, so the others tell their hits again.
- **Dead or only its neighbour.** Enemies are matched by type and place, so a death on record can fit a living enemy nearby. A game that pairs its living enemy says so once (`AliveEvent`), and a record older than that kills nobody. It says nothing for the first 6 s when one of its own records may still kill that enemy: after two players reload, the third one's kill has to count again. A record of a death that also happened in the deciding game (`DeathEvent::open` is 0) does not count there, because that game still lists this enemy alive. It also says nothing for those 6 s when an enemy it killed, alive in the deciding game, lay nearer to the listed one than its own: two players apart can each kill another one of a group, and the two left over are not the same. A death that was just told waits 5 s before it kills, so that this word can come first. The game that made the kill creates no copy of that enemy meanwhile. Survivors are not counted, because scripts create enemies one at a time.
- **Which kills a reload undoes.** Those since the last checkpoint or save. A second save at the same camp keeps the checkpoint's number, so the time of the kept save is read too (`CaptureInfo::savedAt`); it stays on this computer.
- **Scenes.** Level scripts start scenes through one native function, registered by a type init method whose pointer lies in read-only data. The mod swaps that pointer before the game registers its types. A held call keeps a counted reference to the scene and tells the script it succeeded; the script then waits for the scene as usual, so a held start is always released, or dropped when the player dies or play stops for a load.
- **Scenes that leave the players free.** A scene that directs neither Lara nor the camera is an event she can walk through (`Cast::open`; three in the game, for example 49:4). Which kind it is stands in the scene's own data, so the watching game loads the scene without playing it as soon as the friend's start arrives (`forced::Prepare`), up to 3 s before it begins. Until that is read her controls are off and she is not moved. In an open scene she keeps her controls and her place, friend models, poses and enemies go on, and a scene anyone asks for meanwhile is held and gathers the players after the event. It also waits while a friend who can come still acts in another scene, because that game would drop the start. No event of this kind loops in its file, so its end comes by itself. Its actors are in the enemy lists with the flag of a scene actor (`kNpcSceneActor`); nobody makes copies of those. When an open event follows a cutscene without a break, the watching game reads the new scene too and frees the player. A friend who is already free stays free, also when the acting player gets into a cutscene that is not held. A script can still take the walking away; the acting game reads that from the walking action (`engine::WalkingLocked`) and tells it with every `playing` message and at once when it changes (`SceneEvent::locked`). While it is set the others watch.
- **Starting a scene the script did not ask for.** Loading and playing are separate steps (`ForcedStart`). It is played only when it is read and buffered and its actors and level pieces are there, because a scene that already plays cannot wait: refused at its first frame, it reads all later frames from the wrong place. When the own copy has not begun 14 s after the friend's start (`kSceneNoShowMs`), the player gets the controls back, however long the friend's scene goes on.
- **Level pieces of a scene.** A scene the watcher's script did not ask for belongs to another point of the story, where other pieces of the level are shown. The acting game sends its pieces for the scene's unit, the watcher shows the same ones (`LayerLoan`) and returns to its own afterwards. The game may save meanwhile, even within one frame, so no request is held back: the save copy in memory gets the own pieces on the next frame and is written again. Objects of borrowed pieces are marked as not to be saved.
- **Looks of a scene's actors.** The acting game sends each actor's hidden draw groups as the scene begins, on every change and once a second (`LooksEvent`). They are applied only in a scene the mod started, because there no script of the watcher's game sets them, and only on the same model of the same object. `LookLoan` remembers the bits it changed, so the actor gets those back and keeps what the own script changed meanwhile; only a change to exactly the lent state goes unnoticed. If the own script asks for the running scene after all, the looks go back at once and that script decides. Sections of a prop that draw by the mesh's own mask are left out, because the engine writes that mask into the save. Lara is not part of it.
- **Watching.** The acting game sends its action states on channel 9. The watching game switches its controller's own input source off and the network source on. Script button prompts read the device directly, so three script node methods are wrapped as well. The struggle meter is copied, because mashing depends on the frame rate.
- **Items.** Only types that are listed as story items, and that the player had none of, are shared. A player's own things are sent to each new link and forgotten when the loaded save does not hold them; a friend's entries go with the link.

## Costumes

`core/costume.h` holds the choice and the bookkeeping of loads, `features/costumes.cpp` the engine side, `models.cpp` puts the mesh on.

- **What is sent.** `CostumeEvent` on channel 9: the object that holds the costume's mesh, how worn it is, the hidden draw groups, and dirt, blood and water per bone. It goes out on a change, at most every 500 ms, and to every new link. The object is sent and not the costume's number, because the number depends on the DLC a game has. Costumes also have a version for scenes, which level scripts put on; the one for play is sent.
- **Which one is shown** (`costume::Choose`). The friend's, when this game has it, this player owns it and 400 MB of address space are free. Otherwise the standard one in the friend's state, down to 200 MB. Otherwise the one the local Lara wears, which costs nothing. Loads that still run count as 106 MB each, the size of the largest costume. Whether it is owned is asked the way the game asks before it puts on the costume of a save. A friend who has not told a costume for 3 s gets the standard one.
- **Loading.** Each costume is a counted load of its own, also when Lara wears the same, so her changing cannot take the mesh away from a friend's model. `Wardrobe` releases one 10 s after the last model that needed it. One that is not there after 10 s is not tried again in the session, and used if it still arrives. Until a new one is there the model keeps the old one.
- **Putting it on.** The mesh of Lara's own object is a placeholder. The mod replaces it with a new instance of the costume's mesh; a change of costume makes a new model. The game marks which passes draw skin and hair at birth, so `0x2FE2A0` is called again for the new instance. Dirt, blood and water are the X and Y of the bone constants.
- **Cutscenes** need nothing: every game plays its own copy with its own Lara, and friends' models are hidden.

## Weapons, tools and hair

`features/attachments.cpp` lists, makes and places them, `features/hair.cpp` gives each friend's hair a simulation, `features/loads.cpp` loads the objects, `features/visual.cpp` makes instances of the private family.

- **What is sent.** `GearEvent` on channel 9: up to 16 things that hang on the sender's Lara and are visible, each with object, model, hidden draw groups and link. A thing can hang on an earlier one, as an arrow on the bow. Sent on a change, at most every 100 ms, and to every new link. Weapon upgrades are draw groups, so they come along.
- **Links** are copied as the engine has them: a bone, a marker by number, or a marker by its place in the model's list (`LinkKind`), on both sides. Holstering moves a weapon to another marker. The engine takes the number of a bone unchecked, so the receiver checks it against both skeletons.
- **What is refused** (`Harmless`): players, enemies, vehicles, objects that wear costumes and objects switched off at run time. The game does more at their birth and removal than for a thing, and an object that is switched off crashes it.
- **Drawing.** Between draws the engine hangs a thing on the friend model's rest pose. The draw hook therefore puts the shown pose on the friend, runs the engine's own link step (`0x2F99F0`) on the thing, then draws. Meshes without a skin ignore the bone matrices and take the matrix given to the draw call, so the hook passes the new one. The pose is smoothed once per update, or a thing would be drawn at another pose than the hand that holds it.
- **Hair** is one more thing on her, made of simulated strands. Its simulation belongs to the mesh, so two instances share it: the second is not simulated and is drawn at the first one's place. `hair.cpp` makes a second set of that data with the engine's own function and puts it into the mesh only while a friend's hair is drawn. The reset counter is a global one, swapped in the same way: hair starts anew after a jump of 100 units or half a second unseen. A simulation is made in the update, takes 43 ms, and is freed 10 s after the friend was last there, because models go and come with every scene. The engine's own destructor is not used: it also destroys buffers that all hair shares, and the render thread uses them. The engine makes the hair collide with the local Lara's body; the mod writes the same shapes on the friend's bones.
- **Plain hair.** Every Lara has draw groups for both kinds, and the engine hides the wrong ones on the player only. `HiddenBy` does it for friends, by this player's setting, and the sender leaves these groups out of its costume, or its own setting would come along.
- **Loading** as for costumes, down to 200 MB of free address space. Loads of both count against the same space.

## Solid friends

- **When.** `models::Solid` (`model_state.h`): a model turns solid once it is 70 units from Lara, and passable when either of them moved over 150 units at once, or while either climbs, struggles, is in a scripted move, in a scene or dead. Two players who run at each other stop too late, because each hears of the other with a delay; the shown model is then held 37 units from Lara, where the models touch, on the side it came from, until the friend is back on that side. It turns passable and follows once the friend is past her and 37 units off her line, so she can step round, or 150 units away. The friend tells this with the snapshot flags `Busy`, `InScene` and `Dead`; `Busy` comes from the ledge, pole, rope or ladder she hangs on (`capture.cpp`; balance beams and cover do not count, she is on her feet there) and from `scenes::Busy`.
- **Walking.** `DisableNoCollide` (`0x12EB40`) alone does not stop Lara. Players and enemies block with a separate body that their families make; our family has only the capsules around the limbs, whose flags (`+0x71` of the shape) are `0x46`, for hits only. `SetSolid` writes `0x06` there. It also adds the kind "gear" (`0x200`) to what the shapes count as (`+0x54`). Without it Lara takes the friend for terrain: stopped head-on, she stays put and ignores the stick in that direction, even after the friend has left, until she turns.
- **Bullets, crosshair and sight** are lines. They skip an object with bit 0 at `+0x98` of its collide component; bodies do not look at that bit.
- **Arrows** are bodies of category 10. The engine asks a table (`*(base + 0x1DDBAEC) + 0x2C`, 8 bytes per pair of categories) whether a missile may touch a thing (category 1); both cells hold `0x4619F0` and get `MissileMeets`, which refuses our models. The table is in writable memory and filled once at the start of the game.

## Shot detection

The local player's combat manager holds a fire counter (pointer chain and offsets in `game.cpp`, sourced from [player-and-instances.md](../tr2013-modding-knowledge/player-and-instances.md), [types.md](../tr2013-modding-knowledge/types.md) and [animation-camera-input.md](../tr2013-modding-knowledge/animation-camera-input.md)). A rise on the same combat manager is a shot; the counter restarts at 0 on level load, which is not a shot. The square stays blue 300 ms after a shot. Your own shot turns your square blue before any connection, which allows testing alone.

## Rejected designs

| Option | Why not |
|---|---|
| `version.dll` or `winmm.dll` proxy | ignored under the game's compatibility shim (above) |
| Steam lobby and overlay invite | depends on the Steam overlay rendering in the game and needs more asynchronous callbacks |
| Pairing through rich presence | one player picks and the other accepts instead; rich presence stays the pairing fallback |
| Companion app drawing its own window over the game | two programs, hidden in exclusive fullscreen, a second Steam init in another process is unproven |
| Launcher with a Steam launch option | more setup for the friend than copying one file |
| The game's own text drawing | no matching rectangle call is known, and its visibility in menus is unverified |
| Networking on the mod's own thread | it would poll Steam beside the game's own callback pump |
| DirectX 9 drawing | DirectX 11 is the game's default on current hardware |

## Risks

- A game update changes the exe: shot detection switches off, the rest keeps working, and the RVAs in the notes need re-checking with `check-addresses.py`.
- Steam may relay all traffic of the old `ISteamNetworking` API, so the status may never read `direct` (**unverified**).
- Antivirus may flag an unsigned proxy DLL on a player's machine (**unverified**).
- A player who already has a `faultrep.dll` from another mod must not overwrite it; the two cannot coexist under one name.
- The publisher's usage policy does not allow modifying the game ([community-and-legal.md](../tr2013-modding-knowledge/community-and-legal.md)); the mod ships only its own file.
