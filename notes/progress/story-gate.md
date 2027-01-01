# Scenes start only together

Status 2026-12-31, protocol 18: coded, unit checks pass, tested on one computer with a simulated friend. No two-player test. How it works: [architecture](../dev-context/architecture.md#shared-world), "When a held scene starts".

## Rules the user set

- A scene starts when everyone connected is close and at the same point of the story. One player, picked at random, acts; afterwards every player's own story is past the scene.
- A friend who is behind, in another level, in a menu, loading or dead is waited for, without a time limit. No key ends the wait; hanging up (F8) does.
- A friend who has passed the scene is not waited for.
- When no event can be fired for a friend, the scene waits until their own game starts it.
- Leaving a level is not held. While a scene waits, Lara cannot walk past its place.
- The code that shows a scene to a friend stays, for the scenes that cannot wait.

## What the game runs showed

| Question | Result | Run |
|---|---|---|
| Does the own script play the scene when its trigger is fired? | yes in 49:0, 2:3, 2:1, 44:0, 59:0, 48:0, 37:0, 54:0; refused in 67:0, 61:3, 61:4, 17:0 | up to `20261231-143839` |
| The same through a waiting friend and the rules | 49:0 with Lara acting and with the friend acting: own script, 0 of 837 things differ | `20261231-150955`, `20261231-155246` |
| The same for other scenes | 2:3, 2:1, 48:0, 37:0, 54:0 play from the own script (moved crows are the only difference); 67:0 and 17:0 are refused, as when fired directly | `20261231-174028`, `20261231-174644`, `20261231-191809` |
| 44:0 and 59:0 with a waiting friend | not asked: Lara is in the hosted moveset (`0x500870`) from the checkpoint on, in 59:0 she falls. In that state a scene starts at once instead of waiting, seen for both with the friend connected; once she is free her script is asked | `20261231-174028`, `20261231-181702` |
| A friend waits with 48:0 at an earlier point of the story | she is told to be behind, nothing differs, the way to the scene stays open | `20261231-151823` |
| Friend in a menu, in another level, dead, behind | the scene waits and Lara cannot pass its place; it starts once the friend is back; one who has passed it is not waited for | `20261231-152710` |
| Is the mark of a passed scene kept? | yes after a save and a death; gone after a clean start; none for a scene that was only shown | `20261231-150703` |

## Open

- 44:0 and 59:0 with a friend whose scene starts at once.
- 61:4: several conditions, not proven to be refused rightly.
- 29 scenes have no trigger that can be fired; 27 ways lead through other scripts and are not checked for what they write into the save. The triggers of 2:3, 17:0 and 17:1 also write there beside the way, as for a player who walks in.
- In 2:1 the torch is missing in the first frames when the own script is asked.
- Friend models, radar, enemies and lent level things use raw coordinates. They stand in the wrong place when two players loaded different levels first.
- 49:4 had 15 bones of one actor up to 5.6 units off in one sample of one run (`20261231-152137`), in none of 24 others. Cause unknown. In 49:0 three bones of Lara were 1.3 units off in one early sample (`20261231-155246`).
- Three review rounds. The first found four ways a held scene could start without a friend (a gap in the connection, a lever or camp used elsewhere, one destroyed trigger of several, an older save after a gap). The later ones found five narrower ones. All are fixed and have unit tests, except the destroyed trigger, which has none and was not met in the game.
- The trigger's only-once nodes are given back up to 5 s after a refused try. Whether their unit can be unloaded in that time is not checked.
- Of the panel's lines only "is in another level" has been looked at in the game.
- A friend with another version of the mod counts as away, so scenes wait until F8.
- Two real players: agreement of two games, prompts and struggles in the watcher's own copy, timing.
