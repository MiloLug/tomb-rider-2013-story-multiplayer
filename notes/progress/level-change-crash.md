# Crash or hang at a level change

Status 2026-12-25: cause found and repaired. The fault is the game's own; `src/features/mesh_repair.cpp` repairs it in every build.

## Cause

A level file lists the pieces of data ("sections") it consists of, each with an id. `mountain_climb` lists the collision mesh `0x200007da` (80 bytes) twice. For most types the engine counts how often a section is used. For collision meshes it does not:

- Loading asks the type for memory once per mention. The engine keeps one address per id, so the other block is lost.
- Leaving the level frees the kept address once per mention (`0x293490`), so it is freed twice.

A block freed twice damages the heap, and the game fails later at some other place: a crash in the allocator, a crash in the code that next used that memory, or a hang. That is why the crash addresses differed.

It is the only doubled entry of the types without a count in all 13307 collections of the game's archives. The plain sections (type 0) share the code of the collision meshes (type 13); none of them is doubled, so they are left alone.

## Repair

Three slots in the function table of the collision mesh type (table `0x9762e8`) are swapped: start, release and cancel. They get the id of the section as their first argument. `core/mesh_users.h` counts by that id: a second mention gets the address that is there, and the memory goes with the last user. No id or level stands in the code.

Trap: the table of the plain sections (`0x975e0c`) holds the same functions. Swapped there, everything looks right and nothing is repaired. `dll_test` checks the type of the table.

## Runs

"Departures" are changes away from `mountain_climb`. The checker is a diagnostic build that records every block of the game's heap and reports one that is freed twice, or written past its end or after it was freed. It is not in the repo.

| Run | Build | Result |
|---|---|---|
| `20261225-032855` | checker, revision `478699b` | 12 departures, 12 double frees of 80 bytes |
| `20261225-033431` | checker, the mod's features, models, friend, preview and drawing off | 3 departures, 3 double frees |
| `20261225-104905` | checker, no repair, the story's own save before each change | 2 departures, 2 double frees. Lara died twice in `mountain_climb`: none, because the reload after a death keeps the level |
| `20261225-103223` | checker, slots of the plain sections swapped by mistake | 12 departures, 12 double frees |
| `20261225-103915` | checker, repair | 13 departures, one of them to `ww2sos_04`: none. After every arrival the same number of meshes is kept: 143 in `mountain_climb`, 78 in `ac_forest`, 57 in `ww2sos_04` |
| `20261225-105348` | repair, no checker | 12 departures to `ac_forest`: no fault |
| `20261225-110149` | repair, no checker | 12 departures, 6 to `ac_forest` and 6 to `ww2sos_04`: no fault |

At the earlier rate of 4 in 29 the last two would pass by chance in 3 of 100 cases. The checker is the stronger proof: it saw the double free on every departure without the repair and on none with it.

Earlier runs without the repair or the checker: 4 faults in 29 departures, 0 in 32 other level changes. The four are `20261225-020158` (mission objectives), `20261225-020737` (allocator), `20261225-012821` (hang) and `20261225-015548` (allocator; a build with diagnostic probes added, so it counts for less).

## Who can meet it

Every player who leaves `mountain_climb` in the story, with or without a friend: the double free sits in the engine's ordinary way of unloading a level. By the code that also holds for the game without the mod, which was not run. The runs left through the `level` command, one of them with the story's own save first; walking out through the story's own exit was not played.

## Not tested

A mesh whose load is given up half way: `mesh_users_test` covers the rule, but no run cancelled one (`cancelled 0` in all of them).
