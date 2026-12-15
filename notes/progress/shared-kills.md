# Shared kills of placed enemies and animals — 2026-12-15

Goal: a kill of a level-placed enemy or animal by any player kills the same one on every connected machine. Each machine runs its own game, so each player keeps their own kill credit, their own carcass and their own loot roll.

State: code written, build checks pass (all variants). The in-game autotest ran the replay path on runtime-born animals only (see the last section). **Never seen in the game**: a placed NPC, the send/receive path, loot, enemy XP, two players. Other game-side claims are static analysis (**analysis**) or unverified.

## What exists

| File | Role |
|---|---|
| `src/killlog.h/.cpp` | Pure logic, no Windows calls. Record `{id, area}`, wire encode/decode, bounded session set (`KillLog`), fan-out, resend and sender filter (`KillNet`). |
| `src/kills.h/.cpp` | Game side: listener, local queue, mailbox to the engine thread, update callback, replay, `Matches`. Dev builds also have `NearestNpc`. |
| `src/steam.cpp` | `SendKill` (reliable) / `ReadKill` on channel 9. |
| `src/mod.cpp` | Receive loop, drain/publish each tick, Dev key F4, panel line. |
| `src/link.h` | `kProtocol` 3 → 4. |
| `tests/killlog_test.cpp`, `tests/dll_test.cpp` | Logic checks; entry-point and listener-table checks against the installed exe. |

## Design in short

- **Identity.** `Instance+0x44` (`introUniqueID`) below `0x40000000` comes from level data and is stable across machines (**analysis**). Runtime births use a local counter; those kills are counted (`not shared` on the panel) and not sent. Records are keyed by id and area hash (FNV-1a of the base-area name), so a repeated id in another area is a separate kill. Whether placed ids are unique across streamed units is unverified.
- **Detection.** A fake `PlayerActionListener` (game vtable copied, slot 8 replaced) is registered from the first engine update. The game calls slot 8 from `NotifyDeath` for every death blamed on a local `Player` (**analysis**). The listener keeps NPCs that are not players, queues the id, and calls no engine function.
- **Replay.** The engine update callback applies at most 8 pending records per frame to records whose area equals the current one: `Instance::Find`, skip corpses and anything that is not a live NPC, then `SetDamageData` with a `DamageData` that blames the local Lara (type `InstantKill`, armor ignored, invincibility ignored) and `AdjustHealth(-hp, true)`. The game then runs `NotifyDeath` and `RecordKill` itself. `ApplyDamage` is not used: its invincibility, timer, armor and callback gates can veto the damage. While a replay runs, the listener ignores deaths so they are not sent back.
- **Session memory.** Up to 1024 records. A new link receives the whole set (chunks of 64). The set is kept until the game closes; a restarted game gets it back from any peer still running. When the player goes from loading to playing, or from dead to alive, remote records are reopened so enemies that came back are killed again. The killer's own machine never re-kills (local records stay applied).
- **Wire.** Channel `kChannel + 2` = 9, reliable. Message: magic `TRCK`, protocol, count, reserved, then `count` records of `{id, area}`; `8 + 8 * count` bytes, count 1..64. The whole message is dropped on any invalid field. Only a connected link's peer may send. `Packet` (184 bytes) is unchanged; `kProtocol` is 4, so builds before this one show "friend runs another mod version".

## Checks run (2026-12-15, this machine)

- `pwsh tools/build.ps1 -Test` in Release, Dev and Autotest: every check passes, including `killlog_test`, `dll_test` (the installed exe's entry points, the `PlayerActionListener` table and the new functions) and `load_test`.
- `killlog_test` mutation runs (each made the test fail): dedup dropped; bound broken; area ignored in `Pending`; local records pending; reserved, size, id-limit and area checks of decode removed; sender filter removed; one link skipped in the fan-out; reconnect resend removed; clear without waiting; `Reopen` also reopening local records; chunk size raised; `Pending` skip ignored.
- `dll_test` mutation runs (each made it fail): a signature row removed (`Find`, `AdjustHealth`, the update-callback registration), the listener-table check removed, a wrong expected table entry. The test also flips one byte at each of the entry points (seven in Dev builds, six in Release) and the four table entries in the loaded exe and expects `kills::Matches` to reject.
- The compiled listener ends in `ret 16` (callee pops its four arguments, as the game's default handlers do).

## Not run: in-game experiments (do these first, Dev build)

0. **Reload and XP.** Kill an enemy, note `Player+0x2360`, reload the checkpoint, compare. XP rolled back: keep "full kill again" for a reopened record. XP kept: switch a re-apply to silent removal (`Instance::EnableRemove`).
1. **Listener detection.** Dev log line `kills: death id … flags … damage type … area …` per death. Try gun, bow, melee, stealth takedown, finisher, fire, explosion, fall; note which never reach the listener (those are not shared). If it never fires or the game crashes on registration, replan with a pool-walk fallback.
2. **Id coverage.** Count placed (< `0x40000000`) against runtime-born kills in a full combat encounter with wave spawners and in a hunting area; check placed animals carry the NPC flag `0x800`; look for repeated id and area pairs. If most kills are runtime-born, animals lack the flag, or ids collide: stop and go back to the user before relying on this.
3. **Replay (F4, Dev).** Press near a placed enemy: it should die with a normal animation, XP and kill stats rise, the carcass is lootable, scripted encounters register the death. Try `DamageType` 21, 27 (`Melee`), 14 (`Bullet`); keep the one with correct XP. If nothing happens, check `TryToFindBlamePlayer` with the blame handle variants, the flag bit order and `HasAuthority`.
4. **Bosses and invincible or armored NPCs.** If health stays above 0 after the replay the log shows `survived 3 replays` with the flags and health state; leave it as a logged exception.
5. **Side effects.** Nearby enemies alerting to the receiver's Lara, wave spawner counters, scripts or cutscenes started early, stealth state, 20 replays in a row without a crash.
6. **Two players.** Both at the first camp: A kills, B's enemy dies with XP and loot; B kills, A's; a third joins late; checkpoint reload on one side; disconnect and reconnect.

Key F4 is used by the Dev loopback; confirm in a Dev run that the game does not bind it, otherwise change it.

## Open risks (**unverified**)

- A replayed death runs the receiver's death scripts at once, so a scripted encounter or cutscene may start or break for a player who is elsewhere in the level. Bosses and scripted enemies are included on purpose.
- Nearby enemies may react to the receiver's Lara after a replayed kill.
- The `DamageData` flag bit order is taken from the declared field order and matches the one bit test seen in the game code (`damageCanNotKill`, bit 5 of the flag word).
- `RecordKill` with the Lara instance as attacker counts the kill as a melee kill and updates persistent profile stats.
- The update callback and the Steam tick are on one thread in earlier logs, which is not guaranteed; a lock guards the queue and mailbox either way.

## Not done

- Hunting-zone critters and spawner-born NPCs (runtime ids). Each player's random prey stays separate.
- Forwarding: a player not directly linked to the killer misses the kill. A late joiner linked to any player with the set receives it.
- Region hunting budgets: "hunted out" differs per machine.
- Kills not caused by a player (environment, NPC against NPC) and kill types the listener misses (experiment 1).
- An in-game autotest of a placed NPC (no loaded save has one) and of the network path (needs a peer).
- `Read<T>/Get<T>` is copied into `kills.cpp` (five copies in the code base).

## Review round 1 (reviewer, 2026-12-15)

Fixed: a kill message arriving before the link reads `connected` was dropped (now accepted from a peer whose link is calling, connected or lost; test `EarlyMessage`); the 60 s clear is gone (the set lives for the session); a missing health component now retries instead of failing for good; the "replayed here" count counts real replays only; the replay skips paused frames; F4 wording.
Left: after a reopen, records whose instance is gone stay pending and are looked up each frame (time cost only, at most 64 `Find` calls per frame in that area).

## In-game autotest (2026-12-15, this machine)

`pwsh tests/ingame/run.ps1 -Slot 2` (Autotest build; `-Slot N` picks the save, default the least complete one) runs the kill steps after the model steps. Single machine, so a remote record is injected into `KillNet`'s log like the Dev F4 key does; the death path is the real engine path. Steps: `kills-listener`, `kills-replay` (health before and after, flags), `kills-listener-fired` (the engine called the listener for the replayed victim), `kills-credit` (the local Lara's kill counter rose by 1, so `RecordKill` ran with her as the killer), `kills-no-echo` (the replay was not queued for sending), `kills-local-filter` (the same death without the echo guard: a placed NPC is queued, a runtime-born one is only counted), `kills-burst` (up to 10 more replays). Logic is covered by `tests/selftest_test.cpp` with mutations; `RESULT SKIP no NPC loaded` when the level has none.

Results, build 20261215-1404, save slot 2 (4.2%, area `ac_forest`):

- Exit 0, all steps pass. The listener registered without a crash on the first engine update (same thread as `mod::Tick`, thread id equal in the log).
- Replay of runtime-born animals (health 2375 and 10): health goes to 0 in the same frame, the engine reports the death to the listener (`calls 0 -> 1`, victim equal to the replayed id), the Lara kill counter rises by 1 (1 -> 2). `kills-no-echo` (build after the review) requires both the queue and the runtime-born counter to stay unchanged during the replay, and `kills-local-filter` shows the counter rising when the guard is off; the earlier run in this section predates the stricter check. 7 replays in a row without a crash.
- Mutation in the game: with attacker and blame handles set to 0 the replay still kills but the engine never calls the listener (`FAIL kills-listener-fired`), so the local Lara as blame is required.
- XP did not change (1325 -> 1325): these NPCs carry no award list or the award is given elsewhere; **XP for enemies is not yet observed**.
- Experiment 2 (id coverage), these saves only: all 8 NPCs in `ac_forest` at 4.2% have ids >= `0x40000000` (runtime-born, none placed). Slot 1 (40.7%, `vc_well_outsource`) has no NPC loaded. So **no placed NPC was ever seen in the game**: the sharing of placed ids, id uniqueness across streamed units, loot of a replayed carcass, boss and armor behaviour (experiments 2 to 5 for placed enemies) remain unrun. Needs a save near enemies (combat encounter) or a hunting camp.
- Not observed: carcass flag `0x4000` after the replay (the census shows 0 corpses a moment later), loot.

## Review round 2 (autotest)

Fixed: `kills-no-echo` also watches the runtime-born counter (for a runtime-born victim the queue cannot move either way); `run.ps1` restores the previous DLL (else the Release build) and deletes the slot file, so the Autotest DLL no longer stays installed; runtime-born ids are filtered out of every outgoing message (one would have made a receiver drop the whole chunk); the burst ignores a retry of an earlier survivor; F4 skips ids it already replayed; the stats and XP reads and the `0x1d88f0` signature exist only in Dev and Autotest builds.
Left: `NearestNpc` cannot see health, so a body that keeps the NPC flag after death could be picked again (the self-test and F4 keep skip lists); when the corpse flag appears is not observed.
