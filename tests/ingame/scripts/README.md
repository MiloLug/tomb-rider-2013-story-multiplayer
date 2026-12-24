# Test scripts

A script plays in the running game: it moves Lara, aims, shoots, makes the simulated friend act, and checks what comes of it.

    pwsh tests/ingame/run.ps1 -Slot 2 -Script tests/ingame/scripts/weapons.txt

`-Level NAME -Scene N` names the scene whose level pieces the friend has; it is needed only with `friend-scene`.
One command per line, `#` starts a comment. The first command that cannot be done, or check that fails, ends the run as failed and is named with its line.

Angles are degrees in the world (0 is +x, 90 is +y). Places are game units from where the save put Lara; z is up.

| Command | Does |
|---|---|
| `wait ms` | waits |
| `until NAME < N ms` | waits until it is so, at most `ms`; `<`, `>`, `=` or `!` (not equal) |
| `expect NAME < N` | must be so now; in both, N may be another NAME |
| `show NAME`, `note TEXT` | writes to the report |
| `mark` | remembers all values; `+NAME` is then the change since |
| `repeat N` ... `end` | plays the lines between N times; `leave-if NAME < N` goes on after the `end` |
| `walk angle ms`, `go x y [ms]` | walks that way, or to a place within `ms` (8000) |
| `face angle`, `place x y [z]` | turns by short steps; puts her there |
| `press ACTION [ms]`, `hold ACTION`, `release ACTION` | a game action by name (table in `script.cpp`) or number |
| `look angle [up]`, `look-at enemy\|friend\|home`, `aim enemy\|friend\|home [height]` | turns the camera; `aim` also raises the weapon and looks at that height above the feet (110) |
| `friend N` | the lines below and the values `friend...` mean friend N of three (1) |
| `friend-joins`, `friend-leaves` | this friend connects, or hangs up |
| `friend-at x y`, `friend-late ms` | puts the friend there; delays what all friends send to this game |
| `enemy [object]`, `same-enemy` | an enemy to test with (makes one, takes the nearest); gives the friend the same one |
| `enemy-at X Y` | puts that enemy there, in the friend's game too |
| `hurt N`, `friend-hurts N`, `friend-kills` | takes health from the enemy, in this game or in the friend's |
| `ask-scene N`, `drop-scene` | asks for a scene as the level's script does; forgets a held one |
| `friend-scene N`, `friend-scene-ends` | the friend starts a scene of this level; ends it |
| `die`, `save` | kills Lara; saves the game |
| `level NAME` | leaves for that level, by its file name (`ac_forest`), and waits until Lara stands in it; what she owns and the story's progress stay |
| `may-leave` | from here on, leaving the level does not end the run as failed; Lara's death still does |

The names of the values are in `kSeen` of `src/selftest/scripted.cpp`. `state` is the engine's number of Lara's movement state.
A value of something that is gone (`enemy-health` without that enemy) is no number, and no `<`, `>` or `=` holds for it.
A death without `die`, or a level change without `level` or `may-leave`, ends the run as failed. After a level change, places count from where Lara arrived, scene numbers are those of the new level, and the test's enemy is forgotten; the simulated friends stay connected. While Lara is dead or the level loads, commands that need her wait. A level change saves the game, like `save`. `run.ps1` looks after slots 1 and 2 (see [in-game-selftest.md](../../../notes/progress/in-game-selftest.md)) and refuses `save`, `level` and `may-leave` unless `-Slot` names another slot than 1.
