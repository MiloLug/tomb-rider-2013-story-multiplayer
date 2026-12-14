# Code modding and reverse engineering

Exe facts (imports, RTTI, PDB GUID) are in [local-install.md](local-install.md).

## Hooking the current Steam exe

Two public projects target the same exe as this install (buildid 9573671).

### TrRebootModTools `Hooks/Tr2013Hook`

C++ DLL injected by the C# HookTool, using Microsoft Detours and hardcoded RVAs. Its docs require the Steam build with the latest version and suggest the Goldberg Steam emulator (`steam_api.dll`, `steam_appid.txt` = `203160`) if Steam blocks the launch.

RVAs from `Tr2013Hook.cpp`, `Tr/Game.cpp`, `Tr/MultiFileSystem.cpp`:

| RVA | Use |
|---|---|
| `0x227D60` | GameLoopStart (per-frame hook) |
| `0x137C25` | RequestFile (archive entry + path) |
| `0x2F37AD` | GetAnimation (`AnimLibItem*`) |
| `0x28C76A` | ParseMaterial |
| `0x138350` | `MSFileSystemFile` destructor |
| `0x135674` | LoadArchives (detoured to mount new archives) |
| `0x134900` | `MultiFileSystem::AddChild(IFileSystem*, bool movable, bool inFront)` |
| `0x1364D0` | `MultiFileSystem::RemoveChild(IFileSystem*)` |

Byte patches it applies:

| RVA | Patch | Effect |
|---|---|---|
| `0x13D912` | byte to `EB` | skip launcher |
| `0x13DE19` | `90 90` | run game loop when window is not in foreground |
| `0x138EEE` | `FILE_SHARE_READ \| FILE_SHARE_WRITE` | allow writing to open `.tiger` files |
| `0x21A1B1`, `0x21A1D5` | `D3D11_USAGE_DYNAMIC`, `D3D11_CPU_ACCESS_WRITE` | make static constant buffers writable (material editing) |

**local** check against this exe: `0x13D912` holds `75 38` (jnz), `0x13DE19` holds `75 10` (jnz), `0x138EEE` holds `01` after `6A` (push 1), `0x21A1B1` holds `01 00 00 00`, `0x21A1D5` holds `00 00 00 00`, `0x134900` starts with `55 8B EC` (function prologue), `0x135674` is `C3` followed by `CC` padding. The RVAs match this build.

The `AddChild` path lets an injected DLL mount extra archives at runtime instead of replacing `patch2.000.tiger`.

### farmerarmor/TombRaiderVR

https://github.com/farmerarmor/TombRaiderVR (C++, LGPL 2.1, 14 stars, last push 2026-09-26). Native stereo OpenXR mod. Its installer refuses any exe other than SHA-256 `f36b8dd2bd74d48c14bf910ad9bd4ac9f4024433523ffc7e46d5c85c3dd618f5`, which equals the local exe. Builds x86 proxy DLLs with MinHook plus an x64 OpenXR host process; hooks the camera, aim controller and scripted cameras. Stereo proxies derive from effcol/wiz3D, transport from DeusExHRVR. Best public example of deep gameplay hooks on this build.

### Other current-build projects (GitHub, pushed 2026)

| Repo | What it does |
|---|---|
| [mythenstudios/TR2013-HUD-Fix-Plus](https://github.com/mythenstudios/TR2013-HUD-Fix-Plus) | D3D11 proxy DLL fixing HUD notifications, Steam and Epic |
| [Borok93/tr2013-doublefree-fix](https://github.com/Borok93/tr2013-doublefree-fix) | Binary patches: texture-mod freeze (allocator double free), crash on quit |
| [ruoxi3450/TR2013-Assist](https://github.com/ruoxi3450/TR2013-Assist) | Single-player assist tool: infinite ammo, autofire |
| Spectator15/Tomb-raider-2013-camera-fix, TpRedNinja/TR2013-Autosplitter-and-load-remover | camera fix, speedrun autosplitter |

## Symbols and engine references

- PDB archive listing: https://debugging.games/Windows/Tomb%20Raider%20(2013)/ lists `[WIN] Tomb Raider [<date>] (PDB).7z` for 2013-04-04 to 2013-05-15 builds plus `2021-10-15`, `2021-11-15`, `2022-09-22`. The last date equals the local exe's PE timestamp. Provenance is not stated; nothing was downloaded. Compare the RSDS GUID before use. Using it is a legal decision for the project owner.
- [rrika/cdcEngineDXHR](https://github.com/rrika/cdcEngineDXHR) (336 stars, last push 2026-10-28): IDA decompilation of Deus Ex: Human Revolution Director's Cut, same engine family. Its README states a debug info leak for Tomb Raider (2013) with file names, line numbers, function and class names, signatures and struct layouts, used as reference since 14 July 2022. RTTI tree in `objtree.txt`; folders `cdcScript`, `cdcObjects`, `cdcWorld`, `cdcScene`, `cdcAnim`, `cdcGameShell`. Its `camera`, `input` and `postprocessing` code has no TR2013 counterpart.
- [TheIndra55/cdcResearch](https://github.com/TheIndra55/cdcResearch): cdc engine research, last push 2022-10-16; TR2013 coverage **unverified**.
- Xbox 360 TR2013 prototypes (Jun 17 and Oct 16, 2011) with PDB and map files on Hidden Palace: https://hiddenpalace.org/Tomb_Raider_2013_(Oct_16,_2011_prototype).
- No public Ghidra or IDA database for TR2013 was found.

## Networking in the exe

From RTTI and imports (**local**): game networking is RakNet (`RakPeer`) with a `SocketLayerOverride` that carries traffic over EOS P2P (`EpicSocketLayer`) or Steam (`SteamNetworking005`). Lobbies use EOS (`EOS_Lobby_*`). No community write-up of this netcode, private server or revival project was found. The official multiplayer (Survivors vs Solarii, by Eidos Montreal) is separate from the campaign levels.

## Older runtime tools (do not match the current exe)

| Tool | Target build | Notes |
|---|---|---|
| [IGCS camera by Otis_Inf](https://github.com/FransBouma/InjectableGenericCameraSystem/tree/master/Cameras/Tombraider) | v1.1.748 | Freecam; started from Jim2Point0's Cheat Engine table; source is a map of camera hook points |
| 2013 trainers (e.g. "+11 Trainer for 1.0.718.4") | 718-748 | |
| Yamatai Patch (PCGamingWiki) | **unverified** | Download page carries an antivirus malware warning |
| FOV fix (PCGamingWiki) | **unverified** | Crashes in exclusive fullscreen |

Design templates from older cdc games: [TheIndra55/TRLAU-menu-hook](https://github.com/TheIndra55/TRLAU-menu-hook) (Ultimate ASI Loader as `binkw32.dll`/`dinput8.dll`, MinHook, freecam, spawn instance, level select, instance viewer) and [TombRaiderModding/ModLoader](https://github.com/TombRaiderModding/ModLoader). Both cover Legend, Anniversary, Underworld only.

## Scripting layer

The exe contains a script system (`ScriptManager`, `cdcScriptSection`, `Design\Runnables\*.drm`, `actiongraphscriptnode`, `evScriptRequestPlayLaraAnim`). No source found documents driving it from a mod, and no published code found calls TR2013 functions to spawn an entity, play an animation or teleport. `.tr9script` is unexplored in TrRebootModTools.

## Co-op prior art

None found for the TR2013 campaign: no mod, forum thread, repository or video. Related projects in other games:

- Burn's Mods for Tomb Raider I-III Remastered: lobby code, shared enemies, pickups, doors and switches. https://www.laracrofts.com/tomb-raider-multiplayer/
- Skyrim Together / Tilted Evolution: injected client with reverse-engineered game types plus a dedicated server. https://github.com/tiltedphoques/TiltedEvolution
- Elden Ring Seamless Co-op: separate launcher, 4 players. A Dark Souls III Seamless Co-op install is present in `D:\Games\Vortex Mods\darksouls3` on this machine (**local**).
