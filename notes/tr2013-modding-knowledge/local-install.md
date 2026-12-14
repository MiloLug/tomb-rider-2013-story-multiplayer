# Local install

All facts in this file are **local**, read on 2026-12-14.

## Location and build

- Game folder: `D:\Games\Steam\steamapps\common\Tomb Raider` (16 GB).
- Steam root `C:\Games\Steam`, libraries `C:\Games\Steam` and `D:\Games\Steam`.
- `appmanifest_203160.acf`: buildid `9573671`, depots `203161`, `203162` (exe, 19 198 000 bytes), `203163`. No beta branch selected. Language `russian`.

## TombRaider.exe

| Property | Value |
|---|---|
| SHA-256 | `f36b8dd2bd74d48c14bf910ad9bd4ac9f4024433523ffc7e46d5c85c3dd618f5` |
| Machine | x86 (32-bit), Large Address Aware |
| PE timestamp | 2022-09-22 22:26:02 UTC |
| ImageBase / ASLR | `0x400000`, ASLR on (hooks use base + RVA), NX on, CFG off |
| Protection | no SteamStub `.bind` section, no Denuvo, no anti-cheat files in the folder |
| VERSIONINFO | FileVersion and ProductVersion `1.01`, CompanyName `Square Enix`; no build number (the exe formats one at runtime with `v%d.%02d.%d.%d`) |
| CRT | MSVC 2015+ (`VCRUNTIME140.dll`, `api-ms-win-crt-*`), `msvcp140.dll` and `vcruntime140.dll` shipped in the folder |
| `.text` | RVA `0x1000`, virtual size `0x9531FB`, raw size `0x953200` |
| Sections | `.text .rdata .data .shad .tls .gfids _RDATA CPADinfo .rsrc .reloc` |

### Imports and dynamic loads

- Static imports: `KERNEL32`, `USER32`, `GDI32`, `ADVAPI32`, `ole32`, `OLEAUT32`, `WS2_32`, `binkw32.dll`, `steam_api.dll` (15 functions), `EOSSDK-Win32-Shipping.dll` (108 functions: Lobby, LobbySearch, LobbyDetails, P2P), `WINMM`, `dbghelp`, `faultrep`, `WININET`, `SHELL32`, `SHLWAPI`, `VERSION`, `CRYPT32`, `COMDLG32`, `MSACM32`, CRT.
- Loaded by name at runtime: `d3d11.dll`, `dxgi.dll`, `d3d9.dll`, XInput.
- Proxy-DLL candidates: `faultrep.dll` (static import, used by the mod in `src/`), `binkw32.dll` (game-local, untested). Windows applies a built-in compatibility shim to `TombRaider.exe` (`apphelp.dll`, `AcGenral.DLL`) that loads the system `version.dll`, `winmm.dll` and `msacm32.dll` before the exe's imports are bound, so local copies of those are ignored (**local**, module list of the running game, 2026-12-14). Load routes: [ui-render-loader.md](ui-render-loader.md#loading-the-dll).

### Strings of interest

- Engine: internal name `tr9`, engine namespace `cdc` (Crystal Dynamics engine), Nixxes app layer `NxApp`/`NxEpic.h`/`NxInput`.
- Networking RTTI: `RakNet::RakPeer`, `RakNet::RakPeerInterface`, `RakNet::SocketLayerOverride`, `EpicSocketLayer`, `NetGameRulesOverrides`, `RMC_NotifyPeersOfConnectionLoss`, Steam interface `SteamNetworking005`, EOS session tasks `CreateEpicSessionTask`, `JoinEpicSessionTask`, `MigrateEpicSession`.
- Gameplay RTTI and strings: `FreeCameraController`, `FreeCam Zoom:DOF Menu`, `evScriptRequestPlayLaraAnim`, `evControlCheat`, `Skew Cheat Enabled!`, `ScriptManager::Update`, `Invalid script type version; try rebuilding resources`, Scaleform `ActionScript`.
- Data paths: `%s.drm`, `%s%s.mul`, `%sDesign\Runnables\%s.drm`, `%sDesign\Image Resources\%s.drm`.
- Hardcoded archive names: `BIGFILE.000.tiger`, `TITLE.000.tiger`, `PATCH.000.tiger`, `JCONTENT.000.tiger`, `PATCH2.000.tiger`, `PATCH3.000.tiger`.

### Command-line arguments found in the exe

`-nolauncher`, `-noepic`, `-benchmark`, `-benchmarkini`, `-dxdiag`, `-relaunchmce`, `-DevPort`, `-DevCredentials`, `-epicapp`, `-epicenv`, `-EpicPortal`, `-epicusername`, `-epicuserid`, `-epiclocale`. Only `-nolauncher` is documented by any source found.

## Folder contents

| Path | Notes |
|---|---|
| `bigfile.000-003.tiger` | 4 parts of one archive, base data |
| `bigfile_ENGLISH/JAPANESE/RUSSIAN.000.tiger` | language data |
| `title*.tiger`, `patch*.tiger`, `patch2*.tiger`, `patch3.000.tiger`, `jcontent*.tiger` | updates and extra content |
| `DLC\PACK4..PACK8.000.tiger` | DLC archives |
| `movies\*.bik` | Bink videos (`NewGameIntro`, `Sc3Snippets`, `ww2sos_snippets`) |
| `Survival Edition Content\` | artbook, comic, poster, soundtrack |
| `EmptySteamDepot\` | empty |
| `benchmark_mode.docx` | benchmark instructions |

Archive IDs and file counts are in [archive-format.md](archive-format.md).

## Settings and saves

- `HKCU\Software\Crystal Dynamics\Tomb Raider`: `TextLanguage`.
- `HKCU\Software\Crystal Dynamics\Tomb Raider\Graphics`: `RenderAPI`, `Fullscreen`, `ExclusiveFullscreen`, `FullscreenWidth/Height/RefreshRate`, `StereoEnabled`, `StereoDepth`, `StereoStrength`, `HairQuality`, `TextureQuality`, `LODScale`, `EnableTessellation`, and others.
- `HKCU\Software\Crystal Dynamics\Tomb Raider\Controls`: numbered key bindings.
- Saves: `C:\Games\Steam\userdata\<steamid>\203160\remote\` holds `save1.dat`, `profile.dat`, `lastcamp.dat` (Steam Cloud). The TrRebootModTools docs say TR2013 saves live in the Documents folder; on this machine they are in Steam userdata.
