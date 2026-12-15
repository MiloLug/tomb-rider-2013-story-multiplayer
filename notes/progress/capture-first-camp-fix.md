# First-camp capture fix — 2026-12-15

## Report and root cause

Both players reached the first camp on new games and connected using v2, but the details panel always said `menu/loading or state unavailable`. The local log showed a valid executable, direct Steam connection and only empty snapshots.

The reader used `GameTracker+0x24` for the area string, following an incorrect row in `world-and-saves.md`. `types.md` already listed the correct offset, `+0x109`. On the installed EXE, `RequestLevelChangeByName` contains `81 C7 09 01 00 00` (`add edi, 0x109`) at RVA `0x33FAB0` before copying the level name. A read-only probe of the running game found an empty string at `+0x24` and `ac_forest` at `+0x109`; the remaining required fields were valid. `Valid(snapshot)` correctly rejected the empty name, causing the user-visible failure.

The old unit-test fixture repeated the same wrong offset and therefore did not catch the bug. Previous fake-memory tests must not be interpreted as runtime validation.

## Changes

- Corrected the area read to `+0x109` and corrected the research table.
- The executable compatibility check now verifies the area-writing instruction and its immediate against the capture offset, in addition to the existing build/shot signature. `dll_test` checks that changing this immediate is rejected.
- Accept `levelDone` 0 or 5, matching `StatePlayGame::Process` (verified in the installed EXE at RVA `0x33C9D8`). Other transitions are still rejected, and an in-progress state change invalidates the sample.
- Added `CaptureInfo` with a failure stage, failed read address and main/transition/mode values. `capture:` log entries report changes; the local details panel now includes the failure stage rather than only a generic unavailable message. Optional checkpoint read failure does not invalidate a valid positional sample.
- Added `capture_probe.exe`, a developer-only, read-only tool using the same `Capture` implementation as the DLL. It validates the executable and reads a running TombRaider process without injecting, calling game functions or modifying memory/files. It is built but not part of the automatic suite and is not included in the player ZIP.
- Added a regression fixture with the old field empty and `ac_forest` at the corrected offset, explicit area-failure diagnostics, 0/5 running-state coverage and rejection of transitions 1–4. A nonempty obsolete field cannot act as a fallback for an empty correct field.

No wire layout changes: protocol remains v2. Both players need the corrected build for both sides to capture valid local state. No campaign save changes, restart of the campaign or new game is required.

## Validation

All six automatic checks passed on the installed EXE: link, peers, capture, overlay, DLL and compatibility-shim loading. No compiler warnings.

The user loaded the first-camp save and left Lara standing outside the camp menu. The newly compiled `capture_probe.exe` successfully ran against that live process:

```text
capture_probe: ok read-failure 0x00000000 main 1 levelDone 0 mode 0
area ac_forest instance 177 flags 9 XYZ 3014.984 608.796 730.464 yaw -0.793 checkpoint 2:91
```

This verifies the production reader against live gameplay at the first camp, not merely a synthetic fixture. At the time of this probe the corrected DLL had not yet been loaded. Follow-up on 2026-12-15: the user confirmed both games show partner coordinates and alive/dead state after updating. Work continued with [remote models and animation](remote-models-animation.md).

To run the developer check while the game is loaded:

```powershell
& ./local-tmp/out/capture_probe.exe
```

Process enumeration/read permission must include the actual game process; a sandbox can hide it even when the game is running. Exit code 0 means a valid snapshot, 1 means capture unavailable with diagnostics, and 2 means process/build/access failure.
