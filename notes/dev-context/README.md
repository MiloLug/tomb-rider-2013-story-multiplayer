# Development context

What a developer or agent needs to continue this project on a fresh Windows machine with nothing installed. Read in this order:

1. [CLAUDE.md](../../CLAUDE.md): layout and project rules.
2. [progress](../progress/README.md): what has run, what is next.
3. This file: machine setup, build, checks, running the mod in the game.
4. [architecture.md](architecture.md): how the mod attaches to the game and why.
5. [cutscene-oddities.md](cutscene-oddities.md): what looked wrong in cutscene tests, with causes and who sees it, not yet repaired.
6. [tr2013-modding-knowledge](../tr2013-modding-knowledge/README.md) (start at `coop-map.md`) and [p2p-knowledge](../p2p-knowledge/README.md): research on the game and on connecting players.

Player install and keys: [src/README.md](../../src/README.md).

Current prototype: [shared enemies, scenes and story items, protocol v14](../progress/shared-world.md) on top of [remote models and skeletal animation](../progress/remote-models-animation.md). Build tests include model pose policy and animation codec/reassembly/capture. The read-only probe checks both state and skeleton matrices. Build 20261215-0124 passed local F11 and two-player model/animation/reconnect tests; connected checkpoint reload and larger parties remain to be tested.

## What travels with the repo

Code (`src/`, `tests/`, `tools/`) and notes. `local-tmp/` is gitignored and belongs to one machine: the build expects the compiler in `local-tmp/tools/zig/` and writes to `local-tmp/out/` (the DLL per mode in `local-tmp/out/<mode>/`); nothing else in it is needed or carried over. The names, layouts and RVAs in [tr2013-modding-knowledge](../tr2013-modding-knowledge/README.md) (`types.md`, `addresses.csv`) are the reference; paths in its `local` claims are those of the original machine.

## Machine

| Need | Tested with | Why |
|---|---|---|
| Windows x64 | Windows 11 Pro build 26300; other versions untested | the game; `load_test` needs the Windows compatibility shim engine |
| Steam and Tomb Raider (2013), Steam copy (appid 203160) | buildid 9573671 | the mod drives the game's own `steam_api.dll`; the exe check and the RVAs in the notes fit this build |
| GPU with Direct3D 11 | | the panel draws only under DirectX 11; `overlay_test` creates a hardware Direct3D 11 device |
| PowerShell 7 (`pwsh`) | 7.6.11 | `tools/build.ps1` |
| Zig, portable | 0.17.1 | C++ compiler for 32-bit Windows; carries the Windows and Direct3D headers |
| Python 3, standard library only | 3.14.10 | `check-addresses.py` |
| Git | | the repo |

PowerShell 7, Python and Git are system installs; Windows ships only Windows PowerShell 5.1, under which `build.ps1` is untested. The package ids below were checked with `winget show`; the installs were not run here:

```powershell
winget install --id Microsoft.PowerShell --exact
winget install --id Python.Python.3.14 --exact
winget install --id Git.Git --exact
```

Compilers and libraries for the build go into `local-tmp/`, not onto the system. The two-player test also needs a Steam friend with their own Steam copy on another machine.

### Game

1. Install Tomb Raider from Steam. Game folder: Steam, right-click Tomb Raider, Manage, Browse local files.
2. Check the build from the repo root; build 9573671 prints `4765/4765 rows match`:

   ```powershell
   python notes/tr2013-modding-knowledge/tools/check-addresses.py '<game folder>\TombRaider.exe'
   ```

   The exe's SHA-256 is in [local-install.md](../tr2013-modding-knowledge/local-install.md). On another build the mod still loads, links and draws, but shot detection is off and the RVAs in the notes need re-checking.
3. Before running experimental builds, back up `<Steam folder>\userdata\<account id>\203160\`: `remote\save1.dat`, `remote\profile.dat`, `remote\lastcamp.dat`, `remotecache.vdf`. Steam Cloud syncs these files; turn Steam Cloud off for the game before restoring a backup.

### Zig

From the repo root:

```powershell
$zip = "$env:TEMP\zig-0.17.1.zip"
Invoke-WebRequest https://ziglang.org/download/0.17.1/zig-x86_64-windows-0.17.1.zip -OutFile $zip
(Get-FileHash $zip).Hash   # B03F477A1943673E02ACA0F570E8030DFFD536CE1F45CBC4D3326EC31159562E
New-Item -ItemType Directory -Force local-tmp\tools | Out-Null
Expand-Archive $zip local-tmp\tools
Rename-Item local-tmp\tools\zig-x86_64-windows-0.17.1 zig
& .\local-tmp\tools\zig\zig.exe version   # 0.17.1
```

The hash is the one `https://ziglang.org/download/index.json` lists. The download line is untested; the rest ran on a copy of that zip. `Expand-Archive` takes about a minute. A bare `tar` in a shell that has Git's tools on `PATH` is GNU tar, which cannot read the zip.

Optional reference: Steamworks SDK 1.42 headers (`steam_api_flat.h`, `isteamfriends.h`, `isteamnetworking.h`) give the signatures `src/platform/steam.cpp` declares by hand; the build does not need them. The copy used came from GitHub `rlabrecque/SteamworksSDK` at commit `a13c63e0fc`.

## Build and checks

```powershell
pwsh tools/build.ps1 [-Mode Release|Dev|Autotest] -Test -Game '<game folder>\TombRaider.exe'
```

Modes (each a superset of the previous): `Release` (default) is what players get; `Dev` adds the F10 models and F11 preview keys; `Autotest` adds the self-test that runs by itself once per game start and writes `trcoop-selftest.txt`. Play with the Release or Dev DLL, not Autotest.

`-Game` defaults to the game path of the original development machine; pass it on any other. Without `-Test` the script only builds. Output: `local-tmp\out\<mode>\faultrep.dll` and `load_test.exe`, the other check programs in `local-tmp\out\`. The last line is `built <path>\faultrep.dll (<mode>, <build id>)`; the build id (`yyyyMMdd-HHmm`) shows on the panel's last line as `trcoop v<protocol> <build id>`. The first run with an empty Zig cache took about 30 s.

| Check | Proves | Needs |
|---|---|---|
| `link_test` | packet protocol and connection states, with two links joined by in-memory queues; the shot detector | nothing |
| `peers_test` | four endpoints and six pairwise links, capacity, disconnect/recovery, invitation isolation, malformed packets and request queue | nothing |
| `capture_test` | guarded snapshot reads against fake game memory, teardown and read failures; does not prove live offsets | nothing |
| `model_state_test`, `animation_test` | model pose policy; animation codec, reassembly and capture | nothing |
| `world_test`, `scene_test` | enemy, item and event rules, among them random fights in which the deciding game keeps changing and every hit has to count once; when a scene starts, who acts, the wall, the forced start, borrowed level pieces, lent looks of actors | nothing |
| `scene_fit_test` | which joints of an actor are off, and putting them back on the places of its own model | nothing |
| `soak_test` | 2000 random sessions with two and four players, loss, reordering, disconnects and reloads (about 17 s); `soak_test.exe <n>` repeats one, `soak_test.exe <first> <last>` a range | nothing |
| `selftest_test` | the in-game self-test's step logic against a simulated game: pass, no draw, no pose, orphaned actor, stalled draw, occupied slot, capture wait | nothing |
| `script_test` | the language of the in-game test scripts: wrong scripts are refused with their line, order, waiting, comparing, repeating | nothing |
| `capture_probe` (built, not run by `-Test`) | the production reader, read-only, against a running game | the game running in a level |
| `overlay_test` | the panel lands on real Direct3D 11 swap chains in RGBA8, BGRA8 and R10G10B10A2, read back by pixel | a hardware Direct3D 11 device |
| `dll_test <dll> <exe>` | the DLL has every export of the system `faultrep.dll` and a forwarded call returns what the real one returns; the exe check accepts the game exe and rejects it with one byte changed | the exe of build 9573671 at `-Game` |
| `load_test` | under the compatibility shim the game gets (forced with `__COMPAT_LAYER=256Color`), a program importing `faultrep.dll` loads the copy from its own folder | Windows applying the `AcGenral` shim |

A wrong `-Game` path prints `cannot map the game exe` and `dll_test: FAILED`, and the script stops with `dll_test failed`. `dll_test` loads the DLL outside the game, which leaves a `local-tmp\out\trcoop.log` reading `load: no SteamAPI_RunCallbacks import, mod idle`; that line is expected there.

## Running in the game

1. Close the game: Windows locks a loaded DLL.
2. Copy `local-tmp\out\<mode>\faultrep.dll` into the game folder. A `faultrep.dll` already there belongs to another mod: do not overwrite it.
3. Start the game from Steam. The panel shows top left from the main menu on.
4. Read `<game folder>\trcoop.log`, rewritten at each game start.

Remove: delete `faultrep.dll` and `trcoop.log` from the game folder.

### Automatic run

```powershell
pwsh tests/ingame/run.ps1 [-Slot N] [-Set basic|moves|scene] [-Level NAME -Scene N] [-Seed N] [-Foreground]
pwsh tests/ingame/run.ps1 [-Slot N | -CopySlot1] -Script tests/ingame/scripts/NAME.txt
```

Builds the Autotest DLL, ends a running `TombRaider.exe` (unsaved progress is lost), deletes the old log and result, installs the DLL and puts the previous one back at the end, starts the game through `steam://rungameid/203160`, sends Enter to the launcher window and waits for `trcoop-selftest.txt` (default timeout 420 s; run it in the background and poll). From the main menu the DLL does the rest: it calls the menu's own select handler for Continue, then for the least complete save in the save list (lowest `percentComplete`), or for `-Slot N` (the DLL reads `trcoop-selftest-options.txt` next to itself), which also sets that save as the profile's current slot. After the model steps it runs the shared-world steps against a simulated friend ([steps](../progress/in-game-selftest.md)). They create enemies, start a scene and give an item in the loaded save. The game stays behind the other windows and silent; with `-Foreground` keys are sent only while its window is in front, otherwise the run aborts. It copies the log (Steam ids redacted), the result and new crash dumps to `local-tmp\runs\<time>\`, ends the game it started. It copies the Steam save files to `local-tmp\backups\runs\<time>\` first. It keeps slot 1 as it was and sets slot 2 to a fixed start, when copies of them are in `local-tmp\backups\` ([saves](../progress/in-game-selftest.md)). An Autotest DLL left in the game folder would run the test, and press Continue, on every game start.

| Exit | Meaning |
|---|---|
| 0 | `RESULT PASS` |
| 1 | `RESULT FAIL`, or the game vanished after a step was logged |
| 2 | timeout, `RESULT SKIP` (for example slot 0 occupied, no save), foreground lost, game vanished before the test started, stale result from another build |

A pass shows the local preview lifecycle ran without a crash, the puppet was drawn and every created actor was removed, and the shared-world steps worked against a simulated friend; it does not show the model looks right. An agent can read the log and the result file; the pictures in `shots/` of the run folder show what was on screen. To list the DLLs the running game loaded:

```powershell
(Get-Process TombRaider).Modules | Select-Object ModuleName, FileName
```

Log of a healthy start, ids replaced:

```
load: tick hooked
tick: first, thread <id>
steam: ready, app 203160, self <SteamID64>, <n> friends
game: known build, shot detection on
game: renderer DirectX 11
present: first frame, thread <id>
present: back buffer 2560x1440 format 28 samples 1
```

| Log | Meaning |
|---|---|
| no `trcoop.log` | the DLL did not load, or could not write to the game folder |
| `load: no SteamAPI_RunCallbacks import, mod idle` | the host process is not the game |
| `game: unknown build, shot detection off` | the exe is not build 9573671 |
| `game: renderer DirectX 9` | no panel: it draws under DirectX 11 only |
| `present: back buffer ... (unsupported, panel not drawn)` | multisampled or other back buffer format |
| `steam: missing export ...`, `steam: missing interface ...` | the game's `steam_api.dll` differs from the one the code was written against |
| `link: steam route direct`, `link: steam route relay` | how Steam carries the session |
| `keys: ...`, `link: <state>` | key presses and connection state changes |
