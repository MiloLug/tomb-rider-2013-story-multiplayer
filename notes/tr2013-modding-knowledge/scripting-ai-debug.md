# Scripted content, AI and developer tools

This note covers how the current Steam executable runs level scripts and triggers, how it handles cinematics, button-press sequences and scripted movement, how NPCs choose targets, and which developer features are still in the binary. All addresses are RVAs. **analysis** means read in the code. **unverified** means inferred or runtime behaviour that has not been tested. Unless a line says otherwise, tables and structure layouts are analysis. In function tables, a description marked (name) comes from the function's name and signature only, so its behaviour is **unverified**.

## Shared: how code finds "the player"

The player list is an array, not a single pointer (**analysis**).

| RVA | Global | Type |
|---|---|---|
| `0x20C96D8` | `PlayerManager::s_pPlayerManager` | `PlayerManager *` |
| `0x20C96D4` | `PlayerInfoManager::s_instance` | `PlayerInfoManager *` |
| `0x1DDBE90` | `gameTrackerX` | `GameTracker` |

| RVA | Function | What it does |
|---|---|---|
| `0x56DB10` | `Player * __thiscall PlayerManager::GetPlayer(uint index)` | Array element, null out of range |
| `0x56C0A0` | `Player * __thiscall PlayerManager::GetLocalPlayer(uint n)` | n-th player with `m_location == 0` |
| `0x56ABD0` | `Player * __thiscall PlayerManager::GetClosestPlayer(Vector3 *)` | Nearest player to a point |
| `0x37ACF0` | `Instance * __cdecl GetClosestPlayer(Vector3 *)` | Same, returns the instance |
| `0x56C120` | `PlayerInfo * __thiscall PlayerInfoManager::GetLocalPlayerInfo()` | Local info with login player ID 0 |
| `0x56C0E0` | `PlayerInfo * __thiscall PlayerInfoManager::GetLocalPlayerInfo(char id)` | Local info with the given ID |
| `0x55A160` | `Player * __thiscall PlayerManager::AddPlayer(Instance *)` | Creates a `Player`, attaches it to the instance, appends it to the array, adds it to a team set. Called by `Player::Init(Instance *, GameTracker *)` `0x5757A0` |

| Structure | Offset | Type and field |
|---|---|---|
| `PlayerManager` | `+0x0` / `+0x8` | player array: count / `Player **` data |
| `PlayerInfo` | `+0x38`, `+0x3E` | `Player * m_pLocalPlayer`, `char m_loginStationPlayerID` |
| `Player` | `+0x230C` | `Instance * m_pPlayerInstance` |
| `Player` | `+0x2314` | `CombatManager *` |
| `Player` | `+0x2338` | `UniversalController *` |
| `Player` | `+0x2DC0`, `+0x2DC4` | viewport ID, `m_location` (0 local, 1 remote) |
| `Player` | `+0x3160` | `PlayerCineID m_playerCineID` |
| `Instance` | `+0x0`, `+0x44`, `+0x50` | position, `introUniqueID`, `uint64 m_componentID` |
| `Instance` | `+0x74`, `+0x80`, `+0xA8` | script object, net handle, `UserDataComponent *` |
| `UserDataComponent` | `+0x14` | for player instances, the `Player *` |

Usage pattern (**analysis**): many call sites pass a literal index 0 or ask for local info 0. The ones that matter for story co-op are `AGInstancePlayerNode` (script node "the player"), `NpcComponent::ForcePlayerAwareness` and `NpcComponent::Init`, `NtCinematic::EnableInputs`, the pause and options menus, `NtInput::IsActionPressed_1stLocalPlayer`, objective nag nodes and several render effects. Trigger volumes, the combat director, NPC senses and the seize system work on whole lists or on any instance.

A game with no network layer is "standalone": `cdc::NetManagerBase::IsStandalone` (`0x1A97F0`) is true when there is no com layer or RakNet cannot be used. `Instance::HasAuthority` (`0x2F5EE0`) is true for an instance with no net handle.

## Script system

Level logic has two layers that call each other (**analysis**):

1. A bytecode script VM (`cdc::ScriptManager`, `ScriptObject`, `ScriptExec`) with native classes registered from C++ (`Nt*` and `Ns*`).
2. ActionGraphs: node graphs, one `ActionGraphNode` subclass per node type, run by `ActionGraphManager`.

### Entry points

| RVA | Function | What it does |
|---|---|---|
| `0x2C8F60` | `void __thiscall cdc::ScriptManager::Update(float)` | Per-frame VM update (name) |
| `0x2C2410` | `ScriptObject * __thiscall cdc::ScriptManager::CreateObject(Symbol *, Symbol *)` | Instantiates a script class (name) |
| `0x2C4330` | `ScriptType * __thiscall cdc::ScriptManager::GetScriptType(Symbol *, Symbol *)` | Class lookup (name) |
| `0x2C7420` | `void __thiscall cdc::ScriptManager::RegisterNativeScriptType(NativeScriptType *)` | Binds a native class (name) |
| `0x2C3F00` | `Function * __thiscall cdc::ScriptObject::GetFunction(int, int)` | Virtual function lookup (name) |
| `0x2C0090` | `void __thiscall cdc::ScriptObject::CallFunction(Function *, int argc, DataValue *, void *ret)` | Calls script code from native code (name) |
| `0x2C5960` | `bool __thiscall cdc::ScriptExec::ProcessByteCode()` | Interpreter (name) |
| `0x4A0F40` | `void __thiscall ActionGraphManager::Process()` | Per-frame graph update (name) |
| `0x4A1370` | `void __thiscall ActionGraphInstance::ProcessMessageQueues()` | Delivers queued messages to nodes |
| `0x4A0810` | `void __thiscall ActionGraphNode::OutputData(int pin, void *data, AGNodeInputOutputType)` | Every signal or value leaving a node |
| `0x49D5E0` | `Instance * __thiscall ActionGraphNode::AG_GetInstance(ActionGraphInstanceHandle *, bool *)` | Resolves a node's instance input |
| `0x4A18D0` | `void __thiscall ActionGraphFactory::RegisterFactoryMethod(NodeEnum, factory, int)` | Node type registry (name) |

| RVA | Global |
|---|---|
| `0x1CE001C` | `cdc::ScriptManager::s_instance` |
| `0x1183870` | `ActionGraphManager` singleton object |
| `0x1DDA3D0` | `cdc::RunnableManager::s_instance` |
| `0x20C93DC` | `EventSystem::s_EventSystemSingleton` |

Script natives have the shape `__cdecl(void *self, int argc, DataValue *args, void *ret)`.

### Signals and messages

`OutputData` walks the output pin's connections, and for each one queues an `Activate` message on the destination node, sets the input bit and converts the value. `ProcessMessageQueues` pops the queue and calls the node's `ProcessMsg(AGMessageType, void *)`, then drains a post-process queue. `AGMessageType`: 0 Init, 1 Update, 2 Activate, 3 PostProcess, 4 Relocate, 5 Birth, 6 TriggerFromNet, 7 and 8 load success and fail.

| Structure | Offset | Field |
|---|---|---|
| `ActionGraphNode` | `+0x4`, `+0x8`, `+0xC` | inputs, outputs, owning `ActionGraphInstance *` |
| `ActionGraphNode` | `+0x10`, `+0x14`, `+0x18` | flags, active input mask, node index |
| `ActionGraphInstance` | `+0x30`, `+0x44` | node pointer array, node count |
| `ActionGraphInstance` | `+0x50`, `+0x60`, `+0x70` | intro ID, unit ID, `uint64` graph ID |

`AGSignalNode` is not a general signal bus: it enables or disables a stream portal signal in a unit. Cross-graph messaging uses `AGMessageSendNode` / `AGMessageReceiveNode`. `Instance::Post(int hash, int data)` (`0x2F97D0`) sends a message to an instance (name). `EventSystem` (`SendEvent` `0x53F000`, `RegisterForEvent` `0x53EA60`) is a second channel; the only string-literal events seen at call sites are `quickturn_end`, `combat_status_enter_combat` and `combat_status_exit_combat`.

### Player-related nodes

| Node ID | Node | Behaviour (**analysis**) |
|---|---|---|
| 153 | `AGInstancePlayerNode` | Outputs ID, viewport and controller of local info 0 only |
| 154 | `AGInstance1stLocalPlayerNode` | Same for local ID 0 |
| 155 | `AGInstance2ndLocalPlayerIDNode` | Same for local ID 1; keeps retrying each frame until it exists |
| 350 | `AGLocalPlayerNode` | Given an instance, reports controller number, viewport and whether it is local |
| 366, 367 | `AGGetNumberOfPlayers`, `AGGetPlayer` | Scan all players through `PlayerFilter` (`ScanPlayers` `0x505A80`), which counts only players that have a net player whose team is 4 or 5 |
| 369 | `AGGetCoopPlayers` | Outputs players 0 and 1, ordered by net handle so both machines agree |

The script native `NtMultiPlayerData` exposes `GetPlayer(int)`, `GetNumPlayers`, `GetClosestPlayerToInstance` and `GetClosestPlayerToLocation` over the same array.

Scenarios (`NsScenario`) are a thin script wrapper over `cdc::Scenario` (`+0x8` active, `+0x9` load, `+0xA` completed, `+0xB` failed). `Activate` `0x18CAC0`, `Complete` `0x18DCF0`, `Deactivate` `0x18E540`, each followed by the matching script callback. `Complete` also notifies the scenario manager script.

### How a mod would do it (unverified)

- Log level logic by hooking `OutputData`: graph ID at `this->m_agInstance + 0x70`, node index at `+0x18`, and the node vtable identifies the type.
- Replicate script progress by sending (graph ID, node index, input mask) from the host and calling `ActionGraphInstance::AddMessage` (`0x49E580`) on the client. Instance IDs inside data values must be translated.
- Redirect "the player" per graph by hooking the `ProcessMsg` of node 153. This changes every script that uses it, so most story graphs probably need the host player unchanged.

## Triggers

`TriggerManager::Process` (`0x30FC90`) runs volumes and planes each frame and loops over every entry of the player array (**analysis**).

| RVA | Function | What it does |
|---|---|---|
| `0x30B930` | `VolumeResult __cdecl TriggerManager::InstanceHitVolume(Instance *, NsTriggerVolumeBase *, bool, bool, Vector3 *, Vector3 *)` | Result: 0 outside, 1 inside, 2 enter, 3 exit (body not read) |
| `0x30B500` | `bool __cdecl TriggerManager::InstanceHitPlane(Instance *, NsTriggerPlaneBase *, bool *side, Vector3 *, float, bool)` | Plane crossing (name) |
| `0x311B50` | `void __cdecl TriggerManager::ProcessPlayerGroups(NsTriggerVolumeBase *, bool *inside)` | Per team: are all of its players inside |
| `0x311FC0` | `void __cdecl TriggerManager::PushTriggerEvent(EventType, NsInstance *volume, NsInstance *who, NtTriggerType, Array *nodes)` | Queues a script event (name) |
| `0x6E7250` | `void __thiscall _NsTriggerVolumeBase::OnPlayerInNative(NsInstance *, NtTriggerType)` | Calls the script handler with the entering instance |
| `0x302BB0` | `void __cdecl TriggerManager::AddTrackedObjectInstance(Instance *)` | Tracks a non-player object (name) |

Globals: `s_planes` `0x1DC08A8`, `s_volumes` `0x1DC10A8`, `s_numPlanes` `0x1DC18A8`, `s_numVolumes` `0x1DC18AC`, event list `0xE57530`.

Volume flags (`NsTriggerVolumeBase + 0x60`):

| Bit | Meaning |
|---|---|
| `0x80000000` / `0x10000000` | enabled / was enabled for players |
| `0x40000000` / `0x08000000` | enabled / was enabled for instances |
| `0x20000000` / `0x04000000` | enabled / was enabled for duplicas (remote copies) |
| `0x01000000` | enabled for dead players |

Plane flags (`NsTriggerPlaneBase + 0x24`): `0x80000000` enabled, `0x40000000` for players, `0x20000000` for duplicas.

Rules for a player against a volume (**analysis**):

- A distance pre-cull, then `InstanceHitVolume`.
- Dead players are skipped unless the volume has the dead-player flag. In a networked session hidden (no-draw) players are skipped the same way.
- An instance without authority is skipped unless a duplica flag is set.
- Each player entering raises its own `kOnPlayerIn` with that player's instance. Event types: 0 enter, 1 exit, 2/3 instance enter/exit, 4/5 player in/out, 6/7 dead player in/out, 8/9 instance in/out.
- The all-players-inside test counts teams 1 to 12, read from the instance data; a team 0 player is ignored. It runs for a volume when a player entered or left it that frame, or when `s_bRefreshPlayerGroups` is set.

`Process` keeps per-player work in fixed stack arrays of 8 entries with no bound check, and `ProcessPlayerGroups` returns early above 8 players.

### How a mod would do it (unverified)

- A second player added to the player array is seen by triggers with no hook.
- One-shot script handlers may run again, or for the wrong player, when the second player enters. Filter at `OnPlayerInNative` (`0x6E7250`) and `void __thiscall OnPlayerOutNative(NsInstance *, NtTriggerType)` (`0x6E72E0`), for example pass only the host, or delay until both are inside.
- A second player with a remote net handle will not fire ordinary volumes on the other machine. Either keep the event host-only and replicate its effect, or set the duplica bit on volumes.

## Cinematics

Scripts drive cinematics through `NtCinematic`, a handle to `_NtCineImpl` (`+0x0` cine index, `+0x4` stream handle, `+0x8` unit ID). One `cdc::CinematicHandler` plays the stream.

| RVA | Function | What it does |
|---|---|---|
| `0x195A90` | `bool __thiscall _NtCineImpl::Play(bool loadIfNeeded)` | Creates and plays the stream |
| `0x19DF90` | `void __thiscall _NtCineImpl::Stop()` | Stops it |
| `0x115E70` | `void __thiscall cdc::CinematicHandlerImpl::NextFrame()` | Decodes a frame; calls `TakeControl` |
| `0x118670` | `void __thiscall cdc::CinematicHandlerImpl::TakeControl()` | Claims actors: detaches players from markup, moving platforms and jump targets, adjusts collision, sets the in-cine flag |
| `0x117680` | `void __thiscall cdc::CinematicHandlerImpl::ReleaseControl()` | Restores actors and places them (`kPlayerMoveType_CineEnd`) |
| `0x116610` | `bool __thiscall cdc::CinematicHandler::OnStreamStop()` | Calls `ReleaseControl` |
| `0x115C70` | `bool __thiscall cdc::CinematicHandler::IsCinematicPlaying(bool)` | Playing test |
| `0x115BF0` | `bool __thiscall cdc::CinematicHandlerImpl::IsCinematicDirectingPlayer()` | True if any animated actor is a player |
| `0x1137D0` | `bool __cdecl CDCCine_IsCinematicPlaying()` | Global playing test, no arguments |
| `0x3C3CA0` | `Instance * __cdecl WORLD_GetCinematicInstance(int cineId, int inventoryId)` | Maps a cine actor ID to a player or its held item |

Detection (**analysis**): the handler pointer is at `0x1DDBF7C` (`gameTrackerX + 0xEC`).

| Offset in handler | Field |
|---|---|
| `+0x2C` | current frame, -1 when idle |
| `+0x30` | frame count |
| `+0x10C` | camera cut this frame |
| `+0x10D` | playing flag |

Playing means `[+0x10D] != 0 && [+0x2C] != -1`. The named value `PlayerStatus_IsInCine` (key at `0x1DDC448`) is written only by `TakeControl` and `ReleaseControl`.

Skipping: no in-engine cinematic skip routine was found by name, and the pause menu only tests for a playing cinematic or movie to restrict its own entries in standalone. Bink movies have one (`cdc::MOVIE_AllowSkip` `0x1857B0`, flag `0xB0274A`, set from the script movie node). Cinematics also support loop points, and a channel in the cine data scales game time (`DirectTime` `0x1150B0`).

Actors: a cine actor with a negative ID is resolved by player cine ID. `LocalPlayer` (-1) means array index 0; -2 to -5 are female and male players A and B, matched on `m_playerCineID` (**analysis**). Whether campaign cinematics use only -1 is **unverified**.

### How a mod would do it (unverified)

- Sync start by hooking `_NtCineImpl::Play`, sending (unit ID, cine index), and calling the same play path on the peer.
- Treat `TakeControl` to `ReleaseControl` as the window in which to hide or freeze the second player, then place that player next to the host after `ReleaseControl`.
- A shared skip would need `_NtCineImpl::Stop` plus whatever the script waits on (`NtCinematic::WaitForEnd` `0x19EC00`). Stopping early may leave script state behind.

## Button-press sequences and scripted movement

No class or data type is named QTE. The pieces found (**analysis**):

- Script-driven prompts read input through nodes such as `MiscInputAction` (`ProcessMsg` `0x4BA410`), which queries `INPUT_ActionRequested(controller, action, -1)` for the controller set on the node, so it follows one controller.
- Grabs and struggles use the seize system: a per-session meter and state machine with per-actor data, keyed by instance.

| RVA | Function | What it does |
|---|---|---|
| `0x5393B0` | `bool __cdecl Seize_IsActorInSeize(Instance *)` | State is not before start, completed or error |
| `0x539390` | `bool __cdecl Seize_IsActorInInputWindow(Instance *)` | State is meter action (3) |
| `0x5391B0` | `INPUTACTION __cdecl Seize_GetSeizeInputActionForActor(Instance *)` | The action the actor must press |
| `0x5392F0` | `bool __cdecl Seize_IsAPlayerFree(Instance *)` | Is another living player outside a seize; always true in standalone |
| `0x4CA7F0` | `void __thiscall AGInput_CheckRequestedInputAction::ProcessMsg(AGMessageType, void *)` | Script-side seize input check for a given instance |

Hosted interactive sequences (scripted traversal and set pieces) are started by `AGInteractiveSequenceToggle` (`SetHostedInteractiveSequenceMode` `0x506860`) on the player instance wired into the node, by setting an animation graph goal.

Forced movement (name) goes through `Player::PositionChange` (`0x57DD70`), `Player::RotationChange` (`0x5882B0`) and `Player::AddDesiredMovement` (`0x559B50`), each taking a `PlayerMoveType`: 0 controlled, 1 automatic, 2 ride, 3 unexpected, 4 animated, 5 network, 6 scripted, 7 cine end.

Input can be injected per player through `UniversalController` (`Player + 0x2338`): `SetActionData` `0x342760`, `SetAction` `0x342650`, `Enable` `0x32AA10`, `Disable` `0x32A0A0`. Sources: 0 input, 1 AI, 2 network, 3 script. When an enabled higher-numbered source owns an action, a lower one is ignored (**analysis**). `DisableActionTracking` (`0x32A0C0`) blocks actions (name). `SetActionData` was not read; the precedence rule was read in `SetAction`.

### How a mod would do it (unverified)

- Drive the second player with source 2.
- Run a scripted sequence on the triggering player only and send the peer the resulting position, rather than running the same graph twice.
- For seizes, forward the remote player's button presses into that player's controller and keep the meter authoritative on the host.

## AI

### Target selection

| RVA | Function | What it does |
|---|---|---|
| `0x3B7B40` | `Instance * __thiscall NpcComponent::Target_FindBest(bool)` | Picks the NPC's target |
| `0x3B8BD0` | `bool __thiscall NpcComponent::Target_IsValid(Instance *)` | Alive, enemy team, squad rules, reachability |
| `0x36F3B0` | `float __thiscall NpcComponent::ComputeInstanceTargetValue(Vector3 *, Instance *)` | Score; lower wins |
| `0x3B7670` | `void __thiscall NpcComponent::Target_Commit(Instance *)` | Applies the choice (name) |
| `0x3ACED0` | `void __thiscall NpcComponent::SetForcedCombatTarget(Instance *)` | Overrides selection; null clears |
| `0x502130` | `void __thiscall NpcComponent::NextAttack_ForceTarget(Instance *)` | Stores the next-attack target |
| `0x377BF0` | `void __thiscall NpcComponent::ForcePlayerAwareness(bool)` | Forces awareness of local player 0 only |
| `0x35EE30` | `void __cdecl SenSys::SenseSystem::AddSensibleInstance(Instance *, bool)` | Makes an instance perceivable by NPCs |
| `0x35E2A0` | `void __cdecl SenSys::SenseSystem::AddForcedInput(Array<InstanceRef> *, Instance *, bool)` | Forced awareness entry for one instance (name) |
| `0x3ABE40`, `0x3B9B40` | `SenSys::SenseSystem::SensibleTest`, `Test` | Sense update over the sensible list (name), or a physics box query |
| `0x6CF290` | `GameTeam __cdecl GameTeam::GetGameTeam(Instance *)` | Player, NPC, team component or object team |
| `0x6D1170` | `bool __cdecl GameTeam::TeamsAreEnemies(GameTeam, GameTeam)` | Uses the combat director's team table |

`Target_FindBest` returns the forced combat target if one resolves. Otherwise it runs the sense system, scores each sensed instance, keeps the current best with some stickiness, and consults the squad target and the director's attacker limits (**analysis**). `Player::Init()` (`0x574C50`) registers every player instance as sensible, so a second player with a hostile team is a candidate with no extra code (**analysis**; behaviour in game **unverified**). Teams: 0 none, 3 human, 4 survivor, 5 invader, 6 scavenger, 7 Oni.

| `NpcComponent` offset | Field |
|---|---|
| `+0x104` | `Instance * m_pInstance` |
| `+0x200` | sense system (`+0xC4` in it: enabled) |
| `+0x2D8` | team |
| `+0x2E0`, `+0x2E8` | best target, current target (`InstanceRef`) |
| `+0x358` | aggro table |
| `+0xBA8` | next-attack forced target |
| `+0xFD0` | forced combat target |
| `+0x1028` | squad |

Sensible instance list: `0xE58AE4`.

### Combat director

`BattleConductor` (pointer at `0x10C5524`) holds up to 8 targets, not one player (**analysis**).

| Offset | Field |
|---|---|
| `+0x30` | `TargetInfo[8]`, stride `0x1A8`: target ref, attack info, attacker count |
| `+0x1840` | per-survivor info map |
| `+0x1870` | wave target position |
| `+0x1880` | target count |
| `+0x1886` | bit: attacks on player enabled; bit: wave target set |

`AddTarget` (`0x35EE70`) appends a slot without checking the limit of 8, and its only direct caller is `AttackTarget` (`0x3626C0`, body not read). `FindTarget` (`0x377030`) returns its slot and drops entries whose instance is gone.

Single-player assumptions found (**analysis**): `NpcComponent::ForcePlayerAwareness`, the matching forced-awareness flag in `NpcComponent::Init`, NPC threat awareness (`NpcComponentThreat`) which reads the player on the full-screen viewport, and script nodes fed by "the player". Spawner and hunt critter code calls the closest-player or get-player accessors.

Script nodes that drive AI, and the calls they make (**analysis**):

| Node | Call |
|---|---|
| `AGNPCSetForcedCombatTarget` | `NpcComponent::SetForcedCombatTarget(target)`, or null to stop; can also stop the running action plan |
| `AGNPCSetForcedInstanceAwareness` | `SenSys::SenseSystem::AddForcedInput(&npc->m_senseSystem.m_forcedInputs, instance, on)` for any instance, plus `ForcePlayerAwareness(on)` if the node asks |
| `AGBattleConductor_EnableAttacksOnPlayer` | Sets or clears the director's attacks-on-player bit (one global bit) |

`NsSquadBase::SetForcedTarget` (`0x63A8E0`) sets a squad's target. `DisablePlayerAsTarget` / `EnablePlayerAsTarget` (`0x635200` / `0x635550`) set and clear one squad flag.

The binary also has NPC replication classes (`NetAI`, with best and current target send and receive, and `NetInstance`). Whether they can be switched on for campaign NPCs is **unverified**.

### How a mod would do it (unverified)

- Register the second player through the normal player creation path so it is sensible and on the survivor team.
- Wherever `ForcePlayerAwareness` runs, call `AddForcedInput` for the second player too.
- For host-authoritative AI, send each NPC's current target from the host and apply it with `SetForcedCombatTarget` on the client.
- To balance aggro, post-process `ComputeInstanceTargetValue` for the two players.

## Developer features and command line

"Reachable" is judged from direct calls and code references to data. A function pointer stored in a static table would not show, so "no direct caller" does not prove it is unreachable.

### Command line

`MyWinMain` (`0x13D1A0`) lowercases the command line and looks for these (strings and tests are **analysis**, effects are by name):

| Switch | Effect |
|---|---|
| `-nolauncher` | Skip the launcher |
| `-benchmark`, `-benchmarkini <file>` | Run the benchmark |
| `-loop` | Loop the benchmark |
| `-dxdiag` | Diagnostics path |
| `-relaunchmce` | Relaunch path |

Also parsed: `-join_lobby=<id>` (`NetPCSessionManager::Init` `0x3E5200`), and in the platform layer `-noepic`, `-AUTH_LOGIN`, `-AUTH_PASSWORD`, `-AUTH_TYPE`, `-epicapp`, `-epicenv`, `-epicuserid`, `-epicusername`, `-epiclocale`, `-DevPort`, `-DevCredentials` (`nx::NxEpicImpl::ParseCommandLine` `0x8DDEA0`). No switch for a debug menu, level select or cheats was found. That any listed switch behaves as described at runtime is **unverified**.

### Cheats and debug functions

| RVA | Item | State |
|---|---|---|
| `0x326120` to `0x3272D0` | 17 `DEBUG_HURD_*` functions: skills, skill points, salvage, weapon upgrades, injure and heal | No direct caller; referenced by the debug menu tables below. `__cdecl`, no arguments |
| `0x326030` | `DEBUG_ReloadCurrentLevel()` | No direct caller |
| `0x326020` | `DEBUG_EndGameNow(int *)` | Sets bit `0x100` in a `gameTrackerX` flag word; no direct caller |
| `0x329F40` | `DEBUG_MoveInstanceToPlayer(Instance *anchor, Instance *moved)` | Called by the vehicle helper; places the instance near the anchor |
| `0x18E9C0` | `NsGameGlobalsBase::DebugTriggerUnitCheat(int)` | Script native; forwards to the current unit script's `OnDebugCheat` (`0x6E6070`) |
| `0x5CDA30` | `PSCCF_IsInCheatMode` | Player state condition reading bit 3 of `Player + 0x60`; the writer was not identified |
| `0x1492E0` | `EnableDebugSectionIfAppropriate` | Gutted: only marks input sections changed |
| `0x1D75B0` | `cdc::HealthComponent::SetInvincible` | One direct caller; body not read. Candidate god-mode call (name) |

Debug menu remains: the binary holds menu strings such as `HURD Menu...` (`0x97C0C0`) and `FreeCam Zoom/DOF Menu` (`0x964330`), and a `cdc::optionsMenu` table (`0xB02110`). The line record is `DebugMenuLine` (`+0x0` type, `+0x4` lower, `+0x8` upper, `+0xC` text, `+0x10` variable pointer, `+0x14` bit mask). The `DEBUG_HURD_*` pointers sit in `DebugMenuLine` tables that link to each other: `debugHURDMenu` `0xE579D8`, `debugHURDSkillsMenu` `0xE57AC8`, `debugHURDWeaponsMenu` `0xE57BD0`, `debugHURDUnlockablesMenu` `0xE57C90`, beside `levelSelectMenu` `0xE57A80` and `debugActionGraphMenu` `0xE57A50`. `FreeCameraController::DoZoomDOFMenu` (`0xFD150`) uses the `FreeCam Zoom/DOF Menu` string. No code that draws the tables was identified. `AGDebugMenuTriggerNode` can still be created from data but has no message handling of its own.

### Debug input and free camera

Both `INPUT_ActionRequested` (`0x14AB80`) and `INPUT_DebugActionPressed` (`0x14AE60`) return false unless their last argument equals `s_programmerDebugMode` (`0xB022DC`), which no code writes. Gameplay passes -1, so the value is presumably -1 and debug actions pass the same gate (**unverified**). Whether any key is mapped to the debug action IDs depends on input data.

`FreeCameraController` is intact (controller type 0). It is built by `MakeControllerByType(uint64 instanceId, int type)` (`0x104170`) and installed by `void __thiscall CameraComponent::ChangeCineControllerByType(int type, CamTransitionParams *)` (`0xF7010`), whose only caller is the cinematic camera takeover (**analysis**). Its `Process` (`0x106490`) reads actions `0x68`, `0x69` and debug actions `0x5E`, `0x5F`, `0x60`, `0x61`, `0x67`. The developer toggle object `FreeCamMode::s_freeCamMode` (`0xE71118`) has no code references to it or its fields beyond construction, so no toggle code was found. `CameraManager` pointer: `0xED5A10`; `GetActiveComponent(uint)` `0xFE060`.

A mod would call `ChangeCineControllerByType(0, params)` on the active camera component and feed the controller's actions (**unverified**).

## Open

| Question | Runtime test that settles it |
|---|---|
| Which player node do campaign scripts use (153, 154)? | Break at `OutputData` filtered to node types 153 to 155 and 369, load a campaign level, log graph IDs |
| Do triggers fire correctly for a second player? | Add a second player, walk it alone into a volume, break at `0x6E7250` and compare the instance argument |
| Do one-shot handlers re-run for the second entry? | Same setup, enter with player 1 then player 2 at a checkpoint trigger, watch for a second activation |
| Which cine actor IDs does campaign data use? | Log the first argument of `0x3C3CA0` through the opening chapters |
| Does stopping a cinematic early break progression? | Call `_NtCineImpl::Stop` mid-cine at `0x19DF90` and check that the script continues |
| Are campaign button prompts built on the input nodes or on the seize system? | Break at `0x4BA410`, `0x4CA7F0` and `0x5391B0` during the first trap and the first wolf attack |
| Do NPCs attack a second player unprompted? | Spawn it near a hostile group, watch `NpcComponent + 0x2E8` |
| Is `s_programmerDebugMode` -1? | Read `0xB022DC` in the running game |
| Are the free camera and debug actions bound? | Install controller type 0 with a debugger, press keys and pad buttons, watch the action results |
| Do the `DEBUG_HURD_*` functions work? | Call `0x326B50` from an injected thread on the game loop and check salvage |
| Does the combat director cope with two survivors? | Start a fight with both, watch the target count at `+0x1880` |
| Can `NetAI` run for campaign NPCs? | Break at `0x3FA440` in a multiplayer match, then try the same creation in a campaign level |
