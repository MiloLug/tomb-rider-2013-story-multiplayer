# Crash while a cutscene is drawn

Status 2026-12-28: cause found and repaired. The fault is the game's own; `src/features/scene_libraries.cpp` repairs it in every build.

## Cause

The game draws a material whose shader library is gone. Address: `0x234bc6` or `0x234bc9` (setup of the normal pass, on the drawing thread), or `0x229da3`.

- The file of a scene lists the resources it needs. In 13 of 151 scene files (`cliffs_pilot_death` of 52:0, `village_1` and others) some materials are listed without all of their shader libraries. The objects of the scene bring these.
- A material gets the addresses of its libraries once, when it is loaded. It is loaded once for all files that list it.
- If the level goes while the game still holds the scene's file, the objects and the libraries go and the material stays, with a dead address. The next level loads the library anew, at another place. The material crashes the game when it is drawn, about a minute later in the runs below.

All counts of the game are right throughout. No object or level file has such a gap, apart from the font file `fontrussian`.

## Repair

As long as a scene's file is loaded, the mod counts itself as a user of the libraries its materials point to and the file does not list, with the game's own counts (`0x28d180`, `0x291870`), and lets them go afterwards (`0x293490`).

Limit: if a scene's file is loaded before any object that has the library, the material gets no address at all, and nothing can be held. The log then says `found no shader library`.

## Runs

Script: 52:0 by its own script, then watched by a friend, with a level change after each; objects the mod loaded are dropped after 0.2 s (`keep-loaded 200`).

| Run | Repair | Result |
|---|---|---|
| `20261228-092651`, `-094151`, `-094829` | no | crash in the first or second round, three of three |
| `20261228-102122` | no, and no friend connected | 52:0 by its script only: crash in the second round, same address, same material |
| `20261228-095848` | yes | ten rounds, no crash, no material without its library |

The crash was first seen in 74:4 (`20261227-125207`, `village_1` had played before) and in 52:0 (`20261228-080037`). That 74:4 had this cause is likely, not shown.
