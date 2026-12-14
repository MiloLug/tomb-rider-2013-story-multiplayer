# trcoop connectivity test

Two Tomb Raider (2013) games link through Steam. A panel in the top left shows the link; a shot turns its square blue on both screens.

Both players need the Steam copy, DirectX 11 (the game's default on current hardware) and the same `faultrep.dll`.

## Install

1. Steam: right-click Tomb Raider, Manage, Browse local files.
2. Put `faultrep.dll` next to `TombRaider.exe`. If a `faultrep.dll` is already there, it belongs to another mod: do not overwrite it.
3. Start the game from Steam.

Uninstall: delete `faultrep.dll` and `trcoop.log`.

## Connect

The caller presses `F6` to list friends (again for the next one) and `F7` to call. The other player sees "wants to connect" and presses `F7`. `F8` hangs up. The main menu is enough.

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
