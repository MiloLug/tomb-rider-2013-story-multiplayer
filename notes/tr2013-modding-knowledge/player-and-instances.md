# Players and instances

This note covers how the game represents entities and Lara, how to reach the player from a DLL, which code assumes a single player, how instances and player instances are created and removed, and how to read or change transform, health, inventory and progression. Addresses are RVAs. Statements are **analysis** (read in the game code) unless marked **unverified** (inference or runtime behaviour). Nothing here has been run. `__thiscall` takes `this` in ECX; functions written as returning a struct take a hidden first stack argument that receives it.

## 1. Object model

| Type | Size | What it is | How to reach it |
|---|---|---|---|
| `Instance` | 0xc0 | Any live entity (prop, NPC, weapon, Lara) | instance pool, handles |
| `Object` | 0x68 | Loaded type: models, animations, tuning data. Shared by instances | `Instance+0x40` |
| `NsInstance` | 0x24 | Script-side wrapper around one `Instance` | `NsInstance+0x20` is the `Instance*`; `Instance+0x74` holds the reverse script reference (a garbage-collector pointer, not for direct use) |
| `Player` | 0x3170 | Gameplay controller object for one Lara instance | `Instance+0xa8` (user data component), then `+0x14` |
| `PlayerProp` | 0x323c | Tuning data of the player object type, shared, not per player | `Instance+0x64` after player init (it is replaced with `Object+0x48`) |
| `PlayerInfo` | 0x4a0 | Login slot: profile, skills, pointer to the local `Player` | `PlayerInfoManager` arrays |

### Instance fields

| Offset | Type | Field |
|---|---|---|
| +0x00 | Vector3 (4 floats) | position, Z is up |
| +0x10 | Vector3 | previous position |
| +0x20 | Euler (4 floats) | rotation; yaw is Z at +0x28 |
| +0x40 | Object* | type |
| +0x44 / +0x48 | int | level placement ID / runtime instance ID |
| +0x50 | u64 | handle, also the key for every component manager |
| +0x5e | u16 flags | 0x1 remove pending, 0x10 cinematic actor, 0x400 is player, 0x800 is NPC, 0x4000 corpse |
| +0x60 / +0x68 | Instance* | owner / parent |
| +0x64 | void* | per-type data |
| +0x74 | handle | script object |
| +0x80 | u64 | network handle |
| +0xa8 | UserDataComponent* | `+0x14` is the `Player*` on player instances |

### Instance pool

The pool at `0x1d249e0` is `InstanceManager::s_instanceManager` (`0x1d249c0`) `+0x20`: a fixed array of 3000 slots, stride 0xd0.

| Slot offset | Type | Field |
|---|---|---|
| +0x00 | Instance | the entity (0xc0 bytes) |
| +0xc0 / +0xc2 | u16 | previous / next live slot, 0xffff ends the list |
| +0xc8 | u64 | handle: low dword is the slot index, high dword a generation. In a free slot it holds the free-list link |

| RVA | Global |
|---|---|
| `0x1dbcf60` | live count (u32) |
| `0x1dbcf64` | high-water mark (u32) |
| `0x1dbcff8` | index of the first live slot (u16) |
| `0x1dbd000` | next instance ID (int) |

Iterate live instances from the head index through `+0xc2`. A handle is valid when its low dword is below 3000 and both dwords equal the slot's `+0xc8`.

| RVA | Name | Signature | Use |
|---|---|---|---|
| `0xdd930` | InstanceManager::TryToGet | `Instance* __cdecl (u64 handle)` | resolve a handle, null if stale |
| `0x2ee6c0` | InstanceManager::CreateInstance | `Instance* __cdecl ()` | raw slot only, no components; do not call directly |
| `0x2fc6d0` | InstanceManager::RemoveInstance | `void __cdecl (u64 handle)` | frees a slot, no cleanup of game references; do not call directly |
| `0x2f3240` | Instance::Find | `Instance* __cdecl (int placementID)` | find a level-placed instance |

## 2. Getting the player

| RVA | Global | Type |
|---|---|---|
| `0x20c96d8` | PlayerManager::s_pPlayerManager | PlayerManager* |
| `0x20c96d4` | PlayerInfoManager::s_instance | PlayerInfoManager* |
| `0x20c96dc` | PlayerSpawnManager::s_instance | PlayerSpawnManager* |

`PlayerManager` is `{ Array<Player*> at +0x0, int currentControllerID at +0xc }`. The array is `{ u32 count, u32 capacity, Player** data }`, so it is dynamic and `PlayerManager` itself has no two-player limit.

```
pm     = *(base + 0x20c96d8)
player = pm && *(u32*)pm > 0 ? (*(void***)(pm + 8))[0] : null
inst   = *(Instance**)(player + 0x230c)
```

| RVA | Name | Signature | Returns |
|---|---|---|---|
| `0x56db10` | PlayerManager::GetPlayer | `Player* __thiscall (u32 index)` | by array index |
| `0x56c0a0` | PlayerManager::GetLocalPlayer | `Player* __thiscall (u32 n)` | n-th player with location local |
| `0x56abd0` | PlayerManager::GetClosestPlayer | `Player* __thiscall (Vector3* pos)` | nearest player |
| `0x37acf0` | GetClosestPlayer | `Instance* __cdecl (Vector3* pos)` | nearest player instance |

### Player fields

| Offset | Type | Field |
|---|---|---|
| +0x64 | int | control flags |
| +0x21a0 | bool | isDead |
| +0x230c | Instance* | own instance |
| +0x2310 | InventoryComponent* | weapons, ammo, salvage |
| +0x2314 / +0x2318 | CombatManager* / AimController* | per player |
| +0x2324 | PlayerStateControl* | movement state machine |
| +0x2328 | CSenseManager* | per player |
| +0x2330 | PlayerControl* | `{ bool enabled, int controllerID (+4), Instance* (+8) }`; null on remote players |
| +0x2334 / +0x2338 | FilteredInput* / UniversalController* | input; `UniversalController+0x10` is the input device ID |
| +0x2354 | PlayerExperience | XP, level, skill points |
| +0x2dc0 | ScreenID | viewport |
| +0x2dc4 | enum | 0 local, 1 remote |
| +0x316c | Instance* | hair instance |

The constructor (`0x556730`, `Player* __thiscall (Instance*)`) sets location to local and changes it to remote only when the instance has a `NetPlayer` marked as a replica. Remote players get no `PlayerControl`, no `PlayerInjuryController` and no `InstinctManager`.

## 3. Code that assumes one player

### Accessors and caller counts

Counts are distinct calling functions (call sites). Inlined copies of these accessors are not counted.

| RVA | Accessor | Callers | Single-player risk |
|---|---|---|---|
| `0x56db10` | PlayerManager::GetPlayer(i) | 150 (181) | at least 60 uses with a constant index 0, in 42 functions; the rest loop |
| `0x56c0a0` | PlayerManager::GetLocalPlayer(n) | 10 (14) | menus, metrics, score |
| `0x22a3c0` | PlayerInfo::GetLocalPlayer | 44 (60) | used on the first login slot by menus, profile, NPC and input code |
| `0x56c120` | PlayerInfoManager::GetLocalPlayerInfo() | 32 (32) | always the slot with station ID 0 |
| `0x56c0e0` | PlayerInfoManager::GetLocalPlayerInfo(stationID) | 14 (15) | explicit |
| `0x56c060` | PlayerInfoManager::GetLocalNetPlayerInfo | 62 (72) | multiplayer only |
| `0x56d0c0` | Player::GetNetPlayer | 154 (280) | null without a session |
| `0x56dc80` | Player::GetPlayerInfo | 38 (45) | local players all get slot 0; remote without `NetPlayer` gets null |
| `0x56df00` | Player::GetPlayerPersistentData | 34 (35) | null when GetPlayerInfo is null |
| `0x56e070` | Player::GetPlayerProfile | 24 (42) | same |

`PlayerManager::s_pPlayerManager` itself is referenced by 200 functions, `PlayerInfoManager::s_instance` by 140.

### Functions using player 0 directly

| Area | Functions (RVA) |
|---|---|
| Game loop, level flow | CompleteLevelLoadAndInit `0x329a30`, DisplayGameElements `0x32a1a0`, ProcessModePauseWaitForInstancesAlive `0x33dcd0`, ResetIntros_Restart `0x3405c0`, _ProcessModePauseGameWorld `0x346060`, _ProcessModePaused `0x346140`, _ProcessFXDynamic `0x345910`, _ProcessFXStatic `0x345c90`, ProcessPendingLoadRequests `0x682180` |
| Save | PrepareGlobalSaveData `0x57f720` (checkpoint comes from player 0) |
| Damage | HealthComponent::ApplyDamage `0x1c21b0` (default blame instance) |
| Objectives | GameObjectiveNode `0x4bfd00`, GameObjectiveNagNode (`0x4fd080` to `0x50aea0`) |
| Script graph nodes | SoundVocal `0x4a68a0`, `0x4b80d0`, GetCoopPlayers `0x4b3630`, PlayerGetTeamID `0x4b74c0`, SetHairProfile `0x4c7bd0`, SoundMicrophone `0x4c9d80`, SetHairObject `0x4cd0d0` |
| Rendering | LightRenderer::RenderLight `0x17bbb0`, hair drawable `0x239fa0`, GetLightingMode `0x2f4d70`, CalculateLODDistanceScale `0x617110`, lens blur `0x620f90`, bendie process `0x1712f0` |
| Audio, input | NtMicrophone `0x18a9c0`, SOUND_GetBestMicrophone `0x2dd280`, PC input PollActions `0x14cd20` |
| Combat | Seize_SetBackupDefenderForNpcAttacker `0x539490`, PlayerCombatStatus::SetStatus `0x58c630` |

### Other single-player structures

- `LoginTicketManager` (`0x20c97d0`) is created with one ticket (ID 0), so a second single-player login fails at `PlayerInfoManager::PlayerLogin` (`0x57d780`).
- `Player` builds its `FilteredInput` (`0x555e10`) with stick ID 0 for every player.
- `INPUT_instances` (`0x107fa14`) is an array of one `InputSystem*`. `Player::Init` copies `PlayerManager::currentControllerID` into `PlayerControl.controllerID` and `UniversalController::SetInputDeviceID` (`0x342c30`) unless it is -1; the latter indexes `INPUT_instances` with it, so any ID other than 0 reads outside the array. -1 is not safe either: `Player::PreProcessLocalPlayer` (`0x57F4C0`, every frame for a local player) and `Player::ProcessController` (`0x583070`, whenever `PlayerControl.m_bEnabled` is set) index it without a check, and slot -1 (`0x107FA10`) holds `cdc::PCInputActionHandler::s_pInstance`, an object of another type.
- The save header holds one checkpoint.
- Script graph node `AGInstance1stLocalPlayerNode` (`0x4c7660`) resolves "the player" as login slot 0's `Player`. `AGLocalPlayerNode` (`0x4cec20`) takes an instance and reports its controller ID and viewport.
- `MapManager` (`0x20d0560`) holds one `Player*` at +0, supplied by `MapManager::StartMap` (`0x6aa570`) when the map opens.
- `Player+0x3160` (cinematic player ID) is constructed with the local-player value; `PlayerManager::GetPlayerByCineID` (`0x56db80`) looks players up by it.
- `Player::Init` sizes static `MarkupDetection` scratch arrays shared by all players.
- Spawning and reload code re-creates only the players listed in `PlayerInfoManager` local infos.
- `GlobalSaveTracker` holds 8 player save blocks indexed by input device ID, and returns none for remote players.
- `PlayerManager::UpdateViewports` (`0x594640`) splits the screen as soon as two players are local: 1 gives full screen, 2 a two-way split, 3 or 4 a 2x2 grid. It is called from `Player::InitDM` (`0x575990`), `PlayerSpawnManager::Process` and `NotifyPlayerRemoved`. The movie check it makes before splitting always returns false in this build.

## 4. Loading types, creating and removing instances

### Object types

Loading is asynchronous and reference counted. `ObjectTracker` is `{ resolve (+0), name (+4), Object* (+8), int id (+0xc), short status (+0x10), int refcount (+0x14) }`; status 2 means loaded.

| RVA | Name | Signature |
|---|---|---|
| `0x1c9e30` | cdc::ObjectManager::GetObjectID | `int __cdecl (char* name)`, 0 if unknown |
| `0x1cfb00` | cdc::ObjectManager::LoadObject | `bool __cdecl (int id, callback, void*, void*, Priority, bool)`; true when already loaded (adds a reference) |
| `0x1cfae0` | cdc::ObjectManager::LoadObject | `bool __cdecl (int id)` |
| `0x1c8f80` | cdc::ObjectManager::FindLoadedObject | `Object* __cdecl (int id)` |
| `0x1c9020` | cdc::ObjectManager::FindObject | `ObjectTracker* __cdecl (int id)` |
| `0x1d55e0` | cdc::ObjectManager::ReleaseObject | `void __cdecl (int id)` |

The campaign's player object ID comes from level data through `GetBirthArgs`; read it from a live Lara as `Instance+0x40`, then `Object+0xc`. The spawn manager names `laracroft` as the one object it does not load on request. Level placements used as player start points have the object name `player`.

### Creating instances

| RVA | Name | Signature | Use |
|---|---|---|---|
| `0x2ed310` | Instance::BirthObjectNoParent | `Instance* __cdecl (u32 streamUnit, Vector3* pos, Euler* rot, IntroData*, Object*, int, int, bool initScript, NetBirthParams*)` | standard runtime spawn (13 callers) |
| `0x2ed340` | Instance::BirthObjectWithParent | `Instance* __cdecl (Instance* parent, Object*, int, int, bool, NetBirthParams*)` | attached spawn |
| `0x3203c0` | Instance::BirthObjectInstance | `Instance* __cdecl (InstanceBirthParams*)` | used for the hair instance |
| `0x48ddc0` | BirthInstance | `Instance* __cdecl (Object*, IntroData*, u32 scriptType, int streamUnit, Vector3*, Euler*, int group)` | returns null on a network client |
| `0x48dec0` | BirthInstanceUsingSpawnPoint | `Instance* __cdecl (Object*, IntroData*, u32, int, SpawnPoint*, CustomSpawnLocation*, int)` | spawner path |
| `0x2f7320` | Instance::IntroduceInstance | `Instance* __cdecl (Intro*, short streamUnit, script ref, bool force, NetBirthParams*)` | bring a level placement to life |
| `0x2f7880` | Instance::IntroduceInstance | `Instance* __cdecl (Intro*, short streamUnit, bool force, NetBirthParams*)` | same without a script ref |

`IntroduceInstance` returns null if the placement is already live, saved as dead, or its object is not loaded.

### Removing instances

| RVA | Name | Signature | Use |
|---|---|---|---|
| `0x2f10d0` | Instance::EnableRemove | `void __thiscall ()` | queue for removal |
| `0x2ed820` | Instance::CleanUpInstanceList | signature not established | cleanup pass that processes the queue |
| `0x2fb6d0` | Instance::ReallyRemoveInstance | `void __thiscall (bool, bool)` | actual teardown |
| `0x38a9a0` | Instance::KillInstance | `void __thiscall ()` | gameplay death of an entity |
| `0x5873f0` | PlayerSpawnManager::RemovePlayerAsync | `void __thiscall (Instance*)` | player removal |

Player instances have the object component no-remove flag set; `RemovePlayerAsync` clears it before `EnableRemove`.

### Enemy and object spawners

| RVA | Name | Signature | Player dependence |
|---|---|---|---|
| `0x491230` | SpawnManager::Spawn | `Instance* __thiscall (int count, bool)` | picks spawn points around `GetClosestPlayer(spawner position)`; births through `BirthInstanceUsingSpawnPoint` |
| `0x4915c0` | SpawnManager::SpawnNearInstance | `Instance* __thiscall (Instance*, SpawnInfo*, int)` | explicit target |
| `0x490910` | SpawnManager::CheckChildren | `void __thiscall ()` | despawns children beyond their remove distance from the closest active camera |
| `0x490b50` | SpawnManager::DespawnAll | `void __thiscall ()` | |
| `0x63ba90` | NsSpawnManagerBase::SpawnNearPlayer | `void __thiscall (NtSpawnList*, NsPlayerBase*)` | script names the player |

`AGSpawnManager` (`0x4b3de0`) is the script graph front end. A partner without a camera of her own would not keep enemies near her alive: they are removed by distance from the host's camera (**unverified**).

### Player spawn path

The player object is object family 0x82, registered with `Player::Init` `0x5757a0`, `Player::Process` `0x5803d0`, `Player::Post` `0x57e200`, `Player::Query` `0x585ec0` and `Player::AdditionalCollide` `0x55aba0`. Creating any instance of this family runs `Player::Init`, which calls `PlayerManager::AddPlayer` (`0x55a160`), which constructs the `Player`.

Campaign flow: `PlayerManager::IntroducePlayers` (`0x576930`), then `PlayerInfoManager::BirthLocalPlayers` (`0x55e060`), then `PlayerSpawnManager::IntroducePlayerAsync`, then `PlayerSpawnManager::Process` on a later frame. After a reload, `PlayerInfoManager::ResetLocalPlayers` (`0x5879c0`) or `IntroducePlayers` repeats it.

| RVA | Name | Signature | What it does |
|---|---|---|---|
| `0x576890` | IntroducePlayerAsync | `PlayerTicket __thiscall (PlayerRequest*)` | queues a request; loads the object unless it is `laracroft` |
| `0x581bc0` | Process | `void __thiscall ()` | waits for object and child objects, then introduces |
| `0x5766e0` | IntroducePlayer(request) | `bool __thiscall (PlayerRequest*)` | spawn, then save data or level data, then DLC traits and the `player_instance_added` event |
| `0x5764f0` | IntroducePlayer | `Player* __thiscall (u64 netHandle, Vector3* pos, Euler* rot, int objectID, int streamUnit, int controllerID)` | synchronous spawn |
| `0x1a2310` | PlayerRequest ctor | `__thiscall (int objectID, int streamUnit, u64 netHandle, int controllerID, Vector3*, Euler*)` | request with explicit position |
| `0x56a990` | GetBirthArgs | `bool __thiscall (char index, int* streamUnit, int* objectID, Vector3*, Euler*)` | object and start point for player index from level data |
| `0x587d70` | RespawnPlayerAsync | `PlayerTicket __thiscall (Instance*, RespawnData*)` | replace a player instance |

`PlayerRequest` is 0x80 bytes: object ID +0x8, stream unit +0xc, controller +0x10, net handle +0x18, has-position +0x20, team +0x24, respawn data +0x30. `PlayerSpawnManager` is `{ pending adds (+0), pending respawns (+0xc), set of introduced player instances (+0x18) }`.

Without a network session, `IntroducePlayer` (`0x5764f0`) has these side effects for a second player:

1. The new player is local, so it calls `PlayerInfo::SetLocalPlayer` on login slot 0 and overwrites the first Lara's pointer there.
2. Player init calls `UpdateViewports`, which splits the screen.
3. It adds the instance to the introduced set, so removal later calls `ReleaseObject` on the object.

The request path has one more: `IntroducePlayer(request)` returns true only for a spawn placed from a checkpoint, and `Process` calls `SAVE_SaveGame` when no request in the frame returned true and no session is active, so a queued explicit-position spawn saves the game.

### How a mod would do it (unverified)

On the game thread (for example a detour on `_ProcessModeRunning` `0x3462C0`, [world-and-saves.md](world-and-saves.md#frame-loop-and-states)):

1. `id` = the first Lara's `Object+0xc`. `LoadObject(id)` once per spawn, so the release on removal balances.
2. Save slot 0's `PlayerInfo+0x38`.
3. Call `IntroducePlayer` `0x5764f0` with net handle `-1`, the first Lara's stream unit, a position beside her and controller ID -1. -1 leaves the new player without an input device and without a save block; 0 would share both with the first player. -1 needs step 4 before the next frame.
4. Restore `PlayerInfo+0x38`. Set her `Player.m_location` (`+0x2DC4`) to 1 and `PlayerControl.m_bEnabled` (`Player+0x2330`, then `+0x0`) to false, so `PreProcessLocalPlayer` is skipped and `ProcessController` reads no input. The game sets neither back: `m_location` is written only by the constructor, and `m_bEnabled` changes only through `PlayerControl::Enable` `0x567E60` and `Disable` `0x5663D0`, whose caller `NsPlayerBase::SetInputEnabled` `0x63AB10` skips remote players. This is not enough alone, see step 6.
5. Do what the request path does after spawning: `Player::InitFromLevelData` (`0x575a70`, `__thiscall ()`; its trait grant is skipped for a remote player, and `Player::ApplyDLCTraitUnlocks` `0x55c670` does nothing for one, so call that before step 4 if she needs those traits), send `player_instance_added` through `EventSystem::SendEvent` (`0x53f000`, `this` = `*0x20c93dc`, args name, null, 0, null, 64-bit 0), and set the bool `TriggerManager::s_bRefreshPlayerGroups` (`0xe341b8`).
6. Detour `FilteredInput::DoScreenRelative` `0x566920` to return for her. `ProcessController` still updates her `FilteredInput`, and in screen-relative mode this ends in `SetWorldAxisMapping(INPUT_instances[-1], ...)`, a write into the object in slot -1. Setting her device ID to 0 instead would overwrite player 1's mapping.
7. The screen always splits during the spawn, before step 4 runs: call `UpdateViewports` once after step 4, or hook it (unverified).
8. Hook `MainTracker::RequestMainMenu` `0x33faf0`, which indexes `INPUT_instances` for every player with a `PlayerControl`, and `_ProcessPlayerDeath` `0x3470e0` and `ResetIntros_Restart` `0x3405c0`: they read `player->PlayerControl->controllerID` for every player. A player born remote has no `PlayerControl` and there is no null check; one born local with ID -1 makes them index `INPUT_instances[-1]`.
9. Re-create the second Lara after every reload, because the reload path does not know about her.

`StickZone::EvaluateStickZone` `0x4fe300` also uses her device ID unchecked when a script node targets her, and `FX_StartFXInstanceEffect` `0x279080` passes -1 to the `PADSHOCK_*` calls (effect not traced).

Removal: a second local Lara must not go through `RemovePlayerAsync` unchanged. Without a session it logs out `GetPlayerInfo()`, which for a local player is slot 0, and that frees the first player's login and removes her instance. Set the second player's location to remote first (then `GetPlayerInfo` is null and the logout does nothing), or hook `PlayerInfoManager::PlayerLogout` (`0x57d820`).

A separate login slot would need an extra login ticket plus `AllocSinglePlayerInfo` (`0x55bce0`, `__thiscall (char stationID, PlayerInfo**)`). That gives the second Lara her own skills and profile pointer and makes the game respawn her itself, at the price of split screen and every menu path that walks local infos.

### Fixed component capacities

| Component | Slots |
|---|---|
| InventoryComponent | 10 |
| StatsComponent, NetSyncComponent | 20 |
| AiController, Npc, Capabilities, Proxy | 100 each |
| CameraComponent | 150 |
| DamageComponent | 200 |
| HealthComponent | 350 |

A second Lara takes one inventory and one stats slot, so these limits do not block two players.

## 5. Transform

| RVA | Name | Signature | Notes |
|---|---|---|---|
| `0x2ff220` | Instance::UpdatePosition | `void __thiscall (Vector3*)` | teleport: notifies triggers, flags the camera, moves the physics proxy |
| `0x2f96c0` | Instance::MovePosition | `void __thiscall (Vector3*)` | move without the teleport flag |
| `0x318a10` | STREAM_SetInstancePosition | `void __cdecl (Instance*, Vector3*, bool teleport)` | shared implementation |
| `0x2ff240` | Instance::UpdateRotation | `void __thiscall (Euler*)` | sets rotation, player bearing and rigid body |
| `0x2fe260` / `0x2fe220` | SetRotationEuler / SetRotation(Quat) | `void __thiscall` | writes the instance rotation only |
| `0x2fe130` | SetPositionFindGround | `void __thiscall (Vector3*)` | ground probe, then teleport |
| `0x58e9c0` | TeleportPlayer | `void __cdecl (Player*, Vector3*)` | detaches from ledges, clears jump target and ragdoll, sets position with Z raised by 50 |
| `0x319b00` | StreamComponent::SetCurrentStreamUnit | `void __thiscall (int unit)` | needed when crossing units; script warps call it after moving |

**How a mod would do it (unverified):** for a one-off warp to the partner call `TeleportPlayer`, then `UpdateRotation`, then set the stream unit. For per-frame replication of the remote Lara, write through `MovePosition` and `UpdateRotation`; her own state machine and physics proxy still run and will need to be disabled or driven with matching input.

## 6. Health, damage, death

`cdc::HealthComponent` (size 0x310): owner instance +0x10, hit points +0x18, max +0x1c, invincibility end time +0x150.

| RVA | Name | Signature | Notes |
|---|---|---|---|
| `0x2fe830` | TryToGetHealthComponent | `HealthComponent* __cdecl (u64 handle)` | use `Instance+0x50` |
| `0xdd8d0` | TryToGetHealthComponent | `HealthComponent* __cdecl (Instance*)` | |
| `0x1c21b0` | ApplyDamage | `bool __thiscall (DamageData*)` | full damage pipeline; `DamageData` is 0xb0 bytes: amount +0, type +4, direction +0x50, attacker handle +0x60 |
| `0x1c17c0` | AdjustHealth | `int __thiscall (int delta, bool, preview*, bool)` | negative is damage |
| `0x1d7420` | SetHitPoints | `void __thiscall (int)` | direct write when not networked |
| `0x1d75b0` | SetInvincible | `void __thiscall (float seconds)` | negative is permanent, without a session |

### Death and reload

1. `PSCAF_E_ProcessDeath` (`0x5b1c10`) marks the player dead and, for a local player, starts the screen wipe.
2. `PSCAF_P_ProcessDeath` (`0x5bc230`) sets bit 0x80000 in `gameTrackerX.streamFlags` (`0x1ddbe90` `+0x20`) once the wipe or delay ends. Only the wipe is gated on the player being local.
3. `_ProcessPlayerDeath` (`0x3470e0`) sees the bit and runs `_PlayerDeathReset` (`0x3456f0`): `ResetIntros_Shutdown` (`0x340bf0`) and `ResetIntros_Restart` (`0x3405c0`), a full reload from the checkpoint. With no checkpoint it leaves the game mode.

So either Lara dying would reload the world for both (**unverified**). **How a mod would do it (unverified):** keep the partner from reaching 0 hit points (invincibility or a `ApplyDamage` hook) and implement a downed state in the mod, or hook `PSCAF_P_ProcessDeath` so it does not set the bit unless both are dead.

## 7. Weapons, inventory, salvage, XP, skills

| Data | Where it lives | Per player |
|---|---|---|
| Weapons and items | `InventoryComponent` (`Player+0x2310`): items map +0x20, current item +0x64 | yes |
| Ammo and salvage | same component, ammo bank +0x34; salvage is ammo class `Ammo`, name `Salvage` | yes |
| XP, level, skill points | `Player+0x2354`: XP +0xc, level +0x14, points +0x18 (from Player: +0x2360, +0x2368, +0x236c) | yes |
| Skills (traits) | `PlayerInfo+0x54`: `bool[256]` at +0x4 | per login slot |
| Profile statistics | `PlayerInfo+0x270` PlayerProfile | per login slot |
| Saved copy | `GlobalSave` (`0x1cdd544`) +0x374, 8 blocks of 0xf2c bytes | per input device |

| RVA | Name | Signature |
|---|---|---|
| `0x444060` | InventoryComponent::GiveItem | `Instance* __thiscall (Instance* item, bool)`; the item is a weapon or item instance |
| `0x43f9d0` | GetItemByType | `Instance* __thiscall (InventoryType)` |
| `0x437c00` / `0x437cf0` | EquipItem / EquipItemType | `void __thiscall (int id, bool, bool)` / `(InventoryType)` |
| `0x43e7e0` | GetCurrentWeaponInstance | `Instance* __thiscall ()` |
| `0x4432c0` | GiveAmmo | `void __thiscall (GlobalEnum* type, short n, bool, bool)` |
| `0x43d2f0` / `0x475610` | GetAmmoCount / UseAmmo | `u16 __thiscall (GlobalEnum*)` / `void __thiscall (GlobalEnum*, short)` |
| `0x43a0c0` / `0x46ade0` | WeaponComponent::Fire / Reload | `Instance* __thiscall (SingleFireDataBlock*)` / `void __thiscall (bool)` |
| `0x55a580` | PlayerExperience::AddXP | `void __thiscall (u32 xp, bool, char*, char*, bool, bool, float, float, int)` |
| `0x56fba0` | PlayerPersistentData::GiveTrait | `void __thiscall (u16 trait, bool, bool)` |
| `0x574730` | PlayerPersistentData::HasTrait | `bool __thiscall (u16 trait)` |
| `0x55f8b0` | Player::BuySkill | `void __thiscall (PlayerTrait*, u16 trait)`; spends points, salvage and special ammo |

Without a session, `Player::InitFromLevelData` fills the inventory from the object's default data and the level, and grants level-defined XP and, for local players, traits. **How a mod would do it (unverified):** treat the host's `PlayerInfo` traits and save as authoritative; mirror pickups and XP by calling `GiveAmmo`, `GiveItem` and `AddXP` on both Laras.

## 8. Memory allocation

| RVA | Name | Signature | Notes |
|---|---|---|---|
| `0x41fa10` | operator new | `void* __cdecl (u32 size)` | the game's default allocator (1194 callers); initializes it if needed |
| `0x2e61e0` | operator delete | `void __cdecl (void*)` | matching free |

Internally these call virtual slots +0x3c `(size, tag)` and +0x40 `(ptr)` of the default `cdc::Allocator`. Use this pair for any memory the game will later free (for example a `Player` or component the mod constructs). The CRT `malloc` and `free` are a different heap. The allocator globals are `cdc::Alloc::s_allocGlobals` (`0xc7f4c8`) and `cdc::Alloc::s_initialized` (`0x1cf8574`). Instances and components come from fixed pools, so spawning needs no allocation by the mod. Call all of these from the game thread (thread safety **unverified**).

## 9. Lara's costumes

**analysis**, and used by the mod in the running game (**local**, 2026-12-24).

- Lara's own object (18) has a placeholder mesh. A costume is another object; the engine loads it, creates an instance of it and points Lara's drawable `+0x48` at that instance's model. All have 238 bones.
- The manager is at `*(base + 0x1DDCA40)`, its table at `+0x44`: `{count, maps}`; a map is `{u16 object, name, u32 outfits, list}` (0x10), an outfit `{u32 states, entries}`, an entry `{u16 object, name, u16 object for scenes, name}` (0x10). The state is how worn the costume is as the story goes on. DLC adds outfits at the end, so the number of an outfit is not the same in every game; the object is.
- Objects by outfit: 0 standard: 1862, 1863, 1864, 1132, 1865 for states 0 to 4; 1: 1865; 2: 1866; 3: 1867; 4: 1868; 5 to 7: 3190, 3207, 3208. Outfits 2 to 7 each need a DLC licence, 0 and 1 none.

| RVA | Does |
|---|---|
| `0x3485B0` | `bool __thiscall (manager, instance, int* outfit, int* state, bool* scene)`: what she wears |
| `0x348620` | `entry* __thiscall (manager, int object, int outfit, int state, const char*)`: the entry, or the outfit's first one |
| `0x348B20` | `uint __thiscall (manager, instance, int outfit, int state, bool scene, bool, bool)`: change; the game passes false, true, true |
| `0x3C9D50` | `bool __thiscall (*(base + 0x1E96F60), pack, licence)`: owned; both strings are at `+0x80` and `+0x84` of the ability (`0x330140`, `+4` = 9) whose `+0x8C` is the outfit. The strings are numbers such as `0x00000002`, `0x00200000`; an unknown licence gives false |
| `0x1CFAE0`, `0x1D55E0` | counted load and release of an object by number |

## 10. Things linked to an instance, and hair

**analysis**, and used by the mod in the running game (**local**, 2026-12-25).

- Hierarchy component (`0x2F49F0`, thiscall on the instance): `+0x94` parent, `+0x98` first child, `+0x9C` next sibling, `+0xA6`/`+0xA8` s16 place on the parent and on the thing, `+0xAA`/`+0xAB` their kind: 0 bone, 1 marker by number, 2 marker by place in the model's list.
- Drawable `+0xEE`: `0x1` in view, `0x2` rendered, `0x4` not drawn, `0x8` no mesh, `0x20` skeleton prepared by a job.
- Drawable `+0x34` is the matrix state; `*(+0x10)` of it holds what was drawn: a count, and matrices from `+0x50`.
- Render mesh: `+0x1C` u16 number of simulated hair parts, `+0x20` their data (`0x230` each), `+0x24` u16 and `+0x28` primitive groups (`0x50` each; flag `0x200` at `+0x1C`: hair strands), `+0x2C` u16 and `+0x30` batches (`0x30` each).
- Hair data: `+0x80` head position last simulated, `+0xC0` eleven capsules, `+0x220` their number.
- Draw groups of every Lara: `0xC` plain hair, `0x180` in the upper half what belongs to simulated hair. Only the instance flagged as player gets the wrong ones hidden (`0x2EFC40`).

| RVA | Does |
|---|---|
| `0x2F9140`, `0x2FEE00` | link to a parent `(parent, kind, s16 place, own kind, s16 own place)`, unlink; thiscall on the component |
| `0x2F99F0` | cdecl `(component, instance, matrices, count)`: moves the matrices to where the parent is now |
| `0x23B040`, `0x23B380`, `0x22AFC0` | hair data: constructor, destructor, cdecl fill `(batch, data, group, mesh header)`. The destructor also destroys the buffers all hair shares; the Direct3D objects of one set are the pointers at `+0x00` to `+0x64`, without `+0x48` and `+0x4C` |
| `0x1711400` | int: hair parts still to be reset |
| `0x1712270` | graphics device; `+0x44+0x58` is the hair setting, 1 for simulated |

## Open

| Question | Runtime test that settles it |
|---|---|
| Does `IntroducePlayer` `0x5764f0` produce a working second Lara in the campaign? | Spawn beside Lara in an open hub; check `PlayerManager` count 2, both visible, no crash after 60 s |
| Do the two Laras animate and collide independently? | Move player 1; watch player 2's position and state |
| Does the second local Lara read player 1's input (input instance 0)? | Move the stick after spawning; see whether both move |
| Is restoring `PlayerInfo+0x38` enough after spawn? | Open the pause menu, pick up an item, trigger a camp; confirm they act on the first Lara |
| Does a second Lara with location remote crash anywhere (null `PlayerControl`, null `PlayerInfo`)? | Patch `+0x2dc4` to 1 after spawn; run combat, pickup, pause, checkpoint, death |
| Does hooking `UpdateViewports` leave one correct full-screen view and camera? | Spawn with the hook returning early after forcing full screen on player 1 |
| Does a partner death reload the checkpoint? | Set the second Lara's health to 0 and watch for the wipe and the reload |
| Which cinematics, quick-time events and scripted warps move only player 0? | Play the opening chapters with two players and log instance positions |
| Do weapons, ropes and the camp menu work for player 2? | Give a bow with `GiveItem`, equip, fire, use a rope arrow |
| Which object ID does the campaign use for Lara, and is it `laracroft`? | Log the first Lara's `Object+0xc` and name across chapters and costumes |
| How do script natives (`NativePlayer::*`) and `VirtualMachine` choose the player instance? | Break on one native with two players and inspect the instance it reads |
| Where is the death flag inside the game tracker? | Break after `PSCAF_P_ProcessDeath` `0x5bc230` and diff the `gameTrackerX` block |
| Does controller ID -1 survive pause, reload and campsite menus? | Spawn with -1 and run each |
