# In-game self-test (Autotest build mode)

2026-12-15. `pwsh tests/ingame/run.ps1` starts the game and tests the local F11 preview lifecycle without a person. Usage and exit codes: [dev-context](../dev-context/README.md#automatic-run).

## What it does

- Build modes (`tools/build.ps1 -Mode`): Release (players, no F10/F11), Dev (adds F10 models and F11 preview keys), Autotest (adds `src/selftest.cpp`, runs once per game start, writes `trcoop-selftest.txt`).
- Runner: builds Autotest, ends a running `TombRaider.exe`, installs the DLL, starts the game through `steam://rungameid/203160`, presses Enter on the launcher with `SendInput` (scancode, only while the game window is foreground).
- DLL: at the main menu it calls the menu's select handler (`UiMenuStateMainMenu::OnUiSelect`, vtable slot 1) with Continue, then the save list's handler (`UiMenuStateSelectSaveSlot::OnUiSelect`) with the entry of the least complete save (`SAVE_GetProgressDataForSlot(slot).m_percentComplete`; list index = slot - 1 + last-camp entries). Layouts and RVAs fit Steam build 9573671; an unexpected vtable or handler gives `RESULT SKIP`.
- Steps (pure logic in `src/selftest_steps.h`, covered by `tests/selftest_test.cpp`): preview on (visible 1, animated 1 and the draw counter in `ApplyBones` advancing), hold 4 s with the draw counter advancing, models off, models on, preview off, spawned == removed.
- After the model steps it runs the shared-kills steps (listener registered, replay of a kill on a loaded NPC, kill credit, no echo, burst); results and what they leave open: [shared-kills.md](shared-kills.md). `run.ps1 -Slot N` continues from save slot N instead of the least complete one.
- A pass shows the lifecycle runs without a crash, the puppet is drawn and every created actor is removed. It does not show the model looks right.

## Findings (spike, this machine)

- The launcher ("Играть" window) is part of `TombRaider.exe`; the DLL ticks only after Enter there. This was why an earlier launch never reached `tick: first`.
- Menu keys are unreliable: a held-input block (0.3 s after a selection change) drops presses, the menu wraps, and it starts on an unknown item. The runner therefore sends no menu keys.
- A lone Alt tap (first focus helper) opens the launcher's system menu; the helper now taps F24.
- Continue opens a save list when saves exist ("From last camp", slot 1 at 40%, slot 2 at 4%). The DLL picked slot 2 (4.2%).
- The game parks its window off-screen (32767,32767) after losing focus to another window; the runner then aborts at the foreground check.

## Runs

| Run | Result |
|---|---|
| `run.ps1`, build 20261215-1235 | exit 0: all six steps pass, draw counter +280 over 4000 ms, spawned 2 removed 2; about 40 s from launch |
| `kExpectedAnimated` mutated to 2, build 20261215-1236 | exit 1, `FAIL preview-on` after the 20 s limit |
| game gone before the test started (earlier build, 12:33) | exit 2, result stayed `RUNNING` |

## Not verified

- Exit 1 when the game vanishes after a step was logged (the code path exists, not run).
- A stale result from another build id (the pre-run delete and the `RUNNING` marker were not tested against a planted file).
- Foreground abort inside `run.ps1` (the guard fired in manual probes).
- Steam Cloud behaviour: saves are backed up, not swapped or restored, so the question did not arise. Loading a save sets the profile's current slot, which can change what Continue loads afterwards.
- Checkpoint reload while connected is out of scope (see [README](README.md)).
