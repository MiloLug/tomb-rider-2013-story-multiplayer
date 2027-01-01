# World, frame loop, streaming and saves

What a story co-op mod needs to know about the running world in TombRaider.exe (Steam buildid 9573671): the frame loop and its states, threads, pause and time scale, random numbers, unit streaming, save/checkpoint/death/transition flow, and the state of world objects. All addresses are RVAs. **analysis** = read in the code. **unverified** = inference or runtime behaviour; nothing here was run. Claims without a label are analysis.

## Summary for co-op

| Finding | Consequence |
|---|---|
| `0x227D60`, used elsewhere as a per-frame hook ("GameLoopStart"), is the top of the render flush thread's command loop | Do not put gameplay code there |
| Streaming takes up to 8 focus points and loads the portal neighbours of each, but the game only fills them from local players | Adding the remote player as a focus point is the lever for two players apart |
| One stream-unit change by any player moves the "main unit" | A remote player instance in the player list must be excluded from that path |
| Death and fast travel reload the world from the last save | Both must be intercepted or mirrored |
| Variable time step, one RNG state shared by AI, effects, sound and menus | Lockstep is not viable (unverified); replicate state from a host |
| Pause is applied only in standalone mode | One function to suppress |

## Frame loop and states

### Call chain

```
WinMain -> MyWinMain (0x13D1A0) -> MainG2 (0x333890), loop until g_mainTracker.m_done:
  SaveLoad::Process
  AsyncTaskManager::Process
  MainTracker::Process            (state handler; in play state this is the whole game frame)
  UiMenuStateManager::Process
  movie queue, STREAM_PollLoadQueue, error/notification/chat, input actions, NetManager
  cdc::GameShell::UpdateLoop      (audio, triggers, script VM, GC, update callbacks, script destructs)

MainTracker::StatePlayGame::Process -> Gameloop::MainLoop:
  INPUT_Process, UI_PreProcess
  _Process                        (pause changes, then the simulation tick for the current gameMode)
  STREAM_PollLoadQueue, CoreSystems::RenderFrame, STREAM_FreeResources
  CellStreamPrediction::Update, Gameloop::DoTimeProcess (time step for the next frame)
  frameCount++
```

Triggers and the script VM run in `UpdateLoop`, after the simulation tick, not inside it. The main menu state also calls `Gameloop::MainLoop`, so a tick hook has to check `m_mainState`.

| RVA | Name | Signature | Role |
|---|---|---|---|
| `0x333890` | `MainG2` | `(args)` cdecl | Outer loop |
| `0x33C040` | `MainTracker::Process` | thiscall `(GameTracker*)` | Runs `m_states[m_mainState]` |
| `0x342F10` | `MainTracker::SetState` | thiscall `(MainState)` | OnExit, switch, OnEnter |
| `0x32B680` | `MainTracker::Get` | `MainTracker*()` | Returns `g_mainTracker` |
| `0x33C9C0` | `MainTracker::StatePlayGame::Process` | thiscall `()` | Runs `MainLoop` while `levelDone` is 0 or 5, else `MAIN_DoLevelDone` |
| `0x3339E0` | `Gameloop::MainLoop` | `(GameTracker*)` cdecl | One frame |
| `0x345810` | `_Process` | `(GameTracker*)` cdecl | `gameMode` 2: paused tick; 4: world frozen tick; otherwise running tick |
| `0x3462C0` | `_ProcessModeRunning` | `(GameTracker*)` cdecl | Simulation tick |
| `0x13F1D0` | `cdc::GameShell::UpdateLoop` | thiscall `(float timeMult)` | Per-iteration services |
| `0x13FF90` | `cdc::UpdateLoopCallback::Register` | thiscall `()` | Appends `this` to the callback list |
| `0x13FFB0` | `cdc::UpdateLoopCallback::UnRegister` | thiscall `()` | Removes it |

### Order inside the simulation tick (`_ProcessModeRunning`)

| Step | RVA | Call |
|---|---|---|
| 1 | `0x3474B0` | `_ProcessPlayerSpawning` |
| 2 | `0x347630` | `_ProcessStreaming` |
| 3 | `0x323A30` | `StreamLayerManager::ProcessStreamWaitRequests` |
| 4 | `0x3470E0` | `_ProcessPlayerDeath` |
| 5 | | terrain, sound events, AI/camera preparation, health, portables, interact, physics joints, NPC, AI, squad, FX managers |
| 6 | `0x2FA580` | `Instance::ProcessFunctions` |
| 7 | `0x53F6B0` | `CoreSystems::Update(float dt, float unscaledDt)`: scheduler, events, system objects, render update |
| 8 | | weapons, projectiles, `_ProcessPlayerPositionChanges` (`0x347200`, local players only) |
| 9 | `0x174160`, `0x174010`, `0x173F20`, `0x174180` | `MultibodyClient::StepPartial_Begin`, two partial steps, `_Finish`, interleaved with inventory, flag and `NetSyncComponentManager` updates |
| 10 | | destructibles, rigid bodies, collision, IK, cloth |
| 11 | `0x297460`, `0x3C3DE0` | `SAVE_Process`, `WORLD_Process` |
| 12 | | action graphs, path planning, cameras, stream components, game rules |

### Globals

| RVA | Name | Type |
|---|---|---|
| `0x1DDC020` | `g_mainTracker` | `MainTracker` (0x4C) |
| `0x1DDBE90` | `gameTrackerX` | `GameTracker` (0x190) |
| `0x107C890` | `cdc::GameShell::s_gameShell` | `GameShell*` |

### `MainTracker`

| Offset | Type | Field |
|---|---|---|
| `0x00` | `StateBase*[10]` | `m_states` |
| `0x28` | `MainState` | `m_mainState` |
| `0x2C` | `MainState` | `m_previousState` |
| `0x30` | int | `m_done` |

`MainState`: 0 none, 1 play, 2 load level, 3 main menu, 4 load wait on input, 5 create net game, 6 join net game, 7 leave net game, 8 end net round, 9 wait for game.

### `GameTracker` fields

| Offset | Type | Field |
|---|---|---|
| `0x0C` | int | `debugFlags4` (bit `0x4`: fixed 33 ms step) |
| `0x14` | uint | `frameCount` |
| `0x1C` | int | `gameFlags` (`0x10000000`: time stopped by pause) |
| `0x20` | int | `streamFlags` (`0x80000`: death pending) |
| `0x109` | char[128] | `baseAreaName`; corrected 2026-12-15 from the erroneous `0x24` in this table. `RequestLevelChangeByName` at RVA `0x33FAB0` adds `0x109` before copying the name; matches `types.md` and live `ac_forest` at the first camp. |
| `0xA4` | schar | `levelChange` |
| `0xA5` | schar | `gameMode`: 0 running; 1 set during player spawn; 2 paused; 4 world frozen (tutorials, script freeze); 5 menu open with world running (net game, end of round) |
| `0xA8` | uint | `currentTime` (ms) |
| `0xAC` | uint | `currentGameTime` (ms) |
| `0xB4` | uint | `lastLoopTime` (ms) |
| `0xC8` | float | `timeMult` (1.0 = 1/30 s) |
| `0xD4` | float | `actualTimeMult` |
| `0xEC` | `CinematicHandler*` | `activeCinematic` |
| `0x100` | bool | `playerDeathReset` |
| `0x101` | schar | `levelDone`: 0 none; 1 end reached; 2 reload; 3 death; 4 unit transition. The play-state process explicitly runs the loop for both 0 and 5 (RVA `0x33C9D8`–`0x33C9E3`, rechecked 2026-12-15); the meaning of 5 remains unverified. |

### How a mod would do it (unverified)

- Per simulated frame (apply remote input and state, read local state): detour `_ProcessModeRunning`. It runs only when the world advances. Entry is before every component update; return is after physics, saves and action graphs.
- Every main-loop iteration (network pump, also in menus and pause): register a callback object. Its first dword points to a vtable whose slot 0 is a thiscall method without arguments; call `Register` once from the game thread after the game shell exists. `UpdateLoop` calls it after the script VM.
- Neither runs during blocking loads and save waits (`MAIN_DoLevelDone`, `SAVE_SaveGame` spin loops), so the network layer needs its own thread for keepalives.
- Gate on `m_mainState == 1` for gameplay actions.

## Threads

| Thread | Entry RVA | Role |
|---|---|---|
| Process main thread | `WinMain`, loop `0x333890` | Game logic, scripts, streaming update, physics orchestration |
| Window thread | `0x13F590` `GameWindow::WindowThreadProc` | Window creation and message pump; a window-procedure hook runs here, not on the game thread |
| Render flush | `0x227D50` `PCDX11RenderDevice::ExecuteFlushThread` | Waits for a queued command, then flush or swap chain work. `0x227D60` is its loop top |
| Post collect | `0x227FE0` `ExecutePostCollectThread` | Render support |
| Resource creation | `0x242180` `ResourceCreationThread` | D3D11 resources |
| File system | `0x139930` `MSThreadedFileSystem::ThreadProc` | Disk IO |
| Job workers | `0x188750` `cdc::WorkerThreadProc` | Count depends on the CPU (`0x1883D0` `JobChain::StartSystem`) |
| Save | `0x63F9B0` `SteamCloudThread` | Started per save/load request |
| Libraries | | FMOD, RakNet receive/update (when started), voice chat, crash handler, OSuite |

The game thread is the one that enters the detours above; that it equals the thread running `WinMain` is read from the call chain (analysis). Where streaming completion callbacks execute is unverified.

## Pause and time scale

### Pause

`cdc::PauseQueue` collects requests from the pause menu, pause-mode changes, the Steam overlay, end of net round and scripts. Its callback `_PauseQueueCB` calls `Gameloop::ModeStartPause` only when `NetManagerBase::IsStandalone()` is true. `ModeStartPause` sets `gameMode` 2 and `gameFlags |= 0x10000000`, pauses sound, requests a pause time dilation and pauses script clock threads. In a net game the pause menu sets `gameMode` 5 and the world keeps running.

A second freeze path, `UIUtils::StartPauseGameWorld` (`gameMode` 4), is used by tutorials and the script freeze node.

| RVA | Name | Signature |
|---|---|---|
| `0x3455A0` | `_PauseQueueCB` | `(uint flags)`; bit 0 pause, bit 1 unpause |
| `0x334E10` | `Gameloop::ModeStartPause` | `(bool noMenu, PauseGroupEnum)` |
| `0x334EF0` | `Gameloop::ModeStartRunning` | `(PauseGroupEnum)` |
| `0x2EAB70` | `cdc::PauseQueue::Get` | `PauseQueue*()` |
| `0x2EAA10` | `cdc::PauseQueue::BlockPause` | thiscall `(CallbackBase1P<void,uint>*)`; no state change while the block list is non-empty |
| `0x2EAD30` | `cdc::PauseQueue::UnblockPause` | thiscall `(same)` |
| `0x699BB0` | `UIUtils::StartPauseGameWorld` | `(PauseGroupEnum)` |
| `0x64F170` | `UIUtils::EndPauseGameWorld` | `(PauseGroupEnum)` |

`IsStandalone` (`0x1A97F0`) has more than 300 callers, so faking it is a far wider change than skipping the pause.

How a mod would do it (unverified): detour `ModeStartPause` to return early during a session, and do the same for `StartPauseGameWorld`/`EndPauseGameWorld`. The menu would still open over a running world; input disabling would then be the mod's job.

### Time step

`Gameloop::DoTimeProcess` (`0x32A5A0`):

```
avg = mean of the last 6 frame durations (us)
if debugFlags4 & 4: step = 33333 us, lastLoopTime = 33
else:               step = min(avg, 66666 us)
timeMult = step / 33333.33
TimeDilationManager::Process; timeMult *= world factor, then *= with-player factor (not during a cinematic)
```

The step is variable, smoothed and capped at 2.0. Setting `debugFlags4` bit `0x4` gives a fixed 1/30 s step, with game speed then tied to frame rate (unverified).

| RVA | Name | Signature |
|---|---|---|
| `0x325B60` | `TimeManager::SetTimeMult` | thiscall `(float)` |
| `0x33F960` | `TimeDilationManager::Request` | thiscall `(TimeDilationRequest*)` |
| `0x329270` | `TimeDilationManager::CancelRequest` | thiscall `(TimeDilationType, char*)` |
| `0x19C3B0` / `0x19C9F0` / `0x19B450` | `NsGameBase::SetTimeDilation` / `SetWorldSpeed` / `SetPlayerBulletTimeSpeed` | script entry points |

`TimeDilationManager` (`0x138`): 9 requests of `0x1C` at `0x00`, `m_timeDilation` at `0x100` (world, with-player), exempt instance list at `0x128`. `TimeDilationRequest`: priority `0x00`, world float `0x04`, player float `0x08`, force `0x0C`, dirty `0x0D`, start ramp `0x10`, ramp `0x14`, activate time `0x18`. `TimeDilationType`: 0 debug, 1 pause, 2 UI, 3 cinematic, 4 mini cinematic, 5 ISS, 6 script, 7 state control, 8 default.

How a mod would do it (unverified): slow motion from either player's scripted moment scales `timeMult` for the whole local world. Either mirror the dilation request on the peer or suppress it in `Request` for chosen types.

## Random numbers and determinism

| Source | State | Entry points |
|---|---|---|
| Engine 64-bit LCG | `cdc::FastRandomNumbers::s_fastRandSeed`, RVA `0xB02588`, statically `0x000D9B4B` | `cdc::RandomFloat` `0xDB0D0`, `cdc::RandomInt` `0x155390`, script `RandomFloat`/`RandomInt` `0x189D10`/`0x189DA0`, `FastRandomNumbers::NextFloat` `0x390310`/`0x390350`/`0x3903A0`, `NextInt` `0x390420` (these take a state pointer; the call site checked passes this state); also inlined at many sites |
| 32-bit LCG | `cdc::g_randSeed`, RVA `0x11A9E10` | `MathUtil::RandFloat` `0x173240`, `MathUtil::RandInt` `0x2802B0` |
| CRT `rand` | per thread; `srand(0)` in `MAIN_DoMainInit`, further `srand` calls in `cdc::InitHairData` | loot initialisation, chuckables, vehicles, path library |

The 64-bit state is advanced by NPC and squad AI, weapon jitter and jamming, loot picks, animation transitions, spawners, particle emitters, wind, sound variation and loading-screen tips, and also by component array initialisation. Every write found follows the LCG multiply; no reseed from a clock was found. The 32-bit state is also written by the particle job `JobHarness_fxEmitterProcess::Execute`, so its sequence can depend on job scheduling (unverified). Calls depend on frame rate and on what is on screen, so two machines diverge quickly (unverified). Hooking the functions does not catch the inlined sites.

Physics (`MultibodyClient`, global `gMultibodySystem` `0x1DDBAEC`) steps with the frame's variable `timeMult`, capped at 2.0, and switches to two substeps after repeated steps longer than about 1.18. Combined with multi-threaded jobs, puzzle and physics outcomes should be treated as non-deterministic (unverified). Plan: one side owns each physics object and sends its transform and velocities; puzzle logic outcomes are sent as state, not re-simulated.

## Unit streaming

### How it works

The world is split into stream units, each with a level, portals to neighbours and script-controlled stream layers. At most 16 are tracked (`StreamTracker`). Every tick `_ProcessStreaming`:

```
STREAM_RelocateWorld (only if a script requested it)
focus.count = 0
for each player with m_location != kRemotePlayer: append {position, current unit}
StreamFocus::Update
ActionGraphManager::ProcessStreamingRequests   (script load/unload)
PlayerManager::HandleStreamChange
layer batch, instance introduction (time-boxed to 4000 us)
STREAM_StreamFocusUnits                        (skipped during cinematics)
```

- The driver is the player instance's position and its `StreamComponent` unit, not the camera. `CellStreamPrediction` additionally streams render data from the focus cells.
- `STREAM_StreamFocusUnits` acts when some focus point's unit changed. For every focus point it walks that unit's portals and loads (auto-stream signals) or connects the neighbours, stamps them with a pass counter, then calls `STREAM_DumpAllUnitsNotNeeded`.
- A unit is kept if stamped this pass or if any player, local or remote, is in it. So a remote player already pins its own unit, but not that unit's neighbours.
- Script unload requests are refused while any focus point is in the unit.
- A focus point must name a unit that is already loaded (`used` 2). `StreamFocus::Update` and `STREAM_StreamFocusUnits` use the lookup result without a null check, so an unloaded unit is an access violation.
- Loading an arbitrary distant unit beside the current ones is unresolved. `STREAM_LoadLevel` `0x317770` with a null portal changes the main unit; with a portal it does not. The portal supplies `streamID` for the load, has `toStreamUnit` cleared, and the finished unit is connected to the unit it was loaded from or to the main unit, so a portal built by a mod might work (**unverified**). `STREAM_LoadOverlayUnit` `0x317C00` (used by `cdc::Scenario::Load`) loads a named unit as a hidden layer over an existing core unit, whose scene offset it takes. For both, the final `StreamUnitID` comes from the level data, and a non-null return is not success: with all 16 slots full both return a slot in use, and the overlay call also returns one when the file is missing. `STREAM_LoadLevel(name)` `0x3178F0` only reaches the main unit's portal neighbours.
- `StreamUnit.unitFlags` (`0x0A`) bit 0 exempts a unit from unloading and relocation. No writer of the bit was found.
- Focus point 0 defines `m_mainUnitID`. `m_mainUnitFocusPosition` is the **average** of all focus positions, and is read by instance processing, radial intro spawning and animation LOD.
- `HandleStreamChange` loops over **all** players: any unit change saves unit load state and calls `STREAM_MoveIntoStreamUnit`, which moves the main unit.

| RVA | Name | Signature | Role |
|---|---|---|---|
| `0x347630` | `_ProcessStreaming` | `()` | Above |
| `0x30A1B0` | `GetStreamFocus` | `StreamFocus*()` | |
| `0x31E170` | `StreamFocus::Update` | thiscall `()` | Main unit, average position, scene cell per point |
| `0x318BD0` | `STREAM_StreamFocusUnits` | `()` | Portal loading per focus point |
| `0x315BA0` | `STREAM_DumpAllUnitsNotNeeded` | `()` | Unload |
| `0x315E00` | `STREAM_DumpUnit` | `(StreamUnit*, bool save)` | Unload one |
| `0x317770` | `STREAM_LoadLevel` | `StreamUnit*(char* name, StreamUnitPortal*, StreamUnit* from, bool objects)` | Load one |
| `0x3178F0` | `STREAM_LoadLevel` | `(char* name)` | Load a neighbour of the main unit by name |
| `0x316AD0` / `0x316B00` | `STREAM_GetStreamUnitWithID` / `WithName` | | Lookup |
| `0x3196F0` | `STREAM_WaitForUnit` | `bool(StreamUnit*)` | Blocking wait |
| `0x574380` | `PlayerManager::HandleStreamChange` | thiscall `()` | Main unit follows players |
| `0x317DB0` | `STREAM_MoveIntoStreamUnit` | `(int unitId, bool)` | |
| `0x318490` / `0x318930` | `STREAM_RelocateWorld` / `STREAM_RequestWorldRelocation` | `()` / `(int unitId)` | Shifts all units, instances, physics and markup |
| `0x324130` / `0x324390` | `StreamLayerManager::Restore` / `Save` | thiscall `(SavedStreamLayers*)` | |
| `0x3247B0` | `StreamLayerManager::SetStreamLayerSafely` | thiscall `(int unitId, int layer, StreamLayerAction, bool)` | |
| `0x322E90` | `StreamLayerManager::Get` | | |

| RVA | Name | Type |
|---|---|---|
| `0x1DC7C00` | `StreamTracker` | `StreamUnit[16]`, `0xE4` each |
| `0x1DC8A70` | `gStreamFocus` | `StreamFocus` (`0x1B0`) |
| `0x1DC4D30` | `s_lastOffset` | `Vector3`, last relocation offset |
| `0x20C96D8` | `PlayerManager::s_pPlayerManager` | `PlayerManager*` |

| Structure | Offset | Type | Field |
|---|---|---|---|
| `StreamFocus` | `0x000` | `FocusPoint[8]` (`0x30` each) | `m_focusPoints` |
| | `0x180` | uint | `m_numActiveFocusPoints` (no bound check when appending) |
| | `0x190` | Vector3 | `m_mainUnitFocusPosition` |
| | `0x1A0` / `0x1A4` | int | `m_mainUnitID` / `m_oldMainUnitID` |
| `FocusPoint` | `0x00` | Vector3 | `m_position` |
| | `0x10` / `0x14` | int | `m_streamUnitID` / `m_lastStreamID` |
| | `0x18` | bool | `m_bUnitHasChanged` |
| `StreamUnit` | `0x00` | int | `StreamUnitID` |
| | `0x08` | bits 0-6 | `used` (0 free, 1 loading, 2 loaded, 4 dumping) |
| | `0x0C` | `Level*` | `level` |
| | `0x14` | char[128] | `baseAreaName` |
| | `0xB0` | uint | `FrameCount` (keep-alive stamp) |
| `StreamUnitPortal` (`0x100`) | `0x00` | char[128] | `tolevelname` |
| | `0x84` | short | `streamID` |
| | `0x8C` | `StreamUnit*` | `toStreamUnit` |
| | `0x90` / `0xA0` | Vector3 | `min` / `max` |
| `PlayerManager` | `0x00` / `0x08` | uint / `Player**` | count / data of `m_playerArray` |
| `Player` | `0x230C` | `Instance*` | `m_pPlayerInstance` |
| | `0x2DC4` | `PlayerNetworkLocation` | 0 local, 1 remote |
| `StreamComponent` | `0x10` / `0x12` | ushort | old / current stream unit |

`PlayerManager::GetPlayer` is `0x56DB10` (thiscall `(uint)`), `Instance::GetStreamComponent` `0x2F5760`.

### Where a unit stands

- The unit loaded first keeps its own origin. A neighbour is put beside it through the portal that joins them (`STREAM_ConnectStreamToStream` `0x3157C0`, `STREAM_RelocateUnit` `0x3182D0`). The offset of a loaded unit: `StreamUnit+0xC` level, `+0` terrain, `+0x10` its signal group, the first three floats.
- So the same spot has other coordinates in two games that loaded different levels first. With `ac_forest` loaded first, `ac_bunker` stands at (3979, -5439, -517); measured in the game, and the same in the level files.
- `RelocateNode` (class 319, in 26 levels) moves the world so that a unit stands at its own origin.
- `GameTracker::baseAreaName` is the name of the current main unit. `STREAM_StreamFocusUnits` (`0x318BD0`) copies it whenever the main unit changes, also when Lara walks from one unit into the next.

### How an instance's unit is updated

`cdc::StreamComponentManager::Process` (`0x30FBF0`) walks all stream components:

| `StreamComponent` flags at `0x16` | Behaviour |
|---|---|
| bit 0 `m_stayInPlayerUnit` | Snapped to the main player's unit, unless already in it or in the main unit (`cdc::StreamComponent::SetCurrentStreamUnit` `0x319B00`) |
| bit 1 `m_doesNotChangeUnits` | Never changed |
| neither | `cdc::SIGNAL_CollideInstanceWithSignals` (`0x315030`) changes the unit when movement crosses a signal |

The remote player's unit feeds both its focus point and `HandleStreamChange`. If the mod moves that instance by writing positions, signal crossing may be missed, so it should send the unit ID and set it explicitly (unverified). Whether player instances carry either flag is unverified.

### Two players far apart

The loader can follow two places at once (analysis); whether a level survives it is unverified. How a mod would do it:

1. Keep the second player `kRemotePlayer` (root motion and player checkpoint code skip it).
2. Detour `StreamFocus::Update` and append the remote player as focus point 1 before calling the original, only while its unit is loaded (`STREAM_GetStreamUnitWithID`, `used` 2). Point 0 stays the local player, so each machine's main unit follows its own player.
3. Detour `HandleStreamChange` so the remote player's unit change does not call `STREAM_MoveIntoStreamUnit` (for example by equalising its old and current unit first).
4. Restore `m_mainUnitFocusPosition` to the local position after `Update`, so culling and intro spawning are not centred on the midpoint. Radial intros near the remote player will then not spawn locally.

This keeps a distant unit alive as a player walks away from it. It does not load one that was never a neighbour: teleport, fast travel or joining far apart needs the unit loaded first; the two candidate calls above are untested.

Risks (unverified): the 16-unit table and 32-bit address space, script unload or cinematic assumptions about one player, triggers and AI that only consider player 0. A fallback design is tethering: warp or block a player who leaves the other's loaded neighbourhood.

A world relocation shifts coordinates on the machine where the script ran it, so positions sent over the network need a common origin (accumulate offsets, or send positions relative to a unit) (unverified whether story levels use it).

## Saves, checkpoints, transitions, death

### Data model

`gSaveInfo` holds the live persistent world as a list of typed blocks plus a dead-object bit array. `SAVE_SaveGame` snapshots it into a second copy (`savedInfoTracker.savedSaveInfo`), and every reload restores from that copy. The copy's address is at `0x1CDEC40`, and its first 8 bytes are the local time of the save (100 ns units). A partial save (both request flags set, `0x1CDEC44` and `0x1CDEC45`; `SAVE_RetroSave` `0x297B00`) writes progress and collectibles only and leaves that time alone (**local**, run `20261224-185941`). The global header (checkpoint, difficulty, birth ID counter, player data) is itself a block (`GlobalSave`).

| Block type | Content |
|---|---|
| 2 | saved level (water height, BSP state) |
| 3, 4, 5, 6 | per-instance records: compact, full intro, intro-based, spline |
| 7 | `GlobalSaveTracker` |
| 8, 9, 10 | sticky bools, ints, floats (persistent script variables) |
| `0x0B` | stream layer states |
| `0x0D` | mission objectives |
| `0x0E` | regions |
| `0x0F` | player info |
| `0x10` | loaded unit list |
| `0x11` | campsites |
| `0x12` | map |
| `0x13` | unit lighting |

| RVA | Name | Type |
|---|---|---|
| `0x1CDD540` | `gSaveInfo` | `SaveInfo*` (object size `0x1400B0`) |
| `0x1CDD544` | `GlobalSave` | `GlobalSaveTracker*` (`0x7CD8`) |
| `0x1CDEC3C` | `savedInfoTracker` | `{SaveInfo* current, SaveInfo* saved}` |
| `0x1CDEC44` | `g_saveGameRequested` | bool |
| `0x1DDBC2C` | `SaveLoad::s_ptr` | |
| `0x20CEF60` | `SaveManager::s_ptr` | |

| Structure | Offset | Type | Field |
|---|---|---|---|
| `SaveInfo` | `0x2148` | uint | `m_infoSize` |
| | `0x214C` | uchar[1294000] | `m_infoStart` |
| | `0x13DFFC` | uchar[8188] | `m_deadBits` |
| | `0x13FFFC` | uint | `m_magicNumber` (`0xDEADBEEF` when valid) |
| `SavedBasic` (block header) | `0x00` | uint:8 | type |
| | `0x01` | uint:24 | size in dwords |
| `GlobalSaveTracker` | `0x10` | char[128] | checkpoint unit name |
| | `0x90` / `0x94` | int | checkpoint unit ID / checkpoint ID |
| | `0x104` | uint | `CurrentBirthID` |
| | `0x374` | `PlayerSaveData[8]` | |

Files: `profile.dat`, `lastcamp.dat`, `save%d.dat` (`SteamSave::FormatFileName` `0x63F6F0`).

| RVA | Name | Signature | Role |
|---|---|---|---|
| `0x297610` | `SAVE_RequestSaveGame` | `()` | Sets the request flag |
| `0x297460` | `SAVE_Process` | `()` | Serves it at the end of the tick |
| `0x297D40` | `SAVE_SaveGame` | `(bool skipCapture, bool, bool)` | Capture, then snapshot |
| `0x297EA0` | `SAVE_SaveGameData` | `()` | Serialises managers into blocks |
| `0x297790` | `SAVE_RestoreGame` | `bool(bool, bool)` | Snapshot back to live, restore managers |
| `0x295EE0` | `SaveInfo::GetNewBlock` | thiscall `(int type, int bytes)` | |
| `0x42D600` | `COLLECTIBLE_SetCheckpoint` | `(Instance* marker, Instance* player, bool, bool)` | |
| `0x58B240` | `PlayerManager::SetCheckpoint` | thiscall `(Instance*, bool, GameTeam)` | Local players only |
| `0x57F720` | `PlayerSpawnManager::PrepareGlobalSaveData` | thiscall `(GlobalSaveTracker*)` | Copies **player 0's** checkpoint into the header |

Checkpoint flow: marker or script sets the checkpoint on local players, `COLLECTIBLE_Commit` requests a save, `SAVE_Process` writes it.

### Transitions and fast travel

| RVA | Name | Signature | Role |
|---|---|---|---|
| `0x33FA70` | `Gameloop::RequestLevelChangeByName` | `(char* unit, GameTracker*, int levelDone, bool stopSound)` | Sets area name, exits current game |
| `0x32AD10` | `Gameloop::ExitGame` | `(int levelDone, bool)` | `levelChange` 1 |
| `0x3323C0` | `MAIN_DoLevelDone` | `(MainTracker*, GameTracker*, bool)` | Stops scripts, dumps all units, resets managers, reloads |
| `0x4B6780` | `AGLoadUnitNode::ProcessMsg` | | Script transition: saves, then level change with `levelDone` 4 |
| `0x318B10` | `STREAM_SetStartingCheckpointOverride` | `(int checkpointId)` | |
| `0x67F1D0` | `MenuManager::ProcessCampsiteFastTravel` | thiscall `(PlayerMenuData*)` | Save, set override, level change |

Tested 2026-12-24 (runs `20261224-134858` and the ones after it in [in-game-selftest.md](../progress/in-game-selftest.md)): `RequestLevelChangeByName(name, GameTracker, 4, true)` called from the mod's tick during play loads a level that is no neighbour, without a checkpoint override and without saving first. Lara is back in control 5 s later at the level's default start, and the level's scenes play. The game then writes the current save slot.

Ordinary movement between neighbouring units is streaming only. A level change tears the whole world down, including any second player instance.

How a mod would do it (unverified): detour `RequestLevelChangeByName`, send unit name, checkpoint ID and `levelDone` to the peer, have the peer call the same function, and hold both until both finish loading. The second player must be removed before and respawned after.

### Death and respawn

```
PSCAF_P_ProcessDeath (0x5BC230): streamFlags |= 0x80000
next tick, _ProcessPlayerDeath (0x3470E0):
  if playerDeathReset and checkpoint unit is loaded:
      _PlayerDeathReset (0x3456F0): SAVE_Process, shut down intros, restart intros from the snapshot
  else:
      levelChange = 1, levelDone = 3, reset spawn manager   (full reload)
```

Both branches roll the whole world back to the last save, for both players if mirrored. The pause menu's restart-from-checkpoint item (`UiMenuStatePause::Process`) sets the same `0x80000` bit.

`PlayerSpawnManager::RespawnPlayerAsync` (`0x587D70`, thiscall `(Instance*, RespawnData*)`, returns a ticket through a hidden return pointer, three stack arguments) respawns a single player and is what the script respawn node calls for a local player. `PlayerSpawnManager::s_instance` is at `0x20C96DC`.

How a mod would do it (unverified): detour `_ProcessPlayerDeath`. While the partner lives, clear the `0x80000` bit and revive or respawn only the dead player next to the partner; when both are dead, let the original run on both machines. Whether the death animation and screen wipe leave the player in a revivable state is untested.

### Joining a session

The host can capture with `SAVE_SaveGame`, send the used part of `savedInfoTracker.savedSaveInfo` (`m_infoSize` bytes plus the dead bits and the header block), and the client can load it through `SAVE_RestoreGame` and a level change (unverified). The record layouts were not checked for embedded pointers, so a raw memory copy is not yet trusted. Sending the save file and loading it through the normal load path is the safer first version.

## World objects and what to sync

### Identity

| Value | Stable across machines | Notes |
|---|---|---|
| `Instance::introUniqueID` (`0x44`), below `0x40000000` | Yes, level data | Use this on the wire. `Instance::Find(int)` `0x2F3240` |
| `introUniqueID` from `0x40000000` | No | Runtime births take `GlobalSave->CurrentBirthID++`; order can differ (unverified). The mod needs its own host-assigned mapping |
| `instanceID` (`0x48`) | No | Local counter |
| `m_componentID` (`0x50`) | No | Local handle: low dword index below 3000, high dword salt. `InstanceManager::TryToGet` `0xDD930` |

`InstanceBirth_GetUniqueID` (`0x321BD0`) picks override, saved ID, level intro ID, or the counter.

| `Instance` offset | Type | Field |
|---|---|---|
| `0x00` | Vector3 | `position` |
| `0x20` | Euler | `reversedEulerRotation` |
| `0x40` | `Object*` | `object` |
| `0x5E` | `InstanceFlags` | `m_flags` |
| `0x80` | `NetObjectHandle` | `m_netHandle` (instances with one are skipped by `SAVE_Instance`) |

### What the game persists

`SAVE_InstanceData` (`0x2970F0`) records, per instance, position and rotation (when moved) plus `Instance::SaveComponentState` (`0x2FD2F0`, inverse `RestoreComponentState` `0x2FD0C0`). Component serialisers: rigid body (`0x173AF0` / `0x173970`), object (`0x1D6C80` / `0x1D6300`), collide, loot, sound, dynamic markup. Removed level objects set a bit: `SaveInfo::SetDeadDeadBit` (`0x2989F0`, thiscall `(int introUniqueID, bool)`), `IsUniqueIDDeadDead` (`0x296430`).

A multi-state object's saved form is its per-instance blob, `Instance::Query(inst, 0x17)` (`0x2FB3E0`): the index of the target (else current) state counted from the base state (`Query 0xEF`, `0x28` bytes per state) plus the parent intro ID. That index is what to send; `objstate` pointers are local. `MODIFIABLE_InvokeTransition` picks between several matching reactions with `g_randSeed`, so send the resulting state, not the stimulus.

Action graphs: no writer of an action-graph save block was found (block types 0, 1 and `0x0C` are never allocated). Their persistent results appear to live in sticky variables; running graph state is then lost on reload (unverified).

The save set is a good list of what must be synced, live as events:

| Object | How its state is held | Sync point |
|---|---|---|
| Doors, levers, winches, puzzle logic | No door or puzzle classes were found by name. Candidates: multi-state objects (below), action graphs, object scripts, sticky variables. Which one a given door uses is unverified | State switches, script variables, events |
| Multi-state objects | `ModifiableComponent` (`Instance` `0xA0`), its `m_modObjData` (`0x10`) is a `ModObjState`: initial `0x00`, current `0x04`, target `0x08` state, accumulated effect `0x18`, time in state `0xA0` | `MODIFIABLE_SwitchState` `0x44F600` (thiscall `(Instance*, objstate*)`), `MODIFIABLE_InvokeTransition` `0x44E720` (thiscall `(Instance*, uint, uint)`) |
| Composite (multi-part) objects | `UberObjectComposite` state and joints | `SaveState` `0x1D6CB0`, `RestoreState` `0x1D6330` |
| Sticky variables | `StickyStorage<T>` keyed by `StickyID` (`0x10`: id union at `0x00`, name symbol at `0x08`, category at `0x0A`) | `Set`: bool `0x1989E0`, int `0x198860`, float `0x198910` |
| Script events | `EventSystem` | `SendEvent(GlobalEnum, Instance*, int, void*, ulong64)` `0x53F160` |
| Interaction | `InteractComponent`: interacter handle `0x18`, disabled `0x6A`, per-marker users `0x98` | `InteractStart` `0x44B6A0`, `InteractEnd` `0x44B2B0` (thiscall `(Instance* user, InteractProfile*)`) |
| Carried objects | `PortableComponent`: mode `0x60`, owner handle `0x78`, flags `0xFC` | `PickUp` `0x45A550`, `DropImmediate` `0x436F70`, `Throw` `0x472EB0`, `ThrowFromNet` `0x472FA0` |
| Loot | `LootComponent`: initialised `0x18`, items `0x1C` (random picks) | `GiveLoot` `0x444650` (thiscall `(Player*, bool, bool, bool)`); decide contents on the host |
| Destructibles | `DestructibleComponent`: state `0x18` (0 whole, 1 fractured glued, 2 no deps) | `BreakGlue` `0x1690E0` |
| Physics objects | `RigidbodyComponent`: `m_body` `0x30`; body position `0x80`, quat `0x90`, velocity `0xA0`, angular velocity `0xB0` | `PhysicsBody::SetPosition` `0x1EF0F0`, `SetQuaternion` `0x1EF5A0`, `SetLinearVelocity` `0x173D10`, `SetAngularVelocity` `0x506550` |
| Stream layers | `StreamLayerManager` | `SetStreamLayerSafely`, actions 1 load, 2 unload, 3 activate, 4 deactivate, 5 hide |
| Collected rewards | `GlobalSaveTracker`: count `0x258`, `short[140]` `pickedUpRewards` `0x25A` | Header block |
| Objectives, campsites, map, regions | Manager `Save`/`Restore` | Block level |

The exe also has its own net replication components (`NetSyncComponentManager`, ticked in the simulation, and net variants for portables, destructibles, interaction, flags, health). Whether they can be driven in a story level is a networking question.

How a mod would do it (unverified): host authoritative. Forward interact starts, pickups, breaks and sticky/layer changes from the host, apply them on the client through the same functions, and suppress the client's own writes to avoid double triggering. Stream physics transforms only for bodies that are awake and near a player. A change in a unit the peer has not loaded has to be queued or written into the peer's save data.

## Open

| Question | Runtime test |
|---|---|
| Can a distant unit be loaded beside the current ones? | Call `STREAM_LoadLevel` with a zeroed portal carrying the target `streamID`, and `STREAM_LoadOverlayUnit` with the unit name; check the `StreamTracker` slot and whether an instance can be placed in it |
| Does everything that matters run on one thread? | Log `GetCurrentThreadId` in detours on `_ProcessModeRunning`, `UpdateLoop`, `STREAM_LoadLevelReturn` (`0x317B50`) and `InteractStart`; compare with `0x227D60` |
| How often does `0x227D60` run per frame? | Count hits against `frameCount` over 10 s |
| Is the update callback called in every state? | Register one, log `m_mainState` and `gameMode` in menu, pause, loading, cinematic |
| Does skipping `ModeStartPause` leave the game playable? | Detour it, open pause menu, Steam overlay, alt-tab |
| Is the fixed step usable? | Set `debugFlags4 |= 4`, cap to 30 fps, compare movement and physics timing |
| How fast do RNG states diverge? | Log `0xB02588` per tick on two runs of one save without input |
| Can a second focus point hold a unit that is left behind? | Append the current position and unit as point 1 while standing in it, freeze those values, walk away, watch `StreamTracker` and memory |
| Can a distant unit be loaded without moving the main unit? | Try `STREAM_LoadLevel` variants with a unit that is not a neighbour, watch the slot reach `used` 2 and whether it survives the next dump |
| How far apart can players be before the 16 slots or memory run out? | Same test with increasing distance in hub areas |
| Do scripts unload or cinematics break with two focus points? | Play a hub and a set piece with a second fake focus |
| Does moving the remote player between units call `STREAM_MoveIntoStreamUnit`? | Breakpoint `0x317DB0` with a second player instance |
| Do story levels request world relocation? | Breakpoint `0x318930` through a playthrough segment |
| Can a dead player be revived without a world reset? | Clear `streamFlags` `0x80000` in `_ProcessPlayerDeath`, call `RespawnPlayerAsync` |
| Does `RespawnPlayerAsync` work in a story level? | Call it on the living local player, check weapons, camera, checkpoint |
| Is a copied save buffer loadable on another machine? | Dump the snapshot, inspect blocks for pointers, restore on a second install |
| Are runtime birth IDs equal for both peers? | Log ID and object of every birth on two runs of one save |
| Which mechanism carries each door and puzzle? | Log `MODIFIABLE_SwitchState`, sticky `Set` and `SendEvent` (with intro IDs) while opening a door and solving one puzzle |
| Does switching a state on the peer replay animation, collision and script effects? | Call `MODIFIABLE_SwitchState` on one object without its normal trigger |
| Is any running action graph state needed by a late joiner? | Save mid-puzzle, reload, compare object and graph behaviour |
| Do triggers and AI react to a second player? | Walk only the second instance into a trigger volume and an enemy's view |
