# trcoop models, animation and shared kills prototype (protocol v4)

Up to four Tomb Raider (2013) games can connect through Steam, with three independent friend connections on each machine. A panel in the top left lists each connection; a shot turns its square blue locally and on directly connected friends' screens.

This build shares player coordinates, yaw, base-area name, alive/dead/paused state and checkpoint identifiers, and adds remote Lara instances with skeletal pose streaming. **All players must install this DLL: protocol v1 to v3 builds are incompatible.**

The first-camp capture fix has been tested by two players: coordinates and alive/dead indicators work. Build 20261215-0124 passed local F11 testing and a two-player Steam test: both players confirmed full Lara models, 238-bone animation and disconnect/reconnect. Connected checkpoint reload, longer sessions and larger parties still need validation. Replace the test DLL on both machines while the game is closed, then continue your existing saves; no new game is needed.

## Models and animation

- Models are enabled by default for up to three directly connected peers in the same area, within 2000 game units. In the Dev and Autotest developer builds F10 toggles them off/on; the player build has no F10. Menu/loading, stale telemetry, disconnection or a local reload removes them through the engine's cleanup queue.
- Developer builds only (Dev, Autotest): F11 toggles a local preview if the first peer slot is empty: another Lara appears 200 units along world +X and follows your movement and skeletal pose. Turn the camera to find her. This tests creation, rendering and cleanup without a second player. Press F11 again to remove her before connecting.
- `Models N, animated M` counts created instances and instances supplied with compatible pose data. It does not by itself prove a model reached the screen. `models: first animated draw` in the log confirms the drawable callback ran.
- Poses stream at up to 20 Hz and interpolate between updates. The visual pose covers the body animation used for movement, aiming, jumping and other actions; these actions are not executed in the receiver's world. Remote death poses may be displayed until the sender loads the checkpoint.
- The puppet uses your locally loaded Lara outfit, with its own render instance and bone buffers. Animation requires a matching object ID, model index and bone count. Remote outfit selection and conversion between rigs are not implemented. Weapons as separate objects, hair simulation, muzzle flashes, projectiles, impacts and interaction targets are not replicated yet.
- Only complete frames render. Missing parts, old frames, invalid data and incompatible skeletons are discarded. Models use native no-save flags; durable cooperative saves are not implemented.

## Shared kills

- Intended (**unverified** in the game): a kill of a level-placed enemy or animal by any connected player kills the same one on your machine with the game's own death path: you get kill credit and a carcass to loot, and your loot, resources and hunting XP are your own. Kills are remembered for the session and applied when that enemy loads in your area; after a checkpoint reload enemies killed by others die again.
- Not shared yet: enemies and animals born at runtime (wave spawners, random hunting-zone prey), and kills not caused by a player. The panel shows `Kills: N shared, M replayed here, K not shared` once there is anything to count.
- Only players you are directly connected to are heard; there is no forwarding. Connect every pair.
- Developer builds only: F4 replays a kill of the nearest placed NPC within 3000 units on your machine (local; the record also stays in the session set and is sent to peers that connect later).
- Status: written and unit-checked; the replay of runtime-born NPCs ran in the game, placed NPCs, sharing between players and loot did not. See `notes/progress/shared-kills.md`.

## Radar and player details

- The white center is you. Yellow numbered dots are connected players in the same base area; red dots mean dead. Numbers match the peer rows. The radar uses world XY axes (Z is up), not camera direction; right is +X and up is +Y. It does not rotate when you turn.
- Each axis spans 2000 game units in either direction. Distant players outside the square are omitted; distance and height difference remain in the text. Units are not claimed to be meters.
- F9 hides/shows coordinate and state details. Opening the friend list temporarily hides those details.
- A different area is shown as `other area`. A menu, loading screen, unavailable read or sample older than 500 ms shows `menu/loading or stale state` and removes the dot. Network loss is reported after 3 seconds as before.
- Your own unavailable state includes a reason such as `main-state` (normally menus), `level-transition`, `area-name` or `player-instance`. If it remains unavailable while standing in a loaded level, send `trcoop.log`; its `capture:` entries include the failed stage and state values.
- `CP unit:id` reports the checkpoint identifiers observed in memory. It does **not** mean a save was transferred, committed to disk or applied to another player. Different world states can share an area name; the radar does not establish synchronized worlds.
- World synchronization (beyond shared kills) and shared campaign persistence remain unimplemented.

This is a visual co-op prototype, not playable story co-op yet. Placed enemy kills are shared (above); puzzles, loot and campaign saves remain local to each game. Remote models have no local Player controller or gameplay state machine.

Every player needs the Steam copy, DirectX 11 (the game's default on current hardware) and the same `faultrep.dll`.

## Install

1. Steam: right-click Tomb Raider, Manage, Browse local files.
2. Put `faultrep.dll` next to `TombRaider.exe`. Replace the previous trcoop test DLL; preserve a copy if you want to roll back. If it belongs to another mod, do not overwrite it.
3. Start the game from Steam.

Uninstall: delete `faultrep.dll` and `trcoop.log`.

## Connect

The caller presses `F6` to list friends (again for the next one) and `F7` to call. The other player sees `F7 accept / F8 dismiss` and presses `F7`. Repeat to connect more friends without dropping existing connections. The main menu is enough.

While an invitation is pending, `F8` dismisses the first displayed invitation and preserves other connections. Otherwise `F8` hangs up all connections. `F7` also handles the first displayed invitation before a selected outgoing call. Three occupied slots prevent new connections; existing connections are preserved.

There is no automatic party discovery or forwarding yet. For all four players to see each other's shots, connect every pair (six links in total). Connecting everyone only to one player does not connect the other players to one another. The count on the panel includes you and your directly connected peers.

The called player uses `F7`: `F8` on an incoming call mutes that caller until 60 s after their calls stop. If no "wants to connect" appears, or the call was dismissed, the other player calls back with `F6` and `F7`.

A friend missing from the list is offline or appears offline on Steam.

| Square | Meaning |
|---|---|
| grey | not connected |
| green | connected |
| blue | a shot was just fired, here or by the friend |

| Status | Meaning |
|---|---|
| offline (Steam not ready) | the game has no Steam session |
| not connected | nothing chosen |
| calling / connecting to | waiting for the other side |
| connected: direct / relay, N ms | link is up; relay means Steam's servers carry it |
| connection lost | nothing received for 3 s, possibly during a loading screen; recovers when packets resume |
| no answer | no reply in 60 s |
| friend runs another mod version | send the same `faultrep.dll` to both |

## Problems

`trcoop.log` next to the DLL records each run; send it along with a description. No panel at all usually means DirectX 9 or a DLL that did not load (no log file).
