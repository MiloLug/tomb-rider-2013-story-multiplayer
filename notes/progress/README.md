# Progress

Dated status of each project effort: what ran, what it showed, what is next. Setup and design: [dev-context](../dev-context/README.md). Claims marked **unverified** have not been observed.

| Effort | State (2026-12-15) | Details |
|---|---|---|
| In-game self-test (Release/Dev/Autotest modes) | `tests/ingame/run.ps1` passes end to end on this machine (exit 0, mutation gives exit 1); exit-1-after-step and stale-result paths not run | [in-game-selftest.md](in-game-selftest.md) |
| Shared kills of placed NPCs, protocol v4 | code and unit checks pass; in-game autotest passes on runtime-born animals (listener, kill credit, no echo); no placed NPC seen yet, two-player test not run | [shared-kills.md](shared-kills.md) |
| Remote models and animation, protocol v3 | nine checks pass; 0124 local F11 and two-player models/animation/reconnect confirmed; connected reload and larger parties pending | [remote-models-animation.md](remote-models-animation.md) |
| First-camp capture fix (2026-12-15) | corrected area offset; user confirmed two-player coordinates and alive/dead indicators | [capture-first-camp-fix.md](capture-first-camp-fix.md) |
| Player snapshots and radar, protocol v2 | two-player telemetry confirmed by user; four-player live test pending | [player-snapshots.md](player-snapshots.md) |
| Multi-peer transport | up to three independent peers; four-endpoint simulation passes; two-player Steam test confirmed, larger parties pending | [multi-peer.md](multi-peer.md) |
| Research: modding the game | snapshot written; static analysis, nothing run in the game except where marked **local** | [tr2013-modding-knowledge](../tr2013-modding-knowledge/README.md) |
| Research: connecting players without a static IP | snapshot written; code examples not compiled | [p2p-knowledge](../p2p-knowledge/README.md) |
| Connectivity test mod (`src/`) | original milestone; two-player connection and shot indicator subsequently confirmed | [connectivity-test.md](connectivity-test.md) |

## Next

1. Extend the passed local F11 and two-player tests to connected checkpoint reload, longer sessions and three/four players. Preserve logs on any crash before restarting.
2. Run the in-game experiments of [shared-kills.md](shared-kills.md) (listener detection, id coverage, replay with F4) before the two-player kill test.
3. Continue with authoritative world state and durable co-op checkpoints: [implementation gates](multi-peer.md#next-implementation-gates-for-seamless-story-co-op).
