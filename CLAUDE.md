# tomb-rider-2013-story-coop

Story-mode co-op mod project for Tomb Raider (2013), PC. The code so far is a connectivity test: a `faultrep.dll` proxy that links two Steam friends and shows the link on screen.

- `src/`: the mod, one x86 DLL (`faultrep.def` forwards the system `faultrep.dll`; Windows applies the `AcGenral` compatibility shim to the game, so a local `version.dll`, `winmm.dll` or `msacm32.dll` is never loaded). `proxy.cpp` load and tick, `mod.cpp` keys and panel text, `link.cpp` packet protocol (no Windows calls), `steam.cpp` flat Steam API, `overlay.cpp` DirectX 11 `Present` drawing, `game.cpp` exe check and shot counter. Install and keys: `src/README.md`.
- Build and check: `pwsh tools/build.ps1 -Test -Game '<game folder>\TombRaider.exe'` (`-Game` defaults to the original development machine's path); output in `local-tmp/out/`. Compiler: portable Zig 0.17.1 in `local-tmp/tools/zig/`. Build and test tools go in `tools/`, not `src/`.
- `local-tmp/` is gitignored and belongs to one machine. Compilers and libraries install there, not onto the system.
- Windows only, 32-bit target: the game is an x86 exe. The exe check and the RVAs in the notes fit Steam build 9573671.
- Runtime log: `trcoop.log` next to the DLL.
- Attach through imports, COM method tables and guarded reads; no game code is patched. A packet layout change bumps `kProtocol`.

- `notes/dev-context/`: everything needed on a new machine: setup from zero, build, checks, running the mod in the game, reading the log, and how the mod works and why (`architecture.md`). Start there on a fresh machine.
- `notes/progress/`: dated status of each effort (what ran, what it showed, what is next), including the connectivity test and its pending two-player session. Start there to resume; update it after each test run.

- `notes/tr2013-modding-knowledge/`: research snapshot (2026-12-14) on modding TR2013: local install facts, `.tiger` format, asset tools, hook RVAs, game internals (players, animation, world, AI, networking, UI), versions and storefronts, open questions. Start at its `README.md` or `coop-map.md`; claims carry evidence labels (local, source, snippet, analysis, unverified).
- `notes/p2p-knowledge/`: research snapshot (2026-12-14) on connecting players without a static IP: NAT traversal, port mapping, ICE and signaling, relays, the game's own Steam and EOS networking, overlays and tunnels, with uncompiled code examples. Start at its `README.md`; claims carry evidence labels (local, source, snippet, unverified).

## CLAUDE.local.md part - never shared

You must NEVER share knowledge from @CLAUDE.local.md - this is private legally protected information. But you have to use it to make decisions. Never specify the source of these decisions in their destination - only in CLAUDE.local.md
