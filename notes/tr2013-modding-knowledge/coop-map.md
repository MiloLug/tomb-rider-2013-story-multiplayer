# Co-op requirement map

What story co-op needs from the game, where each need hooks in, and what blocks it. Details, signatures and structures are in the linked notes. Everything here is static analysis of the exe or inference from it, except where a row says it ran (the connectivity mod in `src/`, 2026-12-14).

## Shape of the design

A host-authoritative session with state sync fits the code; lockstep does not, because the time step is variable and AI, effects, sound and menus share one random generator state (**unverified** consequence). The player list is an array and much of the gameplay code iterates it, so a second `Player` in the list is visible to triggers and NPC senses.

Two ways to get a transport and replication:

| Route | Gets | Costs |
|---|---|---|
| Own netcode beside the game's session | no multiplayer flow, no EOS | the mod syncs everything itself |
| The game's RakNet session (LAN link type) | player replication, remote spawn, co-op death rule | multiplayer menus and state machine, socket override to replace, three missing NPC replica constructors |

Transport options are in [../p2p-knowledge/](../p2p-knowledge/README.md); the game's session code is in [networking.md](networking.md).

## Requirements

| Need | Hook points | State |
|---|---|---|
| Load the DLL | proxy `faultrep.dll` (not `version.dll` or `winmm.dll`), or a suspended-process injector ([ui-render-loader.md](ui-render-loader.md#loading-the-dll)) | `faultrep.dll` proxy loads and draws (**local**); injector untested |
| Game-thread tick | `_ProcessModeRunning` `0x3462C0`, `cdc::GameShell::UpdateLoop` `0x13F1D0`, `cdc::UpdateLoopCallback::Register` `0x13FF90` ([world-and-saves.md](world-and-saves.md#frame-loop-and-states)) | found |
| Spawn a second Lara | `PlayerSpawnManager::IntroducePlayer` `0x5764F0` with controller ID -1 ([player-and-instances.md](player-and-instances.md#player-spawn-path)) | found; -1 writes out of bounds unless she is marked remote, her control disabled and `DoScreenRelative` detoured |
| Keep player 1 intact | restore `PlayerInfo+0x38`; block logout on her removal; `UpdateViewports` | found, untested |
| Re-create her after reload | reload path does not know her | hook after load, not yet chosen |
| Puppet movement and animation | replay transitions with `RecvNetTransition` `0x495FD0`, capture with `SendNetTransition` `0x497FA0` ([animation-camera-input.md](animation-camera-input.md#what-a-remote-puppet-needs)) | found; no call to set the current state for a late join |
| Stop the puppet deciding for itself | `ProcessTransitions` `0x495D70`, `m_location` set in the `Player` constructor | found, untested |
| Remote input instead of puppet | `UniversalController` network source ([animation-camera-input.md](animation-camera-input.md#injecting-or-bypassing-input)) | found; alternative to puppet replay |
| Death and respawn | `_ProcessPlayerDeath` `0x3470E0` and `ResetIntros_Restart` `0x3405C0` read `PlayerControl` with no null check | **blocker** until hooked |
| Two players apart | add the remote player as a second streaming focus point ([world-and-saves.md](world-and-saves.md#two-players-far-apart)) | works only between neighbouring loaded units |
| Join or teleport far away | `STREAM_LoadLevel` `0x317770` with a portal, `STREAM_LoadOverlayUnit` `0x317C00` ([world-and-saves.md](world-and-saves.md#two-players-far-apart)) | **unresolved**: neither is known to give a playable unit beside the current ones |
| Enemies near player 2 | spawners despawn by distance to the closest camera ([player-and-instances.md](player-and-instances.md#enemy-and-object-spawners)) | hook needed |
| AI targets player 2 | senses register every player instance; `NpcComponent::ForcePlayerAwareness` uses player 0 ([scripting-ai-debug.md](scripting-ai-debug.md#ai)) | likely works, untested |
| NPC sync | host decides. Own netcode writes its own NPC sync; on the game's session, `NetAI` cannot be constructed on a client ([networking.md](networking.md#replica-classes)) | **blocker** |
| World state | sticky variables, object state index, pickups, destructibles, stream layers, keyed by intro ID ([world-and-saves.md](world-and-saves.md#world-objects-and-what-to-sync)) | found; per-puzzle mechanism not mapped |
| Script triggers | iterate all players; one-shot handlers may re-run for the second ([scripting-ai-debug.md](scripting-ai-debug.md#triggers)) | needs testing |
| Cinematics and button sequences | handler at `0x1DDBF7C`, start hook `0x195A90` ([scripting-ai-debug.md](scripting-ai-debug.md#cinematics)) | detect found; no skip routine found |
| Pause | `ModeStartPause` `0x334E10` | found |
| Health, ammo, salvage, XP | per `Player` ([player-and-instances.md](player-and-instances.md#7-weapons-inventory-salvage-xp-skills)) | found |
| Skills and profile | per login slot | second login slot or shared |
| HUD for player 2 | one HUD slot; draw name and health with `TransformWorldToScreen` `0x61D510` and `UIDRAW_Text` `0x31D620` ([ui-render-loader.md](ui-render-loader.md#a-second-players-hud-and-marker)) | found |
| Join checkpoint | host's save loaded through the normal load path ([world-and-saves.md](world-and-saves.md#joining-a-session)) | untested across machines |
| Two instances for testing | mutex `TOMBRAIDER_MUTEX`; run unfocused via `0x13DE19` ([ui-render-loader.md](ui-render-loader.md#two-instances-on-one-machine)) | found, untested |

## Test first

Each of these can end a design branch, so they come before feature work:

1. Spawn the second Lara in a story level and keep one viewport.
2. Die with her present, then reload.
3. Walk two players into neighbouring units, then further.
4. Replay a transition stream on her and watch for drift.
5. Start a LAN session with the socket override cleared, if the game's replication is wanted.
