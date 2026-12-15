# Player snapshots and radar — 2026-12-14

**2026-12-15 follow-up:** the initial live test exposed an incorrect area offset in this revision. It is fixed and the production reader now passes a live first-camp probe; see [first-camp fix](capture-first-camp-fix.md). Use the newer v2 DLL, not build `20261214-2336`. The details below record the initial implementation/testing status.

## Confirmed live transport result

The user reported a successful two-account Steam connection: the other player fired and the receiving player's green square turned blue. The installed game's log records connection establishment and `steam route direct, error 0`. Its original single-link log format indicates the earlier connectivity build; do not treat this as a live test of the multi-peer extension or this v2 build. No Steam IDs are copied into these notes.

## Implemented

- `capture.cpp` reads the first local player's instance position, yaw, lifetime ID, dead flag, main game state, pause mode, base-area name and optional `GlobalSave` checkpoint identifiers. It checks playable state, pending level change, pointer bounds, local-player location and instance flags. Failed reads clear the sample; manager/player/instance identity is checked again before publication. No game functions are called and no game memory or saves are written.
- `game.cpp` supplies guarded `ReadProcessMemory` access only after the existing executable build check. Samples are captured every 100 ms. State changes and one positional sample every 5 seconds are logged for runtime diagnosis.
- Protocol v2 is a 184-byte packet: the existing 24-byte link header followed by a fixed-width 160-byte snapshot. No pointers, handles or uninitialized string tails are sent. Instance IDs describe sender-local lifetimes only, not a shared object namespace. Calls/hangups carry an empty snapshot; gameplay snapshots are sent only on an established connection.
- Validation rejects unknown flags, nonfinite/out-of-range coordinates, malformed/unterminated area names and inconsistent inactive states. Duplicate/out-of-order state packets cannot revive a lost connection or refresh coordinates. Menu snapshots clear old positions. Link reset clears snapshots; samples older than 500 ms or from a different protocol are inaccessible to the renderer.
- Each of three peer slots receives its own snapshot. The existing square now contains a fixed-world-XY radar, local center and numbered remote dots. A matching base-area name and fresh gameplay samples are required. The panel includes distance in game units, height difference, alive/dead/paused status and optional checkpoint identifiers. F9 toggles details; friend selection takes priority.

## Verification

Build `20261214-2336`, Zig 0.17.1, x86 Windows. All six checks passed without compiler warnings:

| Check | Coverage |
|---|---|
| `link_test` | Existing connection/shot behavior; snapshot delivery; stale suppression; duplicates while connected/lost; recovery; NaN/unterminated text rejection; menu clearing; legacy protocol diagnosis |
| `peers_test` | Six-link/four-endpoint simulation including distinct snapshots delivered to every other peer; existing capacity, disconnection/rejoin and request-queue cases |
| `capture_test` | Fake game memory; valid position/checkpoint extraction; failure of every individual read; optional checkpoint failure; menus, loading, pause, death; remote-player rejection; identity change during capture; invalid floats/names; address overflow |
| `overlay_test` | Hardware DX11 readback in RGBA8, BGRA8 and R10G10B10A2; original square; white local and yellow remote markers; removal after hiding a marker; Present hook and resize |
| `dll_test` | Forwarded faultrep exports and installed EXE build check |
| `load_test` | Proxy loads under the compatibility shim |

Command:

```powershell
& ./tools/build.ps1 -Test -Game 'C:\Program Files (x86)\Steam\steamapps\common\Tomb Raider\TombRaider.exe'
```

Output is `local-tmp/out/faultrep.dll`. The installed DLL was not changed. The game was not running during implementation: live memory capture, the radar in a story level and networked v2 snapshots are **not yet verified**. Automated fake-memory tests validate reader behavior against the documented layout, not the layout's behavior during actual gameplay.

## Next live test

1. Close the game on both machines, preserve the old test DLL and install this same v2 DLL on both. The footer should say `trcoop v2 20261214-2336` (or the matching newer build).
2. Solo first: load a story save. `You` should show the base area and changing XYZ values while moving. F9 toggles details. Check `snapshot:` entries in `trcoop.log` if it remains unavailable.
3. Connect through F6/F7. Load the same area on both machines. Walk toward/away from one another; the numbered dot and distance should change. Turn in place: the radar should stay fixed to world axes. Jump or climb: the Z difference should change.
4. Pause, die/reload, return to menu and load again. Check flags, disappearance/reappearance of dots, recovery after a loading interruption, and that stale positions do not remain visible. Different areas should show `other area` with no dot.
5. Fire on both sides to regress the confirmed shot indicator. Keep logs from both runs.

## Limits and next engine work

This is remote-player telemetry and visualization, **not** a remote player actor. The radar does not interpolate, extrapolate, rotate with the camera or compensate for possible world-origin relocation. Base-area equality alone does not prove equal campaign/world state. Checkpoint IDs are telemetry and not a durability guarantee; this code does not transfer saves or persist co-op progress.

The next actor step requires resolving the documented controller `-1`, viewport, logout, death/reset and removal hazards before enabling `IntroducePlayer`. Current project policy permits guarded reads/import/table hooks and forbids patching game code; the research's proposed inline detours are not implemented here. A safe actor lifecycle and a proven game-thread application point remain prerequisites for gameplay replication. Authoritative campaign membership and durable checkpoint transfer remain as described in [multi-peer implementation gates](multi-peer.md#next-implementation-gates-for-seamless-story-co-op).
