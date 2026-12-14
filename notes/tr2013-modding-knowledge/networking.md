# Networking: transport, sessions, replication and co-op game rules

What the current Steam exe does for multiplayer, and what a story co-op mod can reuse: the RakNet stack and its EOS transport, the login path, the session state machine, the replica classes and the game rule classes. Addresses are RVAs (hex). **analysis** means read in the code; **unverified** means inference or runtime behaviour.

## Transport

### How the game does it (analysis)

- RakNet is created at process start, not when a multiplayer menu is opened: `MAIN_DoMainInit` calls `NetManager::Create`, which builds `NetPCSessionManager`, `NetComLayer` and starts a `RakPeer`.
- The only transport is `EpicSocketLayer` (a RakNet `SocketLayerOverride` that is also a `PluginInterface2`), a static object. `NetComLayer::InitializeRakNet` assigns it unconditionally.
- There is no Steam transport. The game fetches `SteamNetworking005` into its Steam context (`CSteamAPIContext` +0x20), but none of the 103 places that load that context reads +0x20 (they read +0x4, +0x8, +0xC, +0x14, +0x18, +0x24; one was not classified, a text input handler), and it registers no `P2PSessionRequest_t` (1202) or `P2PSessionConnectFail_t` (1203) callback.
- RakPeer settings: `Startup(8, descriptor, 1)`, `SetMaximumIncomingConnections(32)`, `SetTimeoutTime(30000 ms)`; plugins `EpicSocketLayer` itself (for `Update` and connection events), `FullyConnectedMesh2`, `ConnectionGraph2`, `ReplicaManager3` (auto serialize interval 1, automatic connection management off) and `RPC4`.

| RVA | Name | What it does |
|---|---|---|
| `3D9930` | `EpicSocketLayer::EpicSocketLayer` | builds the static instance; records the constructing thread as the send thread |
| `3EBFE0` | `EpicSocketLayer::RakNetSendTo(data, len, addr)` | on the send thread sends at once, else queues for the next update |
| `3E61E0` | `EpicSocketLayer::InternalPacketSend` | `EOS_P2P_SendPacket`: socket `"CHAT"`, channel 0, unreliable unordered, delayed delivery allowed |
| `3EBF00` | `EpicSocketLayer::RakNetRecvFrom` | pops one queued packet |
| `3E9590` | `EpicSocketLayer::ProcessPacket` | flushes the send queue, expires dropped peers (2 s), re-registers after a user change, drains EOS |
| `3EF120` | `EpicSocketLayer::Update` | `PluginInterface2` slot; adjusts `this` and jumps to `ProcessPacket` |
| `3EC100` | `EpicSocketLayer::RegisterLocalUser(int userIndex)` | adds the incoming connection notify and sets the local user |
| `3EC1F0` | `EpicSocketLayer::RegisterPeer(productUserId)` | maps an EOS user to a made-up IPv4 `SystemAddress` |
| `3E7A90` | `EpicSocketLayer::OnIncomingConnectionRequestCallback` | calls `EOS_P2P_AcceptConnection` |
| `3EE8E0` | `EpicSocketLayer::ShutDown` | removes the notify, local user back to -1 |
| `1A8520` | `cdc::NetComLayer::InitializeRakNet` | creates and configures the peer, registers the RPC4 slots |

| Global | RVA | Type |
|---|---|---|
| `EpicSocketLayer::s_Instance` | `1E98440` | `EpicSocketLayer` (size 0xA0) |
| `nextFreeSystemAddress` | `1E98518` | `int` |
| `cdc::NetManagerBase::s_pNetManager` | `11E0790` | `NetManagerBase*` (really `NetManager`) |

`EpicSocketLayer` fields (offsets from the object base; methods called through the `PluginInterface2` table receive base+4):

| Offset | Type | Field |
|---|---|---|
| 0x10 | `CriticalSection` | `m_cs` |
| 0x40 | `deque<Packet>` | `m_recvPackets` |
| 0x54 | `deque<Packet>` | `m_sendPackets` |
| 0x70 | `ulong` | `m_mainthreadId` |
| 0x74 | `map<uint, ConnectionPeer>` | `m_registeredUsers` (`ConnectionPeer`: +0x0 product user id, +0x8 disconnect timer) |
| 0x7C | `int` | `m_localUserId`, -1 while inactive |
| 0x80 | `SystemAddress` | `m_localAddress` |
| 0x98 | `uint64` | `m_connectRequestHandler` (notification id) |

`cdc::NetComLayer` (size 0x16A0): +0x10 `m_stopState`, +0x20 `m_canUseRakNet`, +0x24 `m_RakNetSocketDescriptor`, +0x60 `m_networkIdManager`, +0x1070 `m_rakPeer`, +0x1078 `m_FullyConnectedMesh`, +0x10F0 `m_ConnectionGraph`, +0x1110 `m_replicaManager`, +0x1550 `m_rakRPC`.

Update path: `Gameloop::MainLoop` (`3339E0`) calls `STREAM_PollLoadQueue` (`317EC0`), which calls `NetManager::Update` (`3EF130`, vtable +0x0C) every frame. That runs `NetManagerBase::Update` (`1B0B80`): session manager, duplica init, masters, `UpdateRakNet`, `EpicSocketLayer::Update`, `RakPeer::Update`.

### Receive and accept behaviour (analysis)

- `ProcessPacket` does nothing with EOS receive while `m_localUserId` is -1. Only `NetStateCreatingPC::OnCreatePCSessionComplete` (`3E75C0`) and `NetStateJoiningPC::OnJoinComplete` (`3E7B20`) set it (plus `ProcessPacket` itself on a user change), and `ShutDown`, reached from `NetComLayer::Terminate`, clears it. In a story session that never created or joined a multiplayer session, the game therefore reads no EOS packets and accepts no connections.
- While active, it calls `EOS_P2P_ReceivePacket` with no requested channel, so it drains every packet for the local product user, on every socket and channel. It never compares the returned socket id. Packets on channel 0 go to RakNet; packets on any other channel are consumed and dropped. A packet from an unknown sender registers that sender as a peer.
- The connection notify is registered with socket id `"CHAT"`, so it is filtered by socket. The handler accepts every request it gets, from any user, with no allow list.
- The game imports no `EOS_P2P_CloseConnection`, `GetNextReceivedPacketSize` or `SetRelayControl`.
- Receive buffer and `MaxDataSizeBytes` are 0x492 (1170) bytes.

### How a mod would share or avoid it (unverified)

| Option | Conflicts | Notes |
|---|---|---|
| Steam `ISteamNetworking` (game's `steam_api.dll`) | none found: the game never reads P2P packets, accepts no sessions, closes none | any channel is free; the mod registers its own `P2PSessionRequest_t` callback and the game's `SteamAPI_RunCallbacks` dispatches it |
| Own UDP socket (ICE library) | none | independent of the game |
| The game's EOS platform, own socket name | safe only while `m_localUserId` is -1; if the game's layer is active it eats the mod's packets | needs an EOS login first (below); the mod must call `EOS_P2P_AcceptConnection` itself |
| Reuse the game's RakNet peer and `EpicSocketLayer` | the game's session code and RPC slots are live on the same peer | only way to get `ReplicaManager3` replication; needs EOS login and a lobby or a replacement layer |
| Replace the socket override | none with EOS | patch the slots of the `SocketLayerOverride` table (`981838`: destructor, `RakNetSendTo`, `RakNetRecvFrom`, `GetMyIpAddresses`) to run over the mod's transport; or point the socket descriptor's override (`NetComLayer` +0x4C) at the mod's object and restart the peer. The mod maps its peers to the fake IPv4 `SystemAddress` values RakNet sees |

The last option keeps RakNet, the replica manager and the game's replica classes while removing the EOS dependency. `NetComLayer::DispatchAll` (`1A4FF0`) and `NetManagerBase::Update` call `EpicSocketLayer::Update` by name on the static instance whether or not it is the active override; it stays idle while `m_localUserId` is -1.

## EOS login

### How the game does it (analysis)

- The platform is created at startup by `nx::NxEpicImpl::Initialize` (`8DD950`). `-noepic` on the command line (`ParseCommandLine`, `8DDEA0`) clears `m_bEnabled` (+0x1E9) and `Initialize` then creates no platform.
- Login is on demand only. Chain: `UiMenuStateMainMenu::OnUiSelect` (`67A8B0`) → `AuthenticateEOSUser` (`648CB0`) → `UserManagerPC::RequestMainUserEpicAuthentication` (`49A810`) → `UserManagerPC::Process` (`499D10`) gets a Steam ticket (`ISteamUser::GetAuthSessionTicket`), hex encodes it with `EOS_ByteArray_ToString` → `UserManagerPC::SteamEpicAuthLogin` (`49A8D0`). The request function has no other caller, so a story session does not log in.
- `Process` only issues the login once the game's online-account ticket buffer (`m_steamEpicTicketData`, filled from `OSuite::AuthenticationManager`) is non-empty.
- Default path: `EOS_Connect_Login` with credential type `EOS_ECT_STEAM_SESSION_TICKET` (18), no Epic account.
- If the profile has "use linked Epic/Steam account" set: `EOS_Auth_Login` with `EOS_LCT_ExternalAuth` (7) and external type 18, then `ConnectLoginEpicAccount` (`499830`) does `EOS_Connect_Login` with `EOS_ECT_EPIC` (0).
- A Connect login for an unknown user is followed by `EOS_Connect_CreateUser`.

| RVA | Name | Signature / use |
|---|---|---|
| `8DB6E0` | `NxApp_GetEpic` | returns `INxEpic*`: `[[210C678]+0x38]` |
| `8DD890` | `NxEpicImpl::GetPlatformHandle` | vtable +0x28; field +0xEC |
| `8DD7D0` | `NxEpicImpl::GetConnectHandle` | vtable +0x30; field +0xF4 |
| `8DE1C0` | `NxEpicImpl::Poll` | vtable +0x24; `EOS_Platform_Tick` when running |
| `499A00` / `499A60` | `UserManagerPC::Get` / `GetEpicProductUserId(uchar index)` | local product user id |

### How a mod would do it (unverified)

- Get the platform handle through `NxApp_GetEpic` rather than hooking `EOS_Platform_Create`; the handle exists from startup.
- To log in during a story session, call `UserManagerPC::RequestMainUserEpicAuthentication` with an empty or own `std::function<void(bool)>` on the game thread. The function object layout is MSVC's, so calling it from a mod built with another toolchain needs care; calling `EOS_Connect_Login` directly with a fresh Steam ticket is the alternative.

## Replica classes

### How the game does it (analysis)

- Every replicated object derives from `NetObject` (size 0x2BC8), a RakNet `Replica3`. State is a list of `NetDataSet` members, registered in construction order with `NetObject::Register` (limit 40 per object); the registration index is the RakNet serialize channel.
- Only the duplication master serializes. A dirty set is sent reliable ordered if its reliable flag is set, otherwise unreliable; sequenced sets carry a 16-bit sequence and the receiver drops stale values. One serialization is broadcast to all connections.
- Game objects get a replica through `NetManager::CreateDM`. Instance birth calls it when the caller passes `NetBirthParams` with birth flags. `IntroManager::Process` (`2FA270`) passes flag 1 for intros on the host; `BirthInstance` (`48DDC0`) passes flag 2 when the com layer is active, and `OBJ_SpawnObject` (`455050`) passes it for duplicated objects outside standalone. Intro instances also need the object's duplicated flag or the intro's `Networked` template flag.
- A client suppresses its own copies: `IntroManager::Process` does not introduce an intro whose object is duplicated or whose intro is `Networked`, and `BirthInstance` returns null on a client. Intros without either mark are introduced locally.
- `CreateDM` picks the class from the object data's `m_NetData.m_Type` (+0x124; `NetPlayer` 0, `NetAI` 1, `NetInstance` 2). Type 0: a `NetPlayer` on host or client. Types 1 and 2: host only, a `NetInstance`, or a `NetAI` for an uber object section whose owner is type 1 and that has an `NpcComponent`. Type 0 has no check in `NetManager::CreateDM` that the instance is a player.
- On the receiving side `cdc::SampleConnection::AllocReplica` reads an 8-bit class id and switches through a jump table. Ids 0, 4, 5, 6, 7, 0x17 and anything above 0x1A execute `int3`. So `NetAI` (4), `NetSeize` (5) and `NetInSightSensors` (0x17) have master code, duplica code and a serialized class id, but no way to be constructed on a peer.
- No replica uses static construction: `m_bStaticConstruction` (+0x2BB8) is only ever written 0.

| Class | Id | Constructible on peer | Size |
|---|---|---|---|
| `NetPlayerInfo` | 1 | yes | 0x3238 |
| `NetInstance` | 2 | yes | 0x2EB0 |
| `NetPlayer` | 3 | yes | 0x3420 |
| `NetAI` | 4 | **no** | 0x2FE0 |
| `NetSeize` | 5 | **no** | 0x2C08 |
| `NetSessionCom` | 8 | yes | 0x2CF8 |
| `NetGame` | 9 | yes | 0x2EA8 |
| `NetPlayerPreferences` | 0xA | yes | 0x2D58 |
| `NetGameRules` | 0xB | yes | 0x2D30 |
| `NetVoiceCom` | 0xC | yes | 0x2F30 |
| `NetInventory`, `NetWeaponComponent`, `NetProjectileComponent`, `NetPortableComponent`, `NetLootComponent`, `NetInteractComponent`, `NetFXComponent`, `NetFlagComponent`, `NetConsumableComponent`, `NetHealthComponent` | 0xD to 0x16 | yes | |
| `NetInSightSensors` | 0x17 | **no** | 0x2BF0 |
| `NetMarkupManager`, `NetDestructibleComponent`, `NetFlammableComponent` | 0x18 to 0x1A | yes | |

| RVA | Name | What it does |
|---|---|---|
| `1A35F0` | `cdc::SampleConnection::AllocReplica` | class id to duplica; jump table at `1A3908`, 27 entries |
| `3DF800` | `NetManager::CreateDM(Instance*, schar birthFlags)` | vtable +0x14; creates the master for an instance |
| `1A4510` | `NetInstance::CreateDM(Instance*, schar)` | no-op if the instance already has a net handle |
| `4083D0` | `NetPlayer::CreateDM(Instance*)` | needs the local `NetPlayerInfo`, else forces a disconnect |
| `3FA440` | `NetAI::CreateDM(Instance*)` | |
| `3DF8D0` | `NetSeize::CreateDM(npc, player, ...)` | called from the seize attack state |
| `1ACE70` | `NetObject::Register(NetDataSet*)` | adds a serialize channel |
| `1AE5B0` / `1A4950` | `NetObject::Serialize` / `Deserialize` | per channel dirty sets |
| `1AE770` / `1A4B00` | `NetObject::SerializeConstruction` / `DeserializeConstruction` | all sets |
| `1AABA0` / `1AAD10` | `NetObject::QueryConstruction` / `QuerySerialization` | master only |
| `1A7F20` | `NetInstance::InitDuplica` | resolves `NetBirth` into an instance |
| `40B830` | `NetPlayer::InitDuplica` | requests the remote player from `PlayerSpawnManager` |
| `1B10B0` / `1B0EB0` | `NetInstance::UpdateMaster` / `UpdateDuplica` | |
| `415260` / `414D80` | `NetPlayer::UpdateMaster` / `UpdateDuplica` | |
| `3FBA70` / `3FB8C0` | `NetAI::UpdateMaster` / `UpdateDuplica` | |
| `1A45C0` | `NetManagerBase::CreateQueuedComponentDMs(Instance*)` | component replicas after the instance has one |

Object fields: `NetObject` +0x2BB9 initialized, +0x2BBC `NetRole` (0 master, 1 duplica, 2 pending); `NetInstance` +0x2BC8 `Instance*`; `NetComponent` +0x2BC8 `NetComponentOwner` (owner's net handle at +0x10 of it); `NetPlayer` +0x2F40 `NetPlayerInfo*`; `Instance::m_netHandle` is the 64-bit id that links an instance to its replica.

### What they serialize (analysis)

`NetInstance`, channels 0 to 6:

| Set | Offset | Content | Delivery |
|---|---|---|---|
| `NetBirth` | 0x2C00 | birth flags, section index, sections alive mask, intro id, object id, stream unit id, position, rotation, parent handle | reliable |
| `NetExPos_DS` | 0x2C60 | position and velocity with extrapolation | unreliable, sequenced |
| `NetExRot_DS` | 0x2D30 | rotation | unreliable, sequenced |
| `NetAnimationData` | 0x2DF0 | anim state, type, id, elapsed time | reliable |
| `NetDynamicMarkupData` | 0x2E10 | enabled, end position, tracked handle | reliable |
| `NetPersistentDataArray` | 0x2E50 | persistent node values | reliable |
| `NetInstancePlatformInfo` | 0x2E78 | platform handle, segment, offset | reliable |

`NetBirth` flags: 1 intro, 2 dynamic object (with 0x20 init effects, 0x10 for a flag copied from the birth template), 4 uber object section. The duplica calls `Instance::IntroduceInstance`, `BirthObjectNoParent` or `BirthObjectWithParent` (loading the object first), or `UBEROBJECT_GetSectionInstance`, in the stream unit named by the birth set.

`NetPlayer` adds channels 7 to 38: move goal x, y, z, actual move speed, camera input yaw, camera world pitch, camera aim pitch (unreliable); primary and secondary state control (transition indices), markup, target markup, potential jump target, cover target, interaction profile, last healer, injured on healer, melee victim, current unit, in-sight bits, anim graph values, combat status, camera rotated aim, cover, persistent traits, transient traits, melee move, melee struggle, UI info, spawn on friend, capture point, player info id (reliable). The player is replicated as intent and state transitions on top of position, not as raw input.

`NetAI` adds channels 7 to 15, all reliable: turn angle (+0x2EF8), current and best target (+0x2F10), hero attack, debug and braced flags (+0x2F30), state control transitions (+0x2F44), equipped weapons and inventory state (+0x2F60), nav helper subtype, orient mode and ranged attack direction (+0x2F80), usable object (+0x2F98), jump time in air (+0x2FB0), desired move speed (+0x2FC4). `NetAI::InitDuplica` feeds these into `AnimationAI` on the peer's `NpcComponent`.

Component and manager replicas:

| Class | Replicated data |
|---|---|
| `NetHealthComponent` | hit points, DBNO hit points, vulnerable time; armor state array |
| `NetInventory` | item array, current item, owner, ammo array |
| `NetWeaponComponent` | selected ammo, heat level (shots go by RPC) |
| `NetProjectileComponent` | thrower, weapon, fired flag, attachment |
| `NetLootComponent` / `NetInteractComponent` | loot items / interaction profile states |
| `NetFlagComponent`, `NetConsumableComponent`, `NetFXComponent` | flag owner; quantity, fill and drain rates; fade state |
| `NetDestructibleComponent` / `NetFlammableComponent` | destroyed flags / burn state transition |
| `NetMarkupManager` | markup state array |
| `NetInSightSensors` | sensor array |
| `NetSeize` | seize meter, attacker, defender, session data |
| `NetGame` | game info, login count, `NetCheckpointManager` |

`NetInstance` position, rotation and animation sync are switched per object by `NetSectionData` in the object data (`m_bSyncPos`, `m_bSyncRot`, `m_bSyncAnim`, `m_bSyncPlatformAttach` and axis flags). Which story objects set them is data, not code (unverified).

Events that are not state go through `RPC4` slots registered in `InitializeRakNet` (player respawn and revive, weapon fire, melee arbitration, seize input, `NetAI` `SeenOnStation` and `CoverPointActive`, level change, loaded units, spawn player and others).

### How a mod would do it (unverified)

- Player sync through the game's classes works on the paths multiplayer uses: the host and client each create a `NetPlayer` master, and the peer's duplica spawns a second `Player` through `PlayerSpawnManager`.
- Story NPC sync through `NetAI`, `NetSeize` or `NetInSightSensors` needs the three missing factory cases: hook `AllocReplica` and construct the class with `NET_ROLE_DUPLICA` (`NetAI::NetAI` `3F9DF0`, `NetSeize::NetSeize` `3DA860`, `NetInSightSensors::NetInSightSensors` `3FCE70`), or repoint jump table entries 4, 5 and 0x17. Without that, a host that creates one would stop the client at the `int3`.
- The client-side suppression above covers only networked intros and `BirthInstance`. Story NPCs whose data carries neither mark would be born on both machines and would not replicate; a mod would have to set the mark on both, or suppress and replicate them itself.

## Sessions and state machine

### How the game does it (analysis)

- `NetPCSessionManager` (size 0x4E0, base `NetSessionManager`, base `cdc::NetSessionManagerBase`) comes from the `NetManager` virtual at +0x10 or `NetPCSessionManager::Get` (`3E2850`).
- Current, next and previous state are `ushort`s at +0x08, +0x0A and +0x0C; `NetSessionInfo` is at +0x58, with the session's `GameModeType` at +0x1D0.
- `SetState(&id, time)` queues a state; `ChangeState` applies it once the session time is reached, asking the old state's exit slot (vtable +0x14) first and then calling the new state's enter slot (+0x08).

| Id | State | Id | State |
|---|---|---|---|
| 1 | Idle | 9 | In Game |
| 2 | Searching LAN | 0xA | Reset intros |
| 3 | Searching | 0xB | Game Over |
| 4 | Creating Session | 0xC | End of Round |
| 5 | Joining Session | 0xD | End of Level |
| 6 | In Lobby | 0xE | Unload Net Level |
| 7 | Level Load | 0xF | Leaving Session |
| 8 | Post Level Load | | |

States advance by request and answer. A station finishes its state and calls `RequestNextStep(finishedState)`, an RPC to the host, and `NetSessionFlow::ProcessNextStepRequest` answers with `RMC_SetState`:

| Finished | Host answer |
|---|---|
| 4, 5 | that station goes to 6 |
| 6, from the host | everyone in 6 loads the level (7) |
| 6, from a late joiner | 7 (join in progress is handled while the host is in 7, 8 or 9) |
| 7 | `AssignCharacterAndTeam`, `RMC_SetLoadedUnits`, `RMC_SpawnPlayer`, then 8 |
| 8 | 9, after a synchronized start where flagged |

`NetPCSessionManager::OverrideStates` (`3E8C70`) picks the classes for states 4, 5, 7 and 0xF from the session's link type (+0x144; `NetLinkType_Lan` 1, `NetLinkType_MatchMaking` 2). Matchmaking uses the PC subclasses (`NetStateCreatingPC`, `NetStateJoiningPC`, `NetPCSessionState_LoadLevel`, `NetStateLeavingPC`); LAN uses the base classes, which contain no EOS lobby step.

Host path: `CreateSession` (from state 0 or 1) queues state 4. In matchmaking, `NetStateCreatingPC` creates the EOS lobby and registers the local user with the socket layer. The create sequence of `NetSessionState_SessionCreate` sets the game mode, starts the com layer, creates `NetGame` and then `NetGameRules`.

Join path: `JoinSession` queues state 5. In matchmaking, `NetStateJoiningPC` joins the EOS lobby, registers the local user and the host as peers, `ConnectRakNetMeshTask` connects RakNet to the host's fake address, then `NetComLayer::AddSelfToReplicaManager` runs.

Level load: state 7 copies the session's map name (if one is set) into the game shell's start unit name, then either moves the main state toward `MS_LOADLEVEL` or, when a game is already running, calls `Gameloop::RequestLevelChangeByName`. `RMC_SetLoadedUnits` makes the receiver call `STREAM_LoadLevel` for each unit the host lists. The lobby requires a minimum player count unless the session is friends only.

| RVA | Name | What it does |
|---|---|---|
| `3DFE10` / `3DFD90` | `NetSessionManager::CreateStates` / `NetPCSessionManager::CreateStates` | state table and names |
| `1B0260` / `1A3F80` | `cdc::NetSessionManagerBase::SetState` / `ChangeState` | queue and apply |
| `1ADAC0` | `cdc::NetSessionManagerBase::RequestNextStep(ushort)` | RPC to the host |
| `3E9220` | `NetSessionFlow::ProcessNextStepRequest(RakNetGUID, ushort)` | host decision table |
| `3DFB90` / `3DFCE0` | `NetSessionManager::CreateSession(NetSessionInfo*, GameTeam)` / `(char* name, bool lan)` | vtable +0x5C / +0x60 |
| `3E69E0` | `NetSessionManager::JoinSession(NetSessionInfo*, bool, productUserId*, GameTeam)` | |
| `3E6B40` | `NetPCSessionManager::JoinViaLobbyID` | also used by the `-join_lobby=` command line flag and join via presence |
| `3E7800` / `3E75C0` | `NetStateCreatingPC::OnEnter` / `OnCreatePCSessionComplete` | EOS lobby create |
| `3E7880` / `3E7B20` / `3E7670` | `NetStateJoiningPC::OnEnter` / `OnJoinComplete` / `OnDLCMatched` | EOS lobby join, peer registration |
| `402D00` | `NetSessionState_Lobby::StartMatch` | host starts the level |
| `342A30` | `GameFlow::SetCurrentGameMode(GameModeType)` | current mode; rule and map lookup go through it |
| `3FFF50` | `NetSessionStateBaseSearch::DoSearch` | LAN search on the RakNet listen port, 0x3037 |

### How a mod would do it (unverified)

- Driving the game's session (create, lobby, level, game) gives replication, player spawn and game rules with no extra plumbing, but runs the multiplayer flow: menus reset, maps come from the mode's map list, and the lobby lives on EOS.
- Replacing only the transport (see above) keeps the state machine, while lobby create and join still have to be bypassed: hook the two `NetState*PC` enter functions and feed the states they complete.
- LAN link type is the lightest way to reuse the whole stack: no EOS login or lobby in the state classes. The socket layer is still the EOS one, so the mod must also replace or clear the override (see Transport). Neither the LAN join address source nor a working LAN session has been checked.
- Running beside the session (own netcode, state left at Idle) avoids all of it; then `NetManager::Get` stays standalone and none of the replica or rule code below runs.

## Game rules and co-op leftovers

### What is left in the exe (analysis)

- `GameModeType` has `Multiplayer_Campaign` (3) and `Multiplayer_VersusCampaign` (4). Campaign is still handled: it saves the game on leaving Post Level Load, has its own pause menu state and appears in match setup.
- `GameRuleCoop`, a complete shared death and retry rule (below).
- `NetAI`, `NetSeize` (an NPC grabbing a player) and `NetInSightSensors`: NPC replication with no client factory case (see Replica classes).
- `NetCheckpointManager::GetRespawnInformation` can respawn a player at a teammate's last valid position ("spawn on friend") before falling back to player intros.
- Action graph nodes `AGGetCoopPlayers` (`4B3630`: outputs the intro ids of players 0 and 1, ordered by net handle) and `AGInstance2ndLocalPlayerIDNode` (`4CB240`).

Whether any shipped data still sets the co-op rule or lists a campaign mode is not visible in the exe.

### How the rules run (analysis)

- `GameRulesManager::Process` (`3CFCF0`, every frame) does nothing while standalone, and only acts in session states 9, 0xC and 0xD.
- Rules come from a `GameRulesComponent` on an object listed by the current game mode (`GameFlow::GetCurrentRules`). `GameRulesManager::LoadAndSetGameRules` (host or client only) passes it to `SetGameRules`, which adds each enabled rule object to `m_gameRulesArray`.
- Rule states: Inactive 0, WaitForPlayers 1, IntroCountdown 2, Running 3, ResetIntros 4, Outro 5, Quit 6. The host's next state reaches clients through `NetGameRules`.

`GameRuleCoop` behaviour:

1. A player death or reward change marks the rule dirty. If then all survivors are incapacitated or any survivor is dead, the host increments the replicated team death count, and each station starts a 5000 ms timer and a screen wipe.
2. If a death limit is set and exceeded, the round ends with `DeathLimitReached`.
3. When the timer expires, the host respawns every player at the checkpoint (`NetPlayer` `RespawnPlayer` RPC), advances the round and switches to ResetIntros.
4. `PlayerCollected` credits a collectible to every survivor.

| RVA | Name | What it does |
|---|---|---|
| `3CD2E0` | `GameRulesManager::Get` | |
| `3CE530` | `GameRulesManager::Init` | allocates one object of each rule class |
| `3D0410` | `GameRulesManager::SetGameRules(Object*)` | reads the component, fills the rule array |
| `3CEA60` / `3D03D0` | `LoadAndSetGameRules` / `SetDefaultGameRules` | |
| `3CC360` | `GameRuleCoop::Create(GameRulesComponent*)` | copies the three settings, zeroes the death count |
| `3CF8B0` / `3CEF20` / `3CF740` / `3CEC30` | `GameRuleCoop::Process` / `PlayerDead` / `PreProcessEndRound` / `PlayerCollected` | |
| `3CEE60` | `GameRulesManager::PlayerDead(Player*)` | forwards to each rule in state Running |
| `3ECDD0` / `3E39A0` | `NetCheckpointManager::RespawnPlayer` / `GetRespawnInformation` | state 9 only for the former |

| Global | RVA | Type |
|---|---|---|
| `NetGameRules::s_instance` | `1E98090` | `NetGameRules*` |
| `NetGame::s_instance` | `1E98094` | `NetGame*` (checkpoint manager at +0x2D08) |
| `PlayerManager::s_pPlayerManager` | `20C96D8` | `PlayerManager*` |
| `PlayerSpawnManager::s_instance` | `20C96DC` | `PlayerSpawnManager*` |

| Structure | Offset | Field |
|---|---|---|
| `GameRulesManager` (0x90) | +0x08 | `m_gameRulesArray` |
| | +0x14 | `m_CompData` |
| | +0x24 | `m_iCurrentRuleObjectIdx` |
| | +0x38 | `m_bGameRulesChanged` |
| | +0x54 / +0x58 | `m_eCurrentState` / `m_eNextState` |
| | +0x7C | `m_RuleCoop` |
| `GameRuleCoop` (0x18) | +0x04 / +0x05 / +0x06 | enabled / use team death limit / dirty |
| | +0x08 | `m_teamDeathLimit` |
| | +0x0C | `m_Timer` |
| `dtp::GameRulesComponent` | +0x64 | `m_teamDeathLimit` |
| | +0x1B9 / +0x1C4 / +0x1C6 | `m_coopGameRuleEnabled` / `m_respawnEnabled` / `m_useTeamDeathLimit` |

`NetGameRuleCoop` replicates one value, `m_iCurrentTeamDeath`. `NetGameRules` also carries overrides, general round state, next state, timers and pending respawns.

### Can it work in story units (unverified)

Nothing in the code ties `GameRuleCoop` to multiplayer maps, but it needs all of:

- a hosted session in state 9 with `NetGame` and `NetGameRules` alive;
- the rule in `m_gameRulesArray`: from mode data, or set by the mod (write the two enable flags, call `GameRuleCoop::Create` or set the fields, push the object);
- a respawn point: player intros registered by the checkpoint manager when units load, or a teammate for spawn on friend. Without either, `GetRespawnInformation` returns false and `GameRuleCoop::Process` skips that player. Story units are not known to hold multiplayer intros;
- no clash with the story's own death and checkpoint reload, which this code does not suppress.

`AssignCharacterAndTeam` also takes character object ids from the checkpoint manager's per-level player table; with an empty table the spawn has no valid object id. A mod would have to set the character id itself.

The cheaper route for a story mod is to copy the rule's logic (both down or one dead, shared fade, reload for both) and use the game's RPCs only if the session is up.

## Open

| Question | Runtime test that settles it |
|---|---|
| Does the game's socket layer stay idle through story play, including after visiting the multiplayer menu and returning? | Read the `int` at RVA `1E984BC` (`m_localUserId`) in both cases; -1 means idle |
| Does RakNet run over a replaced socket override? | Swap the `RakNetSendTo` and `RakNetRecvFrom` slots at `981838` for a loopback UDP pair and connect two instances |
| Can the session flow load a story unit and spawn both players? | Create a friends only session with two machines, hook `RequestLevelChangeByName` and overwrite the start unit name after state 7 has copied the map name, log the state id and count `PlayerManager` players |
| What character object id does a spawn get on a map with no multiplayer player table? | Same session; log the arguments of `RMC_SetPlayerInfoData` and `PlayerSpawnManager::IntroducePlayerAsync` |
| Which `NetInstance`, `NetAI` replicas does a story unit create under a hosted session? | Hook `NetManager::CreateDM`, log object id, `m_Type` and `m_Sync` flags on the host |
| Does the patched factory give a working `NetAI` duplica? | Add jump table case 4, host one NPC, compare position, target and animation state on the client; without the patch, confirm the client stops at `int3` |
| Which story NPCs carry the duplicated or `Networked` mark, and does a client end up with duplicates? | Same session; count NPC instances on both machines |
| Does a LAN session work once the EOS override is removed? | Clear the override pointer at `NetComLayer` +0x4C before the peer starts, call `CreateSession` with `lan` true, search and join from a second machine |
| Does `GameRuleCoop` run on a story unit? | On the host, set its enable flag, push it into `m_gameRulesArray`, force state Running and kill one player |
| Does any shipped mode enable the co-op rule or list a campaign map? | At the main menu walk the `GameFlow` mode list; log `m_coopGameRuleEnabled` in `SetGameRules` |
| Can a mod trigger the EOS login during a story session? | Call `RequestMainUserEpicAuthentication` on the game thread, then check `GetEpicProductUserId` is non-null |
| Does the story death and reload flow interfere with a shared respawn? | Kill the host player in the session above and watch which reload runs |

## Rows settled

| p2p open question (short) | Answer | Evidence (analysis) |
|---|---|---|
| Which Steam P2P channels does the game's RakNet layer read? | None. The game has no Steam P2P transport; RakNet runs only over `EpicSocketLayer` (EOS P2P) | `InitializeRakNet` assigns the EOS override unconditionally; no code reads the Steam networking pointer out of the Steam context (one context load unclassified, a text input handler) |
| Does it reject Steam P2P sessions it did not start? | It never sees them: no `P2PSessionRequest_t` or `P2PSessionConnectFail_t` callback, no accept or close call | the registered Steam callbacks are 0x14B, 0x3ED, 0x151, 0x2CA and 0x130 only |
| Does the game log in to EOS during a story session? | No. Login is requested from one main menu selection only (after sign in and connectivity checks); an already issued login stays for the process (unverified) | single caller chain from `UiMenuStateMainMenu::OnUiSelect` to `SteamEpicAuthLogin` |
| With `-noepic`? | No EOS platform is created, so no login is possible; the EOS transport then cannot work (unverified) | `ParseCommandLine` clears `m_bEnabled`; `Initialize` skips platform creation |
| Which credential type? | `EOS_ECT_STEAM_SESSION_TICKET` (18) by default; with a linked account, `EOS_LCT_ExternalAuth` plus the same ticket type, then `EOS_ECT_EPIC` | `UserManagerPC::SteamEpicAuthLogin`, `ConnectLoginEpicAccount` |
| Does the peer-connection handler filter by socket id? | Yes for the notification (`"CHAT"`); it accepts every remote user on that socket | `RegisterLocalUser` options; `OnIncomingConnectionRequestCallback` |
| Which EOS socket ids and channels does the game use? | Sends on `"CHAT"`, channel 0. Receives with no channel filter and never checks the socket id; non-zero channels are dropped | `InternalPacketSend`, `ProcessPacket` |
| Does the game auto-accept EOS connections? | Its handler accepts all requests, and an unknown sender of a received packet is registered as a peer. Only while its layer is active | `OnIncomingConnectionRequestCallback`, `ProcessPacket` |
| `bDisableAutoAcceptConnection`, `EOS_P2P_MAX_PACKET_SIZE`, `EOS_ERelayControl` | Partly: the game passes send options API version 2, a 0x24 byte struct with no auto-accept field, and uses 1170 bytes as its packet buffer. It never calls `SetRelayControl`. SDK headers are still needed for the rest | `InternalPacketSend`, `ProcessPacket`, import table |
| `GetISteamGenericInterface` for `ISteamNetworkingMessages`; second EOS platform | Not settled by the exe | runtime tests stand |
