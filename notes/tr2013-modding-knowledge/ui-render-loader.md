# UI, rendering and loading

What a co-op DLL needs around the game logic: showing text, menus and markers, drawing an overlay, projecting world positions, the audio listener, getting the DLL loaded, and what in the exe can get in the way. Target: Steam buildid 9573671. Addresses are RVAs. Statements are **analysis** unless marked **unverified**.

## Loading the DLL

### How the exe resolves DLLs

- No TLS callbacks, no delay imports, no `SetDllDirectory` or `SetDefaultDllDirectories` import. The manifest requests `asInvoker` and `dpiAware` and redirects no system DLL. The normal Windows search order applies, exe folder first.
- Static imports are mapped before the entry point runs. Candidates for a proxy are those absent from `KnownDLLs` (registry list read on this machine).

| DLL | How loaded | Where the real one lives | Note |
|---|---|---|---|
| `winmm.dll` (28 functions), `version.dll` (3), `wininet.dll` (9), `dbghelp.dll` (12), `faultrep.dll` (1), `msacm32.dll` (6), `crypt32.dll` (7) | static import | system | earliest route; a proxy beside the exe serves every module in the process, so it must forward the real DLL's full export table |
| `binkw32.dll` (13), `steam_api.dll` (15), `EOSSDK-Win32-Shipping.dll` (108) | static import | game folder | a proxy means renaming the original |
| `d3d9.dll` | `LoadLibraryA`, bare name, `cdc::PCDeviceManager::Create` `26DAB0` | system | runs on every start, also in DX11 mode |
| `d3d11.dll`, `dxgi.dll` | `LoadLibraryA`, bare name, `cdc::PCDX11DeviceManager::Create` `240360` | system | from `cdc::D3D_PreInit` `2433E0`, before the launcher window |
| `nvapi.dll` | `LoadLibraryA`, bare name, `12C0` | system, NVIDIA only | device creation and adapter enumeration |
| `atiadlxx.dll`, `atiadlxy.dll` (`ADLWrapper::Load` `23EAE0`), `atidxx32.dll` (`241E40`) | `LoadLibraryA`, bare name | AMD driver only, absent on this machine | |
| `dsound.dll` | `LoadLibraryA` from the FMOD DirectSound output | system | late |
| `xinput1_4.dll`, `xinput9_1_0.dll` | `LoadLibraryW`, bare name | system | input init |

- DirectInput is created through COM: `cdc::InputDevice::Create` `1483D0` calls `CoCreateInstance(CLSID_DirectInput8)`, and the exe holds no `dinput8.dll` string. COM loads the registered system DLL by full path, so `dinput8.dll` beside the exe is not a reliable proxy name (**unverified** at runtime).

### Routes

| Route | Writes to game folder | Status |
|---|---|---|
| Proxy `faultrep.dll` beside the exe | yes | used by the mod in `src/`; `version.dll` and `winmm.dll` do not work. Windows applies a built-in compatibility shim to `TombRaider.exe` (`apphelp.dll`, `AcGenral.DLL`) that loads the system `version.dll`, `winmm.dll` and `msacm32.dll` before the exe's imports are bound, so local copies of those are ignored (**local**, module list of the running game, 2026-12-14). |
| Own launcher: `CreateProcess` suspended, remote `LoadLibrary`, resume | no | **unverified**; Steam relaunch applies (below) |
| Inject into the running process | no | **unverified** |
| Proxy of an absent bare name (`atiadlxx.dll` on a non-AMD machine) from a folder on `PATH` or the working directory | no | **unverified**; fragile, breaks on AMD |

`WinMain` (`13FD40`) calls `SteamAPI_RestartAppIfNecessary(203160)`; `nx::NxSteamImpl::Initialize` (`8F80C0`) also calls it, with its own parameter. When it returns true in `WinMain`, the process exits and Steam starts a new process, which an injector would miss. A `steam_appid.txt` normally suppresses this (**unverified**). Without Steam running, `MyWinMain` (`13D1A0`) shows "Steam must be running to play" and returns.

### Startup order (for hook timing)

`WinMain` `13FD40`, then NxApp init (where the crash filter is presumably installed, **unverified**), then the Steam restart check, then `MyWinMain` `13D1A0`: `SteamAPI_Init`, command line, registry settings, archives, mutex check, `D3D_PreInit`, launcher, `GameWindow::Create`, `D3D_Init` `243340`, `MainG2` `333890` (main loop).

A mod must not do its setup in `DllMain`. Install hooks there at most; wait for the first call of a game-thread hook.

## Threads and the per-frame hook

`MainG2` `333890` runs on the main thread. Per iteration it calls, among others, `MainTracker::Process` `33C040`, `UiMenuStateManager::Process` `67DEB0`, `TextChatDisplayManager::Process`, input polling and `cdc::GameShell::UpdateLoop(float)` `13F1D0`. `UpdateLoop` runs sound update, triggers, scripts, then a virtual platform update; `cdc::PCGameShell::PlatformUpdateLoop` `13DC60`, which calls `GameWindow::Poll` `13DCF0`, is its PC implementation (**unverified** link).

In DX11 mode `GameWindow::Create` `13BF10` starts a separate window thread, `GameWindow::WindowThreadProc` `13F590`, so window messages arrive on neither the main nor the render thread. In DX9 mode the window is created on the calling thread.

| RVA | Name | Thread | Use |
|---|---|---|---|
| `13F1D0` | `cdc::GameShell::UpdateLoop` | main | game logic, UI calls, network pump. Also called from init and the loading screen |
| `2279B0` | `cdc::PCDX11RenderDevice::ExecuteFlush(bool)` | render | records the frame into D3D11 and presents |
| `227D0B` | call `[vtbl+0x20]` inside `ExecuteFlush` | render | `IDXGISwapChain::Present(syncInterval, 0)` |
| `227D50` | `cdc::PCDX11RenderDevice::ExecuteFlushThread` | render | flush thread loop: 1 flush, 2 create swap chain, 3 `ResizeBuffers`, 4 quit |
| `227EE0` | `cdc::PCDX11RenderDevice::ExecutePostCollect` | varies | also calls `ExecuteFlush` in some multicore modes |
| `227610` | `cdc::PCDX11RenderDevice::EndFrame` | main (**unverified**) | hands the frame over |

The `227D60` address listed as "GameLoopStart" in [code-modding.md](code-modding.md) lies inside `ExecuteFlushThread`. It is a render-thread hook, not a game-logic hook.

`cdc::PCDX11RenderDevice::MulticoreMode` is `0` disabled, `1` flush, `2` full, `3` legacy, so the thread that presents depends on the mode. A mod should hook `Present` itself and assume no particular thread.

Thread ids: `cdc::iMainThreadId` `107CBEC`, `cdc::hMainThread` `107CBE8`.

## Device access for an overlay

Renderer choice: `cdc::g_CurrentRenderer` `1712664` (`0` DX9, `1` DX11), from the `RenderAPI` registry value (`9`, `10`, `11`, `0` auto).

| RVA | Name | Type |
|---|---|---|
| `1712270` | `cdc::PCDX11DeviceManager::s_pInstance` | pointer |
| `130F4D0` | `cdc::RenderDevice::s_pcInstance` | pointer to the render device **plus 0x10** |
| `1B14BD0` | `cdc::PCDeviceManager::s_pInstance` (DX9) | pointer |
| `107CD58` | `GameWindow::s_window` | `HWND` |
| `107CD56` | `GameWindow::s_windowIsActive` | bool |

| Structure | Offset | Type | Field |
|---|---|---|---|
| `PCDX11DeviceManager` | `0x28` | `HWND` | `m_hFocusWindow` |
| | `0x34` | `ID3D11Device*` | `m_pD3DDevice` |
| | `0x38` | `IDXGIFactory*` | `m_pDXGIFactory` |
| | `0x3C` | `ID3D11DeviceContext*` | `m_pImmediateContext` |
| `PCDX11RenderDevice` (`s_pcInstance - 0x10`) | `0x20D94` | `PCDX11RenderContext*` | `m_pDefaultContext` |
| `PCDX11RenderContext` | `0x14` | `HWND` | `m_hwnd` |
| | `0x18`, `0x1C` | uint | render width, height |
| | `0x40` | `IDXGISwapChain*` | `m_pD3DSwapChain` |
| `PCDeviceManager` (DX9) | `0x30` | `IDirect3DDevice9*` | `m_pD3DDevice` |

How a mod would do it (**unverified**):

1. From the game-thread hook, wait until `m_pDefaultContext->m_pD3DSwapChain` is non-null.
2. Hook swap chain vtable slot 8 (`Present`) and slot 13 (`ResizeBuffers`). Release the overlay's render target view in the latter.
3. Draw with ImGui or similar inside `Present`. Take game state as a snapshot made on the main thread.
4. For input, subclass `s_window`; the procedure then runs on the window thread, so queue events for the main thread. The game also reads raw input.

Support DX11 only and set `RenderAPI` to `11`.

## Showing text and prompts

All calls below belong on the main thread (**unverified** that any is safe elsewhere). `MenuManager::s_MenuManager` is a static object at `20CF9C0`. Its local player id is `m_playerData[0].introUniqueID`, at `MenuManager + 0x118`.

| RVA | Name and signature | What it does |
|---|---|---|
| `31D620` | `cdc::UIDRAW_Text(Vector2* pos, uint argb, uint align, char* fmt, ...)`, cdecl | engine font at a 0..1 screen position; saves and restores font state. `align & 3`: 0 left, 1 right, 2 centre; `align & 0xC`: 4 above, 8 middle |
| `13A4D0` | `cdc::FONT_Print(char* fmt, ...)`, cdecl | queues formatted text (1024-byte buffer) at the current cursor |
| `13B390`, `13B3F0`, `13B400` | `cdc::Font::SetCursor(x, y)`, `SetRGBA(uint)`, `SetScale(x, y)`, static | cursor in a 512 x 448 virtual screen |
| `13A550` | `cdc::Font::Flush(bool)` | draws the queue; called from the engine's end-of-scene code |
| `2CE9F0` | `Subtitle::Add(char*)`, thiscall on `gSubtitleHandler` `1CF7D10` | copies the string into a 16-entry queue shown as subtitles; a leading `[...]` block is parsed as markup |
| `694BE0` | `MenuManager::SetSubtitleLine(int line, char* text, bool, int, int)` | opens the subtitle movie if needed and invokes `_root.SetSubtitleLine` with the raw string |
| `683C60` | `MenuManager::PushNotification(char* text, int titleId, int button0Id, int button1Id, int type, Callback* cb)` | dialog popup; type 0 none, 1 confirm, 2 yes/no; negative button id gives the localized default; text copied, 512 bytes. It enables a UI input section |
| `67B2C0` | `MenuManager::OpenActionPrompt(int playerId, GlobalEnum kind, char* text, bool blink, uint priority)` | HUD action prompt; returns a prompt id; stores the `text` **pointer**, so the buffer must outlive the prompt; stack of 16 |
| `64C590` | `MenuManager::CloseActionPrompt(int playerId, int promptId)` | removes it |
| `64ED50` | `MenuManager::DisplayTutorial(int playerId, char*, char*, char*, int, int)` | tutorial box, only when the tutorial movie is already open |
| `6AD480` | `TextChatDisplayManager::AddChatMessage(char* name, char* msg, bool teamOnly)`; `s_pInstance` pointer at `20D0B10` | multiplayer chat line, 128 bytes |
| `17C960` | `localstr_get(int id, bool*)` | localized string by id |
| `653CC0` | `MenuManager::GetLocalString(char* key)` | localized string by key |

`NotificationDisplayManager` and `TextChatDisplayManager` are both created in `MAIN_DoMainInit`, campaign included. Whether the chat movie can show in a campaign level is **unverified**.

The engine font is initialised in `MAIN_DoMainInit` and on language change from the global font resource, and is used by the free camera zoom menu and the loading screen code. Glyph coverage and visibility in the retail build are **unverified**. The debug helpers `CDCRenderer::DrawString` set the cursor and then call an empty function where the print would be, so do not use them.

Recommended for a first build: the overlay for connection status, `UIDRAW_Text` or `Subtitle::Add` for in-game messages (**unverified**).

## Scaleform (HUD and menu movies)

| RVA | Name | What it does |
|---|---|---|
| `141340` | `ScaleformManager::Get()` | singleton (static object `107DD30`) |
| `6C3E10` | `ScaleformManager::CreateMovie(ScaleformMovie*, Player*, callback, void*)` | instance of a loaded movie resource |
| `650040` | `MenuManager::FindMenu(UIMenuType, GlobalEnum*)` | resolves a menu type to a loaded movie resource, null if not loaded |
| `67B3B0` | `MenuManager::OpenMenu(UIMenuType, GlobalEnum*, Player*, int)` | find, create, position (split screen rect, camera or world attach) |
| `6C7720` | `ScaleformMovieInstance::Invoke(char* method, GFxValue* result, GFxValue* args, uint n, char* prefix)` | calls ActionScript; also virtual slot `+0x2C` |
| `6CA750` | `ScaleformMovieInstance::SetVariable(char* path, GFxValue*, char*)` | set a movie variable |
| `6C6710` | `ScaleformMovieInstance::GetVariable` | read one |
| `6CAA60` | `ScaleformMovieInstance::SetWorldSpaceInfo(...)` | places a movie in the world, attached to an instance bone or marker, optionally facing the camera |
| `6C9400` | `ScaleformManager::Render(bool)` | draws all movies |

`GFxValue` is 16 bytes: object interface `+0x0`, type `+0x4` (0 undefined, 2 bool, 3 number, 4 string, 5 wide string, 6 object), value `+0x8`. A plain string argument needs no allocation: type 4 and a `char*`. `ScaleformMovieInstance`: `m_gfxMovieInstance` `+0x48`, `m_playerOwner` `+0x4C`.

`UIMenuType` values of interest: 8 Pause, 14 PlayerHealth, 16 ActionPrompt, 17 FloatingPrompt, 35 GameHUD, 50 Multiplayer_IndicatorArrows, 51 Multiplayer_Lobby, 57 Multiplayer_PingTool, 84 ObjectiveIndicatorHUD, 89 Multiplayer_HUD, 90 Subtitle, 100 TextChat, 104 PC_JoinWithCode.

## Menus and a lobby screen

Front-end and pause screens are `UiMenuState*` objects held by `UiMenuStateManager` (`s_pInstance` `20CF83C`).

| RVA | Name | What it does |
|---|---|---|
| `656EB0` | `UiMenuStateManager::Init` | constructs every state |
| `6947C0` | `SetState(short* id, float transition)` | request a state |
| `6947F0` | `SetStatePrevious(bool, float)` | back |
| `684ED0` | `ReplaceCurrentState(short* id, float)` | replace top of stack |
| `64A870` | `ChangeState` | applies the request: old state exit (vtable `+0x20`), new state enter (vtable `+0x8`) |
| `6428C0` | `UiMenuStateGeneric(short id, UIMenuType, char* clip)` | base class of the EULA, PC invite and tabbed states: a movie clip with navigation items (**unverified** that it works on its own) |
| `65A810` and overloads | `UiMenuStateBase::InvokeStateMovie(char* method, ...)` | ActionScript call on the state's clip |

| Structure | Offset | Field |
|---|---|---|
| `UiMenuStateManager` (size `0x1838`) | `0x8` | `m_States[89]` |
| | `0x16C` | `short m_NavigationStack[32]` |
| | `0x1AC`, `0x1AE`, `0x1B0` | current, next, previous state id |
| | `0x1F4` | `char m_StateNames[89][64]` |
| `UiMenuStateBase` | `0x18` | `short m_StateID` |
| | `0x30` | movie instance |
| | `0x60`, `0x64` | menu type, clip name |

State ids of interest (names are `MENU_STATE_*`):

| Id | Name | Class | Clip |
|---|---|---|---|
| `0x05` | MAIN_MENU | `UiMenuStateMainMenu` | `menu_mc` |
| `0x0D` | `Init` constructs nothing in this slot (**unverified** that nothing else uses it) | | |
| `0x13` | MAIN_MENU_MULTIPLAYER | `UiMenuStateMultiplayerMenu` | `menu_mc` |
| `0x18` | COOP | `UiMenuStateBasicMatchSetup` | `State_Coop_mc` |
| `0x1F` | CUSTOM_MATCH_OPTIONS | `UiMenuStateMatchOptions` | `state_matchoptions_mc` |
| `0x22` | LOBBY | `UiMenuStateLobby` (enter `663F70`) | `State_Lobby_mc` |
| `0x31` | PAUSE | `UiMenuStatePause` (enter `664FA0`) | `clip_mc` |
| `0x34` | STATUS_COOP | `UiMenuStateScoreMenuBase` | `State_StatusCoop_mc` |
| `0x55` | PC_INVITE | `UIMenuStatePCInvite` (enter `6B2070`) | `content_mc` |

The `COOP` and `STATUS_COOP` states exist in code. Whether the movies still contain those clips is **unverified**.

How a mod would do it (**unverified**), cheapest first:

1. Lobby and settings in the overlay, opened by a hotkey or when state `0x05` or `0x31` is current. No game assets touched.
2. Reuse the multiplayer lobby movie by entering state `0x22` or `0x55` and hooking its input handlers. The states expect multiplayer session data.
3. A new entry in the main or pause menu needs the button list in the movie, so either an edited movie or ActionScript calls plus a hook on the state's `OnUiSelect` (`67AE70` for pause).

## A second player's HUD and marker

### One HUD, but split-screen viewports exist

- `MenuManager::m_playerData` has exactly one `PlayerMenuData` (size `0x698`). Health, ammo, prompts, radial menu and indicators exist for one local player only.
- `PlayerManager::UpdateViewports` `594640` gives each `kLocalPlayer` player a screen: 1 full screen, 2 halves (side by side `5`, `6` or stacked `7`, `8`, chosen by a flag), 3 or 4 quadrants. `OpenMenu` shrinks movies to a half when `numLocalPlayers` (`20D02D8`) is above 1.
- For network co-op the remote player must not be registered as a local player, or the view splits.

### Markers over the other player

| RVA | Name | Behaviour |
|---|---|---|
| `693280` | `MenuManager::SetObjectiveBeaconInstance(Instance*)` | campaign objective indicator follows that instance; its processing (`681E60`) tests for Survival Instinct vision, so it may show only then (**unverified**) |
| `699A60` | `MenuManager::SpawnWaypointAtLocation(int playerId, Vector3*, int unit, int intro, bool)` | campaign map waypoint beacon in the world; returns false while one is active or when `intro` (the target intro's unique id) is 0; spawns asynchronously |
| `64E690` | `MenuManager::DespawnWaypoint()` | remove it |
| `697EB0` | `MenuManager::ShowMultiplayerIndicator(MultiplayerIndicatorNodeData*)` | on-screen icon plus edge arrow for an instance, with a `player_name_mc` label |
| `656780` | `MenuManager::HideMultiplayerIndicator(int)` | remove it |
| `67BBA0` | `MenuManager::OpenMultiplayerPingTool(Player*, Instance*, Vector3*)` | world-placed ping movie; needs `NetPlayerInfo` and matching team |

`MultiplayerIndicatorNodeData` (size `0x18`): `type` `+0x0`, `targetInstance` `+0x4`, `markerData` `+0x8`, `camUpOnScreenOffset` `+0xC` (float), `lineOfSight` `+0x10`, `iconType` `+0x11`, `ownerInstance` `+0x14`. Types: 0 Object, 1 ObjectAlwaysOnScreen, 3 Objective, 4 CoopTrigger, 5 Player, 6 Teammate, 7 Enemy.

For type 5 the label is the user name from the target's `NetPlayerInfo`, empty without one. The call fails when menu type 50 is not loaded; multiplayer movies are likely absent in campaign levels (**unverified**).

How a mod would do it (**unverified**): draw the name and health bar itself, using the projection below, either with `UIDRAW_Text` or in the overlay. This depends on no multiplayer asset.

## World to screen

| RVA | Name and signature | Notes |
|---|---|---|
| `61D510` | `GameRender::TransformWorldToScreen(Vector3* out, Vector3* world, ScreenID screen, bool normalized)`, thiscall | uses that screen's camera and last projection. `normalized` gives 0..1, else 512 x 448. `out.z` is view depth. Returns false when w is 0 |
| `F17F0` | `GameRender::GetInst()` | creates on first use; pointer at `20CCDC0` |
| `6198F0` | `GameRender::FindTargetScreenPosition_NegHalfToHalf(Vector3* ret, bool* visible, ScreenID, Vector3* world, float radius)` | -0.5..0.5, clamped to the screen edge, with near plane and visibility test |
| `2070E0` | `cdc::CommonRenderDevice::WorldToScreenPos(Vector3* inout)`, thiscall on `s_pcInstance` | 0..1, z is w; returns zeros with no current scene |
| `184720` | `TRANS_RotTransPersVectorf(Vector3* in, Vector3* out, int normalized)` | needs `TRANS_SetTransformMatrixf` `184900` first |

| Structure | Offset | Field |
|---|---|---|
| `GameRender` (size `0x8F00`) | `0x10` | `Screen m_screens[9]`, each `0xFE0` |
| | `0x8EF0` | `m_currentScreen` |
| `Screen` | `0x450` | `Camera camera` |
| | `0x5F0` | `Matrix lastProjectionMatrix` |
| `Camera` | `0x0`, `0x40` | `transform`, `invTransform` |
| | `0x80`, `0xA0`, `0xA8` | position, fov, aspect |

`ScreenID`: 0 full screen, 1 to 4 quadrants, 5 and 6 halves side by side, 7 and 8 halves stacked, `0xFFFFFFFF` current. When calling from game logic rather than during rendering, pass `0`, not current.

Sequence: `TransformWorldToScreen(out, head, 0, true)`, then draw only if `out.z` exceeds the near plane and x, y are in 0..1. Vertical orientation of the result is **unverified**. An overlay should read the camera and projection on the main thread and cache them with the frame.

## Audio listener

The listener is a `cdc::Microphone` owned by a camera, one per screen. The engine does its own 3D panning from it.

| RVA | Name | What it does |
|---|---|---|
| `2DD280` | `cdc::SOUND_GetBestMicrophone()` | microphone of player 0's screen, falling back to screen 0. All voice panning uses it |
| `FE120` | `CameraManager::GetActiveMicrophone(uint screen)` | per screen lookup; manager pointer `ED5A10` |
| `2E0760` | `cdc::Microphone::Update(Vector3* camPos, Matrix* camMatrix)` | called from `CameraManager::Process` |
| `2DE240` | `cdc::Microphone::SetFollowInstance(Instance*)` | blend toward an instance |
| `2DDC30` | `cdc::SOUND_Update(float)` | per frame, from `UpdateLoop` |

| Offset | Field |
|---|---|
| `0x0` | pickup position (Vector3), blend factor at `+0x10` |
| `0x30` | directional position, same layout |
| `0x60` | inverse orientation matrix |
| `0xA0` | camera position |
| `0xB0` | `Instance* pFollowInstance` |

Pickup position is `camera + (followed - camera) * factor`. Each co-op machine needs no change as long as player index 0 stays the local player. A remote player inserted at index 0 would move the listener to that player's screen.

## Integrity, anti-debug, crash handling

No check that would block hooks was found:

- No Denuvo or SteamStub. `.shad` holds compiled shaders.
- Module enumeration (`K32EnumProcessModules`, `K32GetModuleInformation`) is used by `nx::NxCallstackImpl::Initialize` `8E38A0` for crash call stacks; the one `OpenProcess` caller is the crashpad handler launch.
- `IsDebuggerPresent` is used by the assert dialog and the C runtime only. No `CheckRemoteDebuggerPresent` import.
- `VirtualProtect` is called by C runtime concurrency code only. No code verifying the exe's own sections was found (not an exhaustive proof).
- `cdc::PCGameShell::FatalFileIntegrityError` `13C7D0` shows a localized integrity error and stops. It is reached virtually and its trigger was not traced; it matters for modified archives (see Open).

Crash handling does matter:

| RVA | Name | Behaviour |
|---|---|---|
| `8E81B0` | `nx::NxExceptionsImpl::Initialize` | crashpad setup, `SetUnhandledExceptionFilter`, invalid parameter and terminate handlers |
| `8E81E0` | `InitializeBackTrace` | starts crashpad with upload to a `backtrace.io` endpoint, attaching `Log.txt`, uploads enabled |
| `8E8910` | `ProcessException` | logs address and code, `SteamAPI_WriteMiniDump`, crashpad dump, else local minidump and `ReportFault`, then exit |
| `8E7E50` | `nx::GetCrashpadHandlerPath` | expects `crashpad_handler.exe` in the exe folder; this install has none |

A crash caused by a mod can be uploaded to Steam, and to the backtrace server where the handler exists. A mod should replace the filter after `8E81B0` has run (a `DllMain` call would be overwritten), or hook `8E8910` to write its own dump and skip the upload (**unverified**).

## Development flags and patches

### Command line

`MyWinMain` lowercases the command line and matches by substring.

| Flag | Effect |
|---|---|
| `-nolauncher` | sets `cdc::g_disableLauncher` `107CA9B` |
| `-benchmark` | benchmark mode, skips launcher, quits after; `-loop` and `-dxdiag` modify it |
| `-benchmarkini <file>` | benchmark with settings from an ini file |
| `-relaunchmce` | skips launcher, relaunches Media Center on exit |
| `-noepic` | disables the Epic layer (`nx::NxEpicImpl::ParseCommandLine` `8DDEA0`) |
| `-epicapp`, `-epicenv`, `-epicusername`, `-epicuserid`, `-epiclocale`, `-EpicPortal`, `-AUTH_LOGIN`, `-AUTH_PASSWORD`, `-AUTH_TYPE`, `-DevPort`, `-DevCredentials` | Epic login parameters |

The launcher is also skipped when the environment variable `SteamTenfoot` is `1`.

### Windowed

There is no flag. Set `Fullscreen` to `0` under `HKCU\Software\Crystal Dynamics\Tomb Raider\Graphics` (`ExclusiveFullscreen`, `FullscreenWidth`, `FullscreenHeight` sit beside it). The game rewrites these values on exit. The settings struct lives at `GameShell + 0x720` (`cdc::GameShell::s_gameShell` `107C890`): `fullscreen` `+0xD`, `exclusiveFullscreen` `+0xE`, `windowedPlacement` `+0x10`.

### Running unfocused

`GameWindow::Poll` `13DCF0` suspends (100 ms sleeps, sound paused) when the window is minimized, not foreground or the device is not ready, **except** while:

- the int at `GameShell + 0x69C` is non-zero (zero from the constructor, no other writer found),
- a network session is active (host, client, or a session state other than the two idle ones),
- a level is loading or the game waits for a network game,
- the front end is on a title screen state (ids 0 to 3, `0x3A`) or searching (`0x20`, `0x50`).

So a session built on the game's own network manager keeps running unfocused. A mod with its own networking can write `1` to `[107C890] + 0x69C`, which should skip both the sleep and the sound pause, minimized included, with no code patch (**unverified**). The patch at `13DE19` (`75 10` to `90 90`) removes only the foreground test.

### Two instances on one machine

- `cdc::GameAlreadyExists` `13C8D0` creates the mutex `TOMBRAIDER_MUTEX`. The name is the writable wide string `cdc::g_mutexName` at `B02180` itself (`wchar_t[17]`). When it exists, the new process activates the window of class `TOMBRAIDER_WINDOW` and exits. Call site in `MyWinMain`: `13D6C1`.
- To allow a second instance, hook `13C8D0` to return 0, change the name in place before the check, or close the first instance's mutex handle (all **unverified**).
- Both instances share the registry settings and save files. Whether Steam allows two processes of the app on one account is **unverified**.

## Booting into a level

`cdc::GameShell` (`s_gameShell` `107C890`) keeps developer launch fields. No command line parser that fills them was found.

| Offset | Field | Use found |
|---|---|---|
| `0x404`, `0x484` | `m_listenAddress`, `m_hostUserName` (128 bytes) | cleared by the constructor |
| `0x504` | `m_startUnitName` (128) | level to load |
| `0x584`, `0x604` | `m_worldName`, `m_levelNum` (128) | `ProcessArgs` builds the start unit from them |
| `0x684`, `0x685` | `m_bStartingServerFromCmdLine`, `m_bStartingClientFromCmdLine` | read by the net game flow; only ever written `false` |
| `0x686`, `0x687` | `m_hasWorldName`, `m_hasLevelNum` | gate the concatenation |
| `0x693` | `m_createDumps` | cleared by the constructor |

`MAIN_Init` `332EC0` calls `cdc::GameShell::ProcessArgs` `13E3B0`, which **overwrites** `m_startUnitName` from `m_worldName` (or world plus level). Then, if the name is empty and `g_doMainMenu` `E57678` is false, it takes the level of the runnable script, else `g_defaultStartUnitName` `E57E34`, through `cdc::GameShell::SetStartUnitName` `342EE0`. This block runs only when an input device exists.

How a mod would do it (**unverified**): before `MAIN_Init` runs, write the unit name to `m_worldName` and set whatever `g_doMainMenu` needs for the menu to be skipped. `MAIN_DoMainInit`, called inside `MAIN_Init` before the block, also writes `g_doMainMenu`, so the write has to come after it, for example in a hook on `342EE0` or `13E3B0` plus a late store.

## Open

| Question | Runtime test that settles it |
|---|---|
| Does the `faultrep` proxy load and survive startup? | Yes (**local**, 2026-12-14): `trcoop.log` written, `Present` hooked, DirectX 11 back buffer 2560x1440 format 28 |
| Does a suspended-process injector survive the Steam restart check? | Inject into `TombRaider.exe` started with and without `steam_appid.txt`; log the process id at first `13F1D0` call |
| Which thread calls `Present`? | Log `GetCurrentThreadId` in `Present` and compare with `107CBEC`, on this CPU and with affinity limited to 4 cores |
| Does `UIDRAW_Text` show in a campaign level? | Call it each frame from the `13F1D0` hook; screenshot |
| Are glyphs for Cyrillic and other scripts present in the engine font? | Print a mixed UTF-8 string with `UIDRAW_Text` |
| `Subtitle::Add` with subtitles disabled in options | Call it with the option on and off |
| Is `PushNotification` modal, does it pause the game? | Push type 1 during gameplay |
| Which menu types resolve in a campaign level? | Call `FindMenu` for types 17, 50, 51, 57, 84, 89, 100 and log null or not |
| What calls `FatalFileIntegrityError`, and does a modified archive trigger it? | Breakpoint `13C7D0`, start with one byte changed in a copied `.tiger` |
| How long does a plain `Subtitle::Add` string without markup stay on screen? | Add one during gameplay and time it |
| Does `GameShell + 0x69C = 1` keep the game running unfocused and minimized? | Set it, alt-tab and minimize, watch a counter in the `13F1D0` hook |
| Can a level be booted directly through `m_worldName`? | Write a known unit name in a `13E3B0` hook and see what loads |
| Does the objective beacon show without Survival Instinct? | Point `693280` at an enemy instance, watch with and without instinct |
| Do the multiplayer lobby and co-op clips still exist? | Set state `0x22` and `0x18` from the main menu |
| Projection orientation and depth sign | Project the local player's position each frame and draw a label at it |
| Can the pause menu open pause one peer only? | Open state `0x31` in a session and log whether `13F1D0` still advances the world |
| Does a second process start once the mutex check is hooked? | Run two copies with `-nolauncher -noepic` and windowed mode |
| Is the mod's exception filter kept? | Set it after first `13F1D0`, force a null write, check which handler runs |
