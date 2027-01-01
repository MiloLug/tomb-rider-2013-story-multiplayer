# Progress

Dated status of each project effort: what ran, what it showed, what is next. Setup and design: [dev-context](../dev-context/README.md). Claims marked **unverified** have not been observed.

| Effort | State (2026-12-15 unless dated) | Details |
|---|---|---|
| In-game self-test (Release/Dev/Autotest modes) | `tests/ingame/run.ps1` passes end to end on this machine (exit 0, mutation gives exit 1); exit-1-after-step and stale-result paths not run | [in-game-selftest.md](in-game-selftest.md) |
| Shared enemies, scenes, story items, costumes, weapons and hair, protocol v16 (2026-12-26) | in-game self-test passes on one computer with a simulated friend; no two-player test yet | [shared-world.md](shared-world.md) |
| Every scene in the state of the story, protocol v17 (2026-12-29) | 133 scenes played twice; for the friend 105 the same, 1 with a fault, 6 not replayed since a repair, 21 not judged | [cutscene-story-tests.md](cutscene-story-tests.md) |
| Scenes start only together, protocol v18 (2026-12-31) | coded; unit checks and the first game runs with a simulated friend pass; review and two-player test open | [story-gate.md](story-gate.md) |
| Crash or hang at a level change (2026-12-25) | a double free of the game when `mountain_climb` is left; repaired by the mod | [level-change-crash.md](level-change-crash.md) |
| Crash while a cutscene is drawn (2026-12-28) | a flaw of the game: a material of the scene outlives its shader library when the level goes; repaired | [scene-library-crash.md](scene-library-crash.md) |
| Shared kills by placed id, protocol v4 | replaced by the row above | [shared-kills.md](shared-kills.md) |
| Remote models and animation, protocol v3 | nine checks pass; 0124 local F11 and two-player models/animation/reconnect confirmed; connected reload and larger parties pending | [remote-models-animation.md](remote-models-animation.md) |
| First-camp capture fix (2026-12-15) | corrected area offset; user confirmed two-player coordinates and alive/dead indicators | [capture-first-camp-fix.md](capture-first-camp-fix.md) |
| Player snapshots and radar, protocol v2 | two-player telemetry confirmed by user; four-player live test pending | [player-snapshots.md](player-snapshots.md) |
| Multi-peer transport | up to three independent peers; four-endpoint simulation passes; two-player Steam test confirmed, larger parties pending | [multi-peer.md](multi-peer.md) |
| Research: modding the game | snapshot written; static analysis, nothing run in the game except where marked **local** | [tr2013-modding-knowledge](../tr2013-modding-knowledge/README.md) |
| Research: connecting players without a static IP | snapshot written; code examples not compiled | [p2p-knowledge](../p2p-knowledge/README.md) |
| Connectivity test mod (`src/`) | original milestone; two-player connection and shot indicator subsequently confirmed | [connectivity-test.md](connectivity-test.md) |

## Next

What is left on shared scenes, in order, beginning with "scenes start only together": [open-work.md](open-work.md).

1. Extend the passed local F11 and two-player tests to connected checkpoint reload, longer sessions and three/four players. Preserve logs on any crash before restarting.
2. Run the [two-player test list](shared-world.md#two-player-test-list) for enemies, scenes and items.
3. Continue with authoritative world state and durable co-op checkpoints: [implementation gates](multi-peer.md#next-implementation-gates-for-seamless-story-co-op).
