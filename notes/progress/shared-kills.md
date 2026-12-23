# Shared kills of placed enemies (replaced)

Protocol 4 shared kills by level-placed id. A live session on 2026-12-15 showed that every NPC gets its id from a local counter, so nothing was ever sent. Protocol 5 replaced it on 2026-12-23: [shared-world.md](shared-world.md). The old code and its full notes are in git at `53e7b6f`.

Findings that still hold (build 20261215-1404, save slot 2, one machine):

- A death through `SetDamageData` and `AdjustHealth(-hp)` with the local Lara as attacker and blame raises her kill counter by 1. With both handles 0 the NPC dies without kill credit.
- `ApplyDamage` was not used, because its invincibility, timer, armor and callback checks can veto the damage (static analysis).
