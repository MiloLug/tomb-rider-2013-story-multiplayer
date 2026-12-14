# Connectivity test mod

Status on 2026-12-14 of the first code of the project: a `faultrep.dll` proxy that links two Steam friends' games and shows the link on screen. How it works: [architecture.md](../dev-context/architecture.md). Build and install: [dev-context](../dev-context/README.md). Player instructions: [src/README.md](../../src/README.md).

## Goal and decisions

Goal: pick a Steam friend in the game, connect through Steam (direct P2P when possible, relay otherwise), show a green square while the link works and a blue one while the player fires, and show a text status (offline, connecting, direct or relay). Install for the other player: one file, `faultrep.dll`, copied beside `TombRaider.exe`; no patcher, no game files changed.

| Decision | Effect |
|---|---|
| Only the caller's shots count in this test | the caller fires in a level; the friend stays in the main menu |
| One player picks, the other accepts | `F6` pick, `F7` call or accept, `F8` hang up |
| The friend has a Steam copy and can test | Steam P2P between two accounts |
| No second PC or account for solo tests | every connection step needs the friend's time |
| Compilers and libraries install into `local-tmp/` | portable Zig in `local-tmp/tools/zig/` |

## Stages

| Stage | Passes when | State | If it fails |
|---|---|---|---|
| 1. Toolchain builds an x86 DLL | PE machine `0x14c` | passed (Zig 0.17.1) | portable llvm-mingw i686 |
| 2. Proxy loads | game starts, log written | passed as `faultrep.dll`; `version.dll` failed (below) | launcher that starts the game suspended and injects |
| 3. Panel | visible in the main menu and in a level | user saw the panel and the friend list; whether in the menu, a level or both was not recorded | inline detour of `Present` |
| 4. Tick | runs every frame, and keeps running while alt-tabbed | log shows ticks and the rate samples; rate while alt-tabbed **unverified** | replan |
| 5. Shots | counter rises on each pistol and bow shot | log shows the counter rising 1 to 4 in a level; blue square on screen **unverified** | the fire action (ID 175) through the player's `UniversalController`, **unverified** ([animation-camera-input.md](../tr2013-modding-knowledge/animation-camera-input.md)) |
| 6. Steam | interfaces resolve, friend list matches Steam, a callback fires through the hand-built callback object | passed (below) | wrong interface version or slot: fix from the DLL; callback unusable: pairing through rich presence |
| 7. Friend session | accept works, green on both screens, blue on the friend's screen on the caller's shot | not run | no packets: probe `ISteamNetworkingMessages` ([steam-and-eos.md](../p2p-knowledge/steam-and-eos.md)) |

## Runs on the development machine (2026-12-14)

Windows 11, DirectX 11, 2560x1440, Steam build 9573671.

1. `version.dll` proxy: no panel and no `trcoop.log`; the DLL never ran. The module list of the running game showed `apphelp.dll` and `AcGenral.DLL`: Windows applies a compatibility shim to `TombRaider.exe` that loads the system `version.dll`, `winmm.dll` and `msacm32.dll` before the game's imports bind. A stand-in exe under `__COMPAT_LAYER` reproduced it without the game. The proxy moved to `faultrep.dll`, a static import of the game the shim does not take; `load_test` guards it.
2. `faultrep.dll` with temporary Steam probes: the log showed the tick hooked, Steam ready, a known exe build, DirectX 11, the first `Present` on its own thread, the 2560x1440 back buffer (format 28), `F6` listing friends, and the shot counter rising on 4 shots. The user saw the panel and the friend list, and `F6` stepping through it. The probes, since removed from the code:
   - callbacks 304 and 336, each registered through a hand-built callback object like the one for session requests, fired;
   - a 4-byte packet sent to the player's own SteamID came back, with the session reported active and not relayed.
3. Clean build `20261214-1659` (probes removed, review fixes in): all four checks pass; installed in the game folder of the development machine; not launched in the game yet.

## Next session

Both players use builds of the same protocol (`trcoop v1` on the panel's last line); the build id may differ.

1. Solo, once: the panel's last line reads `trcoop v1 <build id>`, `F6` lists friends, the square turns blue on a shot in a level, the panel survives 20 s alt-tabbed.
2. Both install the DLL ([src/README.md](../../src/README.md)) and stay in the main menu, except the caller, who loads a level.
3. Caller: `F6` until the friend is selected, `F7`. Friend: `F7` on "wants to connect". `F8` there instead mutes the caller until 60 s after their calls stop. No prompt: the friend calls back with `F6`, `F7`.
4. Both squares green. The caller fires: both squares blue.
5. Record from the panel and both `trcoop.log` files: whether the prompt appeared, `direct` or `relay`, the ping, any `Steam P2P error <n>`, the `link:` lines. Then `F8`.

No packets arrive: probe `ISteamNetworkingMessages`. Always `relay`: the same probe is the follow-up, since the old API may relay all traffic (**unverified**).

## Unverified

- Everything between two accounts: the session request reaching the friend (callback 1202), the connected state, direct or relay, ping, blue on the friend's screen.
- Blue square seen on screen, panel in a level, after a resolution change and after alt-tab; uninstall; any machine but the development one.
