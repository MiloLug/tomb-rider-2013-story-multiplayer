# trcoop story co-op prototype (protocol v18)

Up to four Tomb Raider (2013) games can connect through Steam, with three independent friend connections on each machine. A panel in the top left lists each connection; a shot turns its square blue locally and on directly connected friends' screens.

This build shares player coordinates, yaw, base-area name, alive/dead/paused state and checkpoint identifiers, shows remote Lara instances with skeletal poses, and shares enemies, scenes and story items. **All players must install the same DLL: builds with another protocol version do not connect to it.** Enemies, scenes and items were tested on one computer with a simulated friend; no two-player test of them has run.

The first-camp capture fix has been tested by two players: coordinates and alive/dead indicators work. Build 20261215-0124 passed local F11 testing and a two-player Steam test: both players confirmed full Lara models, 238-bone animation and disconnect/reconnect. Connected checkpoint reload, longer sessions and larger parties still need validation. Replace the test DLL on both machines while the game is closed, then continue your existing saves; no new game is needed.

## Models and animation

- Models are enabled by default for up to three directly connected peers in the same area, within 2000 game units. In the Dev and Autotest developer builds F10 toggles them off/on; the player build has no F10. Menu/loading, stale telemetry, disconnection or a local reload removes them through the engine's cleanup queue.
- Developer builds only (Dev, Autotest): F11 toggles a local preview if the first peer slot is empty: another Lara appears 200 units along world +X and follows your movement and skeletal pose. Turn the camera to find her. This tests creation, rendering and cleanup without a second player. Press F11 again to remove her before connecting.
- `Models N, animated M` counts created instances and instances supplied with compatible pose data. It does not by itself prove a model reached the screen. `models: first animated draw` in the log confirms the drawable callback ran.
- Poses stream at up to 20 Hz and interpolate between updates. The visual pose covers the body animation used for movement, aiming, jumping and other actions; these actions are not executed in the receiver's world. Remote death poses may be displayed until the sender loads the checkpoint.
- A friend's Lara wears what the friend wears: the outfit chosen at a camp, how worn it is, and the dirt and blood on it. Each player keeps their own outfit in cutscenes; in one your game starts because of a friend, it looks as torn, dirty and bloody as theirs, and your own look returns afterwards. You see the standard outfit instead when you do not own the friend's one, or when the game has less than 400 MB of address space left (below 200 MB your own outfit). Animation requires a matching object ID, model index and bone count. Muzzle flashes, projectiles, impacts and interaction targets are not replicated yet.
- Weapons, tools and hair hang on a friend's Lara as on their own: holstered, on the back or in the hand, with the parts the friend has fitted. Moving parts of a weapon stand still, so a drawn bow does not bend. The hair is simulated or plain by your own graphics setting.
- Friends are solid: you cannot walk through them, but you slide around them. You can pass while the two of you overlap (after a respawn or a jump to the same place), and while either of you climbs, struggles or is in a cutscene. Bullets and arrows pass through friends.
- Only complete frames render. Missing parts, old frames, invalid data and incompatible skeletons are discarded. Models use native no-save flags; durable cooperative saves are not implemented.

## Shared enemies

- In each area one connected game decides which enemies and animals exist, where they are and how much health they have. The others pair their own enemies with that list, move them to the same places, and create the missing ones. Panel: `Enemies: ...`.
- Damage and deaths count for everyone. Each player gets the experience for their own kills and can loot every body once in their own game.
- Each game's enemies attack that game's Lara. Between corrections an enemy can be up to about 1 m away from its place in the other game.
- After a checkpoint reload, enemies that are dead for a connected friend in the same area die again. When you play alone they come back as usual.

## Shared scenes

- A cutscene starts when all connected players are close together (about 1.7 m from each other) and at the same point of the story. Until then you keep full control, and Lara cannot walk past the spot where the scene waits. There is no key and no time limit. Hanging up (`F8`) ends the wait.
- The panel names what the scene waits for:

| Panel | Meaning |
|---|---|
| `<name> is too far: N m` | the distance between you and that friend |
| `<name> is behind in the story` | they have to play on to this scene in their own game |
| `<name> is in another level`, `is not in the game`, `is dead` | they are waited for all the same; "not in the game" is a menu or a loading screen |
| `Waiting for <name>` | their game is being asked, or they are in another scene |
| `<name> waits for you: N m` | a friend stands at a scene; go there |
| `<name> waits: play on to this scene` | you are there, but behind in the story |

- When everyone is there, each player's own story starts the scene, so each story goes on from it. One player, picked at random, plays it. The others see it with their own Lara in the role, and their buttons do nothing until it ends (`Watching <name>`).
- A friend who has already played a scene is not waited for. The mod keeps that in your save from this version on. For a scene passed on an older save the friend can count as behind; then `F8` is the way out.
- About 30 scenes cannot be started for a friend. They wait until each player has reached them by playing.
- When the story goes on from one cutscene to the next, the others are shown all of them and get their controls back after the last.
- A cutscene can also begin without waiting, for example in the middle of a struggle. The others are then taken to the acting player and shown it, wherever they are in the area. Someone who is in a struggle or in a cutscene of their own at that time sees it once they are free, if it still runs. Someone who is dead, loading or connects in the middle misses it. Who misses a cutscene gets no experience for it.
- Some events play around you while you can walk as usual. A friend's event of this kind leaves you where you are, with full control, unless the game keeps the acting player from walking; then you watch. A cutscene someone reaches meanwhile waits for the end of the event.
- When the game gives experience for a cutscene, everyone who was shown it to the end gets it, each once. If you die or reload before your next save, it is gone again. If you reach the same place in your own story later, you do not get it again.
- When a friend's scene cannot be shown in your game, your controls come back after at most 15 seconds.
- If the acting player dies in the scene, the watching players die too, and everyone restarts from their checkpoint.
- A scene starts at once when nobody is connected, while a level loads, right after another scene, and when every friend has already played it. If a friend's story does not start it too, they are shown it, and their own story stays where it was.
- Struggles with animals in open space stay with the attacked player.

## Shared story items

- Weapons, climbing axe, rope and fire tools, and abilities given by the story go to every connected player, for as long as the friend who has them is connected.
- Everything else stays separate: ammunition, salvage, relics, documents, weapon parts, skills and experience, except the experience for a cutscene. Each player can take each of them once in their own game.

## Radar and player details

- The white center is you. Yellow numbered dots are connected players in the same base area; red dots mean dead. Numbers match the peer rows. The radar uses world XY axes (Z is up), not camera direction; right is +X and up is +Y. It does not rotate when you turn.
- Each axis spans 2000 game units in either direction. Distant players outside the square are omitted; distance and height difference remain in the text. Units are not claimed to be meters.
- F9 hides/shows coordinate and state details. Opening the friend list temporarily hides those details.
- A different area is shown as `other area`. A menu, loading screen, unavailable read or sample older than 500 ms shows `menu/loading or stale state` and removes the dot. Network loss is reported after 3 seconds as before.
- Your own unavailable state includes a reason such as `main-state` (normally menus), `level-transition`, `area-name` or `player-instance`. If it remains unavailable while standing in a loaded level, send `trcoop.log`; its `capture:` entries include the failed stage and state values.
- `CP unit:id` reports the checkpoint identifiers observed in memory. It does **not** mean a save was transferred, committed to disk or applied to another player. Different world states can share an area name; the radar does not establish synchronized worlds.
- Puzzles, doors and other world objects are not synchronized, and there is no shared campaign save.

This is a prototype. Puzzles, ordinary loot and campaign saves remain local to each game, so all players should start from the same story point: a scene waits for whoever is behind.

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
