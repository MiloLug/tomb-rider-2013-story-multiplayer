# Animation, camera and input

This note covers how TombRaider.exe (Steam buildid 9573671) animates a player, how input reaches the character, who owns the camera, and what a co-op mod has to drive for a second Lara. Statements come from static analysis of the executable unless marked **unverified**. Addresses are RVAs. What the running game confirmed is marked **local**.

Most important results:

- The game already contains a remote-player puppet: state transitions are captured, sent as 14-bit indices and replayed, and input actions have a dedicated network source.
- Two pieces of that puppet are selected by different tests (net handle and NetPlayer). A second Lara spawned in single player passes as a local, authoritative player unless the mod hooks them.
- The renderer can draw several screens, each with its own camera. Input and HUD have room for one local player only.

## Reaching the objects

| What | How |
|---|---|
| Players | `PlayerManager::s_pPlayerManager` (global `0x20C96D8`, pointer). Count at `+0x0`, `Player**` at `+0x8`, `m_currentControllerID` at `+0xC` |
| Player from instance | `*(instance + 0xA8)` is the user data component, `+0x14` inside it is the `Player*` |
| Player manager calls | `GetPlayer(index)` `0x56DB10`, `GetLocalPlayer(index)` `0x56C0A0`, `AddPlayer(instance)` `0x55A160` (all thiscall) |
| Camera manager | `CameraManager::m_pCameraManager` (global `0xED5A10`) |
| Renderer | `GameRender::s_GameRenderSingleton` (global `0x20CCDC0`) |
| Input | `INPUT_instances` (global `0x107FA14`, array of **one** `InputSystem*`) |
| Events | `EventSystem::s_EventSystemSingleton` (global `0x20C93DC`) |

`Player` (size `0x3170`), fields a mod touches:

| Offset | Type | Field |
|---|---|---|
| `0x590` | `Vector3[8]` (16 bytes each) | `m_desiredMovement`, indexed by move type: 0 controlled, 1 automatic, 2 ride, 3 unexpected, 4 animated, 5 network, 6 scripted, 7 cine end |
| `0x1C6C` | float | `attachedMarkupT` (position along the grabbed ledge, pole and so on) |
| `0x230C` | `Instance*` | `m_pPlayerInstance` |
| `0x2324` | `PlayerStateControl*` | `m_pStateControl` |
| `0x2330` | `PlayerControl*` | `m_pPlayerControl`, null for remote players |
| `0x2334` | `FilteredInput*` | `m_pFilteredInput` |
| `0x2338` | `UniversalController*` | `m_pUniversalController` |
| `0x2DC0` | int | `m_viewportID` |
| `0x2DC4` | int | `m_location`: 0 local, 1 remote |

`Instance`: position `+0x0`, Euler rotation (`reversedEulerRotation`) `+0x20`, component ID `+0x50` (64-bit), net handle `+0x80`.

## Animation system

Two animation systems coexist on the player, and the state machine switches between them per state:

- **Old system**: `cdc::AnimComponent` with an array of `AnimProcessor`, each playing one animation or blend.
- **Anim graph**: `cdc::AnimComponentV2`, a data-driven graph of state and blend nodes fed by goals, triggers and runtime values.

`SCAgentOperationalData.mbAnimGraphOldSystem` (agent `+0x664`) says which one is driving. `SCAgent::TriggerAnimGraphSystemSwitch` (`0x498460`) flips it after a state change by firing the trigger events stored in the agent data.

### Entry points

| RVA | Name | Signature (thiscall unless noted) | Does |
|---|---|---|---|
| `0x2F44A0` | `Instance::GetAnimComponentV2` | `AnimComponentV2*()` | Anim graph component or null |
| `0x2FE710` | `cdc::TryToGetAnimatedComponent` | cdecl `AnimComponentV2*(uint64 componentId)` | Same, by ID |
| `0x158570` | `cdc::Anim_GetAnimComponent` | cdecl `AnimComponent*(Instance*)` | Old-system component |
| `0xDD500` | `AnimComponentV2::TriggerStateTransition` | `uchar(uint triggerHash, bool, AnimTransitionData*)` | Fires a graph trigger, queues it if called during evaluation |
| `0xDB9B0` | `AnimComponentV2::SetAnimGraphGoal` | `bool(int goal, uint valueHash)` | Sets a goal, keeps the previous value, sends `Instance_AnimGoal_Changed` |
| `0xD7620` | `AnimComponentV2::GetAnimGraphGoal` | `uint(int goal)` | Reads a goal |
| `0xDC720` | `AnimComponentV2::SetRTValueData` | `void(Symbol*, AnimData*)` | Writes a graph runtime value |
| `0xD8500` | `AnimComponentV2::GetRTValueData` | `AnimData(Symbol*, AnimGraphTypes*)` (hidden return pointer) | Reads one, calling its callback if it has one |
| `0xD8770` / `0xEA9D0` | `GetSyncData` / `SetSyncData` | `AnimSyncData*(int)` / `void(int, AnimSyncData*)` | Phase of synced nodes: elapsed, duration, percent |
| `0x161010` | `AnimProcessor::PlayAnimation` | `uint(AnimReference*, Object*)` | Plays one animation on an old-system processor |
| `0x161190` | `AnimProcessor::PlayAnimation` | `uint(AnimBlend*, Object*, bool)` | Plays a blend |
| `0x15DB10` / `0x162AE0` | `AnimProcessor::GetElapsedTime` / `SetElapsedTime` | `float()` / `void(float)` | Read or set playback time |
| `0x15ED50` | `AnimProcessor::GetTotalTime` | `float()` | Length |

### Structures

`AnimComponentV2` (size `0x170`):

| Offset | Type | Field |
|---|---|---|
| `0x8` | `AnimGraphRoot*` | `mInstanceGraph` |
| `0xC` | `AnimOperationalData*` | per-instance node state |
| `0x24` | `HashMap<Symbol, AnimDataEntry>` | `mRTValues` |
| `0x38` | `Matrix*` | `mSegMatrices` |
| `0x8C` | float | `mTimeScale` |
| `0x94` | `uint[9]` | current goals |
| `0xB8` | `uint[9]` | previous goals |
| `0xDC` | `uint[9]` | game time of last goal change |
| `0x114` | bit flags | includes `mActive` |
| `0x130` | `ArrayMap<int, AnimSyncData>` | `m_syncDataMap` |

Goal indices: 0 moveset, 1 cluster, 2 state, 3 overlay, 4 main hand, 5 off hand, 6 interact, 7 advertise, 8 hosted start. Values are name hashes; indices 9 to 17 read the previous values.

`AnimComponent` (old system): `AnimProcessor* mAnimProcessor` at `+0x10` (stride `0x330`), count at `+0x14`. In `AnimProcessor`, current pattern ID `+0x40`, blend ID `+0x44`, mirror flag `+0x48`.

`AnimReference` is 4 bytes: `u16 type`, `u16 index`.

## Player state control

`PlayerStateControl` (size `0x18`) holds four state machines, `SCAgent* m_pSCAgent[4]` at `+0x4`. Agent 0 is the primary machine, agent 1 the secondary one, agent 3 drives the combat camera. States, transitions, conditions and activities are data from the player object; conditions and activities are native functions named `PSCCF_*`, `PSCAF_*`, `PSCPF_*`.

### Entry points

| RVA | Name | Signature | Does |
|---|---|---|---|
| `0x6143A0` | `PlayerStateControl::Process` | `void(Player*)` | Runs the agents once per player tick. Without authority it skips agents 2 and 3 |
| `0x6133D0` | `PlayerStateControl::MessageHandler` | `Message*(Player*, Message*)` | Turns messages and events into agent actions |
| `0x495C00` | `SCAgent::Process` | `void()` | Run activities, then transitions |
| `0x495D70` | `SCAgent::ProcessTransitions` | `void(bool force)` | Checks conditions and transitions. Skipped without authority unless forced |
| `0x495C80` | `SCAgent::ProcessEventHandlers` | `bool(int event)` | Event-driven transitions. Skipped without authority |
| `0x4952C0` | `SCAgent::HandleEventRecurse` | `void(SCStateData*, StateControlEventListener*, int)` | Listener-driven transitions. No authority check inside; its caller `StateControlEventListener::HandleEvent` (`0x495260`) has one |
| `0x4949C0` | `SCAgent::DoTransition` | `void(SCTransitionData*)` | Leave state, send, enter state |
| `0x497FA0` | `SCAgent::SendNetTransition` | `void(ushort index)` | Called by `DoTransition` for every transition, single player included |
| `0x495FD0` | `SCAgent::RecvNetTransition` | `void(ushort index)` | Applies a transition without checking conditions |
| `0x498410` | `SCAgent::TriggerAnimGraph` | `void(uint triggerHash)` | Trigger on the agent's anim graph |

`SCAgent` (size `0xB1C0`):

| Offset | Type | Field |
|---|---|---|
| `0x4` | u8 | `m_agentIndex` |
| `0x8` | `SCAgentData*` | static data |
| `0xC` | `Instance*` | owner |
| `0x580` | `AnimReference` | `mScriptAnimRef` |
| `0x660` | uint | `miAnimGraphTrigger` |
| `0x664` | bool | `mbAnimGraphOldSystem` |
| `0x720` | float | `m_timeInState` |
| `0x1678` | `SCStateData*` | `m_currentState` (`short miUniqueID` at `+0`, `AnimReference` at `+2`) |

`SCAgentData`: `miAnimProcessorID` `+0x2`, `miNumTransitions` `+0x12`, `mpSCTransitionList` `+0x28`. A transition is `0x18` bytes; its index is `(ptr - mpSCTransitionList) / 0x18`.

### Scripted animations (`evScriptRequestPlayLaraAnim`)

Scripts do not call the animation system directly. They store an `AnimReference` on agent 1 and send an event, and the state graph decides whether and when to play it:

| Event | Hash | Sender |
|---|---|---|
| `evScriptRequestPlayLaraAnim` | `0x93B84EE5` | `NsPlayerBase::PlayContextualAnim` (`0x63A070`) |
| `evScriptRequestPlayLaraAnimOverride` | `0x82F218E3` | `NsPlayerBase::PlayContextualAnimOverride` (`0x63A0D0`), action graph node `AGInstancePlayAnimNode` |
| `evBendieRequestPlayLaraAnim` | `0x107A4740` | `MessageHandler` stores the reference from the message data and renames it to the first event |

The state activity `PSCAF_E_Script_PlayContextualAnim` (`0x5B32E0`) then plays `mScriptAnimRef` on old-system processor index 1, if the state's property allows it. The condition `PSCCF_ScriptContextualAnimAllowed` (`0x5D3A10`) gates the request.

To request one from a mod (**unverified** in game):

```
agent = *(player->m_pStateControl + 0x8)        // m_pSCAgent[1]
*(AnimReference*)(agent + 0x580) = ref
EventSystem::SendEvent(instance, 0x93B84EE5, 0) // 0x53EF60, this = event system singleton
```

## What a remote puppet needs

### How the game replicates its own players

`NetPlayer::UpdateMaster` (`0x415260`) fills replicated data sets on the owning machine; `NetPlayer::UpdateDuplica` (`0x414D80`) applies them to the copy. The animation itself is not streamed: the copy runs the same state machine and anim graph, steered by these:

| Data (in `NetPlayer`) | Content |
|---|---|
| position and rotation (base net instance) | applied by `SetNonAuthoritativePos` `0x413CA0` and `SetNonAuthoritativeRot` `0x413F10` |
| `m_dsStateControlPrimary` `+0x3074`, `m_dsStateControlSecondary` `+0x30A4` | arrays of u16 transition words |
| `m_dsMoveGoal_Controlled_x/y/z` `+0x2F48` | desired movement vector |
| `m_dsMoveActual_Total_Speed` `+0x302C` | actual speed |
| `m_dsCameraInputYawRotation` `+0x3248`, `m_dsCameraWorldPitch` `+0x3290`, `m_dsCameraAimPitch` `+0x32D8` | camera and aim angles used by the graph |
| `m_dsAnimGraphRTValues` `+0x3220` | `s8` facing goal angle, `s8` goal state by speed |
| `m_dsMarkupT` `+0x30D4` and the markup ID sets | ledge or pole attachment and position along it |
| cover, combat status, traits, current stream unit | gameplay state |

Transition word: bits 0 to 13 transition index, bit 14 "more in this batch", bit 15 secondary agent. Only agents 0 and 1 are sent. The receiver calls `RecvNetTransition` for each, then `TriggerAnimGraphSystemSwitch` once per affected agent.

The anim graph reads these through callbacks. For a player with a non-authoritative `NetPlayer`, the controlled move goal comes from the data set (`PlayerAG_Movement_float` `0x5F7680`); otherwise from `Player.m_desiredMovement[0]`. Camera values come from `RemotePlayerAG_Camera` (`0x5FF770`) instead of `PlayerAG_Camera` (`0x5F64A0`); `PLAYER_EstablishAnimGraphCallbacks` (`0x5F0FC0`) picks one of the two once, at setup (which flag it tests is **unverified**). The remote one returns 0 without a `NetPlayer`. `___Move_SetAnimGraphGoalsBySpeed` (`0x5C6B00`) records the facing and speed goals on the owner and applies them on the copy.

### Authority versus location

- `Instance::HasAuthority` (`0x2F5EE0`) is true for any instance without a net handle. `ProcessTransitions`, `ProcessEventHandlers` and `StateControlEventListener::HandleEvent` do not call it: they look up the net instance themselves and test its field `+0x2BBC` (0 means authority).
- `Player.m_location` is set in the constructor (`0x556730`) from the `NetPlayer`: remote only if one exists and is non-authoritative.

A second Lara born in single player therefore gets `m_location = 0` and full authority. It would evaluate its own transitions.

### Minimal per-frame state for a mod puppet

| Send | Apply on the puppet |
|---|---|
| position, rotation | as `SetNonAuthoritativePos` does: if the error is 16 units or more, snap with `STREAM_SetInstancePosition(instance, pos, true)` `0x318A10`; otherwise `Player::AddDesiredMovement(delta, 5)` `0x559B50` and `Player::PositionChange(delta, 5)` `0x57DD70`. Write rotation at `+0x20` |
| transitions as events, reliable and ordered: agent index and transition index | `RecvNetTransition`, then `TriggerAnimGraphSystemSwitch` |
| desired movement (3 floats), actual speed | write `m_desiredMovement[0]` |
| camera yaw input, camera pitch, aim pitch | return them from hooks on both camera callbacks for the puppet. The callback argument starts with the `Instance*`, the `u16` value ID is at `+0x4` |
| facing goal angle, speed goal (2 bytes) | set the goals the sender's graph has (`SetAnimGraphGoal`), or all of `+0x94` when they change |
| attachment ID and `attachedMarkupT` | write `+0x1C6C`, attach to the same markup |

Weapon, inventory, health and interaction state also feed state conditions and graph selection; they are outside this note.

How a mod would do it (**unverified**):

1. Capture: hook `SendNetTransition` (`0x497FA0`). `this` is the agent; keep the call if `agent->m_instance` is the local Lara.
2. Freeze local decisions for agents owned by the puppet: hook `ProcessTransitions` (`0x495D70`, return early when `force` is false), `ProcessEventHandlers` (`0x495C80`, return false) and `StateControlEventListener::HandleEvent` (`0x495260`, return).
3. Replay: call `RecvNetTransition` with the received index, then `TriggerAnimGraphSystemSwitch`.
4. Set `m_location = 1` as early as possible so input, injury, instinct and camera setup are skipped. The constructor decides several allocations from it, so hooking `Player::GetNetPlayer` (`0x56D0C0`) or patching during construction may be needed instead of writing afterwards.

Transition indices match between two machines only if both load the same player data (**unverified**). Activities still run on the puppet and may read local input or world state.

Fallback if replay diverges: copy the final pose. `mSegMatrices` (`+0x38`) holds the segment matrices; `AnimComponentV2::BuildTransforms` (`0xD1BD0`) is where the pose turns into matrices. Cost and ordering are **unverified**.

## Input

### Path from device to character

1. `cdc::InputDevice::Create` (`0x1483D0`) builds one combined device: XInput or DirectInput gamepad, raw-input keyboard, raw-input mouse. Window messages reach `PCRawKeyBoard::HandleWindowMessage` (`0x14A7C0`) and `PCRawMouse::HandleWindowMessage` (`0x14A960`).
2. `INPUT_Init` (`0x14AEE0`) creates `INPUT_instances[0]` over an `InputRemapDevice` and its `InputActionMapper`. `INPUT_Process` (`0x14B000`) calls `InputSystem::Update` (`0x14F050`), which polls the device and evaluates actions.
3. `Player::Process` (`0x5803D0`), local players only: `PreProcessLocalPlayer` (`0x57F4C0`) copies the camera filter matrix into the input system and calls `UniversalController::Process`, which copies every action from the mapper into the player's controller.
4. `Player::ProcessController` (`0x583070`): reads axes 0, 1 (move stick) and 2, 3 (camera stick) from `INPUT_instances[controllerID]` and passes them to `FilteredInput::Update` (`0x58F7E0`), which builds the camera-relative stick.
5. State machine conditions read the `UniversalController` actions (`PSCCF_ActionRequested` `0x5C8C00`, `PSCCF_InputAnalogAmount` `0x5CD280`, `PSCCF_InputTimeSince` `0x5CD480`) and the filtered stick (`PSCCF_Move_StickAngle` `0x5D2A80`).

Some action graph nodes, cameras and a few state activities read `InputSystem` or `INPUT_Action*` directly, bypassing the controller.

### Entry points

| RVA | Name | Signature | Does |
|---|---|---|---|
| `0x33CB80` | `UniversalController::Process` | `void()` | Updates the timestamp, imports mapper actions if source 0 is enabled |
| `0x342650` | `SetAction` | `void(int source, int action, bool down)` | Digital action |
| `0x342700` | `SetActionAnalog` | `void(int source, int action, float)` | Analog value, sets down if above 0 |
| `0x342950` | `SetActionVector` | `void(int source, int action, Vector3*, bool localSpace)` | Direction |
| `0x342760` | `SetActionData` | `void(int source, int action, bool setDown, bool down, bool setAnalog, float analog, bool setVec, Vector3*, bool localSpace)` | All at once |
| `0x32AA10` / `0x32A0A0` | `Enable` / `Disable` | `void(int source)` | Per source |
| `0x342C30` | `SetInputDeviceID` | `void(int device, bool enable)` | Binds to `INPUT_instances[device]` |
| `0x32FC60` | `GetTimeSinceAction` | `float(int action, bool)` | Used by timing conditions |
| `0x1498C0` | `InputSystem::GetAxisValue` | `float(int axis)` | Raw axis |
| `0x567E60` / `0x5663D0` | `PlayerControl::Enable` / `Disable` | `void()` | Gate for the stick. Both reset all global input state |
| `0x63AB10` | `NsPlayerBase::SetInputEnabled` | `void(bool)` | Calls the above, local players only |

### Structures

`UniversalController` (size `0x8530`): `m_instance` `+0xC`, `m_inputDeviceID` `+0x10`, enabled flags per source `+0x18` (first row, 4 bytes), `m_timeStamp` `+0x20`, `ControllerActionTracking[532]` at `+0x30`, stride `0x40`: direction `+0x0`, analog `+0x20`, state change time `+0x2C`, flags byte `+0x34` (bit 1 enabled, bit 2 down, bits 3 to 7 source).

Sources: 0 input, 1 AI, **2 network**, 3 script. A write is refused if the action is currently owned by an enabled source with a higher number.

`PlayerControl`: `m_bEnabled` `+0x0`, `m_controllerID` `+0x4`, instance `+0x8`.

Action IDs (of 532): up, down, left, right 1 to 4; climb over 110, crouch 111, drop off 114, jump 116, roll 118, sprint 120, interact 123; camera aim 142 to 145; melee swing 153; weapon draw 167, fire 175, reload 179, alt fire 188; move rate 205, in air 206; move direction ground 208, wall 210, markup 211, in air 215. All directions are in the world. With 205 and 208 alone a hanging Lara pulls herself up whatever the direction, and a running jump goes almost straight up (local, runs `20261225-120526` and `20261225-120206`); with 206, 211 and 215 set too she moves along the ledge and jumps forward (`20261225-120856`). Exploration camera: 34 turns it left and right, 33 up and down, as analog actions on the camera component's controller (`+0xA00`), which is Lara's own in the campaign (local: a full turn each way in the self-test).

**Local** (2026-12-24, scripts of the self-test, source 2 on Lara's own controller):

| Action | What it did |
|---|---|
| 116 | jump, standing and running |
| 118 | roll; she ends crouched and stays so while standing still |
| 167 held | draws the weapon and aims; released, she lowers it |
| 176 | fires while aiming; 175 alone does not |
| 489 | survival instinct |
| 142 to 145 | nothing: the aim camera sets its input scale to 0 while the cursor mode is "UI", as in a window without focus |

The aim camera is the controller from `GetCombatController` (`0xFE4D0` on the `CameraComponent`; vtable `0x98AFF8`). `GetCurrentOrbitYaw` `0x5188C0`, `GetCurrentOrbitPitch` `0x5187E0`, `SetOrbitYaw` `0x523940` and `SetOrbitPitch` `0x523740` (radians, duration, ease) turn it directly; yaw grows with the world's, pitch grows downwards. While `m_isOverrideActive` (`+0xC91`) is set, the picture comes from the override camera at `+0x4C0`; the one at `+0x10` stands still. Row 2 of a camera's transform (`+0x20`) is the direction it looks.

### Injecting or bypassing input

The game does this itself for remote players: `PlayerSpawnManager::IntroducePlayer` (`0x5764F0`) disables source 0 and enables source 2, and `SetNonAuthoritativePos` writes the move direction on action 211 with source 2 while the copy is on markup.

For a second character (**unverified**):

1. `Disable(0)` and `Enable(2)` on its controller.
2. Each tick, call `UniversalController::Process` on it first. `Player::Process` does not do this for remote players, so timestamps would freeze and timing conditions would misfire.
3. Write actions with source 2 through `SetActionData`.
4. For the stick, call `FilteredInput::Update(x, y, rx, ry)` on the puppet. `ProcessController` returns at once when `m_pPlayerControl` is null, so it also skips the movement event (`0x1000000`) it would queue for a deflected stick.

Keep a puppet's `PlayerControl` null or its location remote. A local `Player` without a controller ID has `m_controllerID = -1` and `PreProcessLocalPlayer` indexes `INPUT_instances` with it. Any index other than 0 is outside the array.

To feed the local character from the network instead (testing, replay), post-hook `InputSystem::Update` or `UniversalController::UpdateInputActions` (`0x3438F0`).

## Camera

### Ownership

`CameraManager` keeps up to 150 `CameraComponent`s keyed by instance, and for each screen ID a queue of activated components with blending. A player owns the component attached to its own instance: `Player::InitDM` (`0x575990`, local players only, called from `Player::Init` `0x574C50`) attaches it from the player data, and `Player::Init` binds the player's `UniversalController` to it. The listener microphone of a screen follows the player whose `m_viewportID` equals that screen.

Each component has a base controller and five stacks: default, state control, combat, override, cine. Each stack element holds an `ICameraController`. Controller types made by `MakeControllerByType` (`0x104170`, cdecl `(uint64 instanceId, int type)`): 0 free, 1 simple, 2 model view, 3 anchored, 4 spline, 5 dummy, higher values are game cameras (exploration, aim and so on).

| RVA | Name | Signature | Does |
|---|---|---|---|
| `0x1052A0` | `CameraManager::Process` | `void()` | Per-frame update of all cameras |
| `0xF5FB0` | `AttachComponent` | `CameraComponent*(uint64 instanceId, dtp::CameraComponent*)` | Creates a component |
| `0xF5790` | `CameraComponent::Activate` | `CameraComponent*(uint screen, CamTransitionParams*)` | Puts it on a screen |
| `0xF9670` | `CameraManager::DeactivateComponent` | `void(uint screen, uint64 instanceId)` | Removes it |
| `0xFE060` | `GetActiveComponent` | `CameraComponent*(uint screen)` | |
| `0xFE170` | `GetActiveRenderCamera` | `Camera(uint screen)` (hidden return pointer) | Camera the renderer copies |
| `0xF7010` | `ChangeCineControllerByType` | `void(int type, CamTransitionParams*)` | Pushes a controller on the cine stack |
| `0xF7690` | `ChangeOverrideController` | `void(int, CamTransitionParams*)` | Override stack |
| `0xF69A0` | `Camera::BuildTransforms` | `void(CameraShake*)` | Rebuilds the matrix from position and orientation |

`CameraComponent` (stride `0xCF0`): render camera `+0x10`, camera `+0x1A0`, `m_isActive` `+0x988`, `m_instanceID` `+0x990`, `m_screenID` `+0x9F0`, `m_inputController` `+0xA00`, cine stack `+0xC10`.

`Camera` (size `0x190`): transform `+0x0`, inverse `+0x40`, position `+0x80`, orientation quaternion `+0x90`, fov in radians `+0xA0`, aspect `+0xA8`.

### Second camera and split screen

The renderer has nine screens (`GameRender.m_screens` at `+0x10`, stride `0xFE0`): 0 full, 1 to 4 quadrants, 5 and 6 left and right halves, 7 and 8 top and bottom. In a screen: rect `+0x100`, `active` `+0x440`, camera `+0x450`, `cameraComponent` `+0x5E0`.

`GameRender::RenderFrame` (`0x61AB50`) walks all nine and draws the whole scene once for each active one with that screen's camera. `UpdateScreens` (`0x61DC10`) fills each from the camera manager. `EnableScreen` (`0x618A60`) activates a screen and turns screen 0 off; `SetScreenProps` (`0x61D0C0`) sets its rectangle.

`PlayerManager::UpdateViewports` (`0x594640`) already lays out local players: one gets the full screen, two get left and right halves (5, 6), three or four get quadrants. `Player::SetViewport` (`0x58D590`) activates the player's camera on the given screen.

Limits for a second local player:

- `INPUT_instances` has one entry, so both would share controller 0 unless the second one's source 0 is disabled and `PlayerControl.m_bEnabled` is false.
- The menu and HUD manager has one player slot (`MenuManager::AddPlayer` `0x647EA0`).
- Every local player writes its camera filter matrix into the shared `InputSystem` in `PreProcessLocalPlayer`.
- The exploration camera reads `InputSystem` axes directly (`ExplorationCameraInput`, `0x518E50` to `0x519940`), so a second camera would probably follow the local stick (**unverified**).

Ways to get a partner view (**unverified**):

1. Spawn the partner as a local player with controller ID 0, silence its input as above and drive it through source 2. `UpdateViewports` then splits the screen. It still needs the authority hooks, which a local player would need anyway in single player.
2. Keep the partner remote, attach a camera component to its instance and call `CameraComponent::Activate` with screen 6 after moving the local camera to screen 5. Do not call `SetViewport` on a player whose `m_viewportID` is 0: it deactivates whatever is on screen 0, which is the local camera.

Rendering cost, HUD placement and effects that assume one view are **unverified**.

### Free camera

`FreeCameraController` is present: size `0x1F0`, constructor `0xF3560`, `Process` `0x106490`, position `+0x170`, `m_inputEnabled` `+0x1A8`, `m_mode` `+0x1AC`, device `+0x1B0`. It moves with axes 0 and 1 and turns with axes 2 and 3 plus 16 and 17 (mouse, **unverified**). Its mode toggles read debug actions; the debug action section appears to be stubbed, so those buttons may do nothing (**unverified**).

Two ways to use it (**unverified**):

- `ChangeCineControllerByType(0, params)` on the active component; call it again with the previous type, or reset the cine stack with `ResetCineController` (`0x109420`), to leave. `params` is a `0x34` byte `CamTransitionParams`.
- Independent of game cameras: post-hook `GetActiveRenderCamera` (`0xFE170`), overwrite position, orientation and fov in the returned camera, call `Camera::BuildTransforms(cam, null)`.

Hiding the player's stick from the character while flying: set `PlayerControl.m_bEnabled` to false and `Disable(0)` on the controller.

## Open

| Question | Runtime test that settles it |
|---|---|
| Do replayed transitions reproduce the animation in single player? | Spawn a puppet, mirror the local Lara's `SendNetTransition` calls into it with the hooks of step 2, compare for a run, jump, ledge climb, swim and combat |
| Which state changes bypass `DoTransition`? | Log `m_currentState` changes per agent each tick and match them against `SendNetTransition` calls |
| Can a late joiner be put into the current state? | Replay only the last transition that entered each agent's state on a fresh puppet and compare `m_currentState` and pose |
| Are transition indices identical across installs and DLC sets? | Dump `miNumTransitions` and state IDs of the four agents on two machines |
| Which camera callback does a puppet get? | Break on `0x5F64A0` and `0x5FF770` after spawning with location 1 |
| Which goals and runtime values diverge on a puppet? | Read `+0x94` and the used RT values on both Laras each frame and diff |
| Does a second `Player` initialise in a single player level? | Call `IntroducePlayer` with Lara's object ID and controller 0, watch for crashes in `Player::Init` and `InitDM` |
| Does a remote-location `Player` without a `NetPlayer` run safely? | Force location 1 at construction and play a level with it standing, then moving |
| Does split screen render correctly in the campaign? | Enable screens 5 and 6 with a second camera component; check culling, post effects, HUD and frame time |
| Is culling and streaming driven by one camera or per screen? | Point the second camera far from the first and look for missing geometry or units |
| Does the free camera accept input when pushed on the cine stack? | Call `ChangeCineControllerByType(0, ...)` in game and move the sticks |
| Do cutscenes take over both players' cameras? | Trigger a cinematic with a second camera active |
