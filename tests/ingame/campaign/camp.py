"""The cutscene campaign: the table of all scenes, the script of the next batch, and what a batch's run showed.

camp.py init <game>            writes the table (all "not played", but for scenes the game does not use) and the cards in local-tmp/campaign
camp.py batch <out> [seconds [scene ...]]  a script of these scenes, or of those not yet played, one level after another, of about that much game
camp.py rows <script> <run>    puts the run's results into the table; prints the scenes that are not right
camp.py count                  how many scenes are proven, and how many are not and why
camp.py pictures <verdicts>    a file of lines "scene|verdict" into the table
camp.py repaired <causes>      a file of lines "scene|cause": rows with a fault that were not played again since its repair
"""
import collections, io, os, re, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
TABLE = os.path.join(ROOT, 'notes/progress/cutscene-story-tests.md')
WORK = os.path.join(ROOT, 'local-tmp/campaign')
SCRIPT_H = os.path.join(ROOT, 'src/selftest/script.h')  # how many lines a script may have
HOME = 'mountain_climb'   # the level of the test save
LAST = ['49:5']           # ends in the main menu
SURE = 'direct', 'named', 'same'   # ways of scene_story.py to know the checkpoint a scene belongs to
NEW = 'not played'
STALE = 'not replayed since the repair'


def scenes(game):
    def run(*more):
        return subprocess.run([sys.executable, os.path.join(ROOT, 'tools/scene_check.py'), game, *more],
                              capture_output=True, text=True, cwd=ROOT).stdout.splitlines()
    found, cards = [], collections.OrderedDict()
    for line in run('--rank'):
        if m := re.match(r'(\d+:\d+)\s+(\S+)\s+(\S+)\s+(\d+) actors,\s*\d+ pieces,\s*(\d+) frames(.*)', line):
            found.append(dict(id=m[1], name=m[2], level=m[3], actors=int(m[4]), frames=int(m[5]), marks=m[6].strip(', ')))
    current = None
    for line in run():
        if m := re.match(r'(\d+:\d+)\s', line):
            current = m[1]
            cards[current] = []
        elif current and (m := re.match(r'\s+actor -?\d+, \d+ bones, object \d+ (\S+?),', line)):
            cards[current].append(m[1])
    return found, cards


HEAD = '(counts)'
CRASHED = 'FAIL no result (crash or hang)'
HOW, STATE, FRIEND, RUN, CHECKS, PICTURES = range(5, 11)


def key(scene):
    return tuple(map(int, scene['id'].split(':')))


def read_table():
    lines = open(TABLE, encoding='utf-8').read().splitlines()
    rows = {m[1]: i for i, line in enumerate(lines) if (m := re.match(r'\| (\d+:\d+) \|', line))}
    return lines, rows


def cells(line):
    return [c.strip() for c in line.strip().strip('|').split('|')]


def write_table(lines):
    counted = next(i for i, line in enumerate(lines) if line == HEAD or line.startswith('**') and 'proven in the state' in line)
    lines = [*ABOUT.splitlines(), '', *lines[counted:]]
    lines = [counts(lines) if line == HEAD or line.startswith('**') and 'proven in the state' in line else line for line in lines]
    open(TABLE, 'w', encoding='utf-8', newline='\n').write('\n'.join(lines) + '\n')


ABOUT = """# Cutscenes in the state of the story

Every scene played twice by `tests/ingame/campaign/camp.py`: started by the level's own script after a clean start at the
checkpoint it belongs to ("State"), and seen by a player whose level is at another checkpoint, with everything the mod
sent in the first play ("Friend"). Compared by numbers. What was seen: [cutscene-oddities.md](../dev-context/cutscene-oddities.md).

What the engine draws, and what is done with each kind here:

- Compared, and a difference is a fault: the pieces of the level, with the still meshes and trees that belong to them; the ground,
  by groups; the objects the level's file places, with all their parts and, while they stand still, the pose of their joints (what broke, opened or tipped over); people and other actors of the scene and Lara (model,
  hidden parts, dirt, blood, materials, the colours the game picks for their clothes by chance); what hangs on them (weapons, quiver, tools); ropes and cables; people and animals beside the actors, by kind and number.
- Listed in the log, not judged: objects no level file places, such as ammunition to pick up, arrows and splinters
  (`loose object`). Loot is each player's own, and the rest flies in every game by itself.
- Not carried yet: light, fog, fire, smoke, rain, snow, double vision and other effects of the level. A scene in which the readers of the pictures saw one of
  them on one side only says `differs: fire/light` under Pictures.
- Left out on purpose: glare, decals; simulated hair, which each player's graphics settings decide; subtitles and
  the panels of the game. Colour and blur of the picture are carried, but not compared by these numbers.
- Not compared because it follows from something compared: cloth and the pose of what swings or moves itself (part of the
  object); the surface of water and the distant land (part of the level's unit); picture-in-picture screens (an object).
- Not judged under State: who else stands in the level. The simulated friend keeps its enemies when the test starts a level anew,
  and the mod creates them there, so a scene may be played among people of another moment: entry 65 of the oddities names the rows.
- Views between two units that a script can close: no level with a cutscene has such a script.
- Unknown: the height of water that a script raises or lowers. Nothing reads it here.

Which scenes: the level files name 155. 2 have no scene file (161:0, 161:1), 2 have no actors (8:2, 57:1) and 2 repeat 71:0 in
another level (21:0, 105:0), which leaves the 149 below. The finished game never starts 16 of them; the other 133 are played.
"""


def init(game):
    found, cards = scenes(game)
    os.makedirs(WORK, exist_ok=True)
    with open(os.path.join(WORK, 'cards.txt'), 'w', encoding='utf-8') as out:
        for s in sorted(found, key=key):
            who = collections.Counter(cards.get(s['id'], []))
            text = ', '.join(f'{n} x{c}' if c > 1 else n for n, c in who.items())
            if 'no Lara' not in s['marks']:
                text = 'Lara, ' + text
            extra = {'49:2': ' The man on the ground has a wounded head from the first picture.',
                     '49:3': ' The man has a whole, normal face.'}.get(s['id'], '')
            out.write(f"{s['id'].replace(':', '-')}: {s['name']}: {text}{'; no Lara' if 'no Lara' in s['marks'] else ''}.{extra}\n")
    found_at = states(game, sorted({s['level'] for s in found}))
    lines = [*ABOUT.splitlines(), '', HEAD, '',
             '| Scene | Name | Level | Actors | Frames | Checkpoint | State | Friend | Run | Checks | Pictures |',
             '|---|---|---|---|---|---|---|---|---|---|---|']
    for s in sorted(found, key=key):
        new = UNUSED if 'unused' in s['marks'] else NEW
        lines.append(f"| {s['id']} | {s['name']} | {s['level']} | {s['actors']} | {s['frames']} | {found_at.get(s['id'], 'none')} | {new} | - | - | - | - |")
    write_table(lines)
    print(len(found), 'scenes')


def states(game, levels):
    """{scene: how its checkpoint was found}"""
    text = subprocess.run([sys.executable, os.path.join(ROOT, 'tools/scene_story.py'), game, *levels], capture_output=True, text=True, cwd=ROOT).stdout
    return {f'{m[1]}:{m[2]}': m[3] for m in re.finditer(r'^scene (\d+) (\d+) \d (\w+)', text, re.M)}


# "unused" comes from scene_check.py: no script starts the scene, and it could not play.
UNUSED = 'unused, left out'


def cost(scene):
    return 2 * scene['frames'] / 30 + 75


def block(s, short):
    unit, index = s['id'].split(':')
    return [f"note SCENE {s['id']} {s['name']}", 'mark', f"story {s['level']} {index}" + (' 2' if short else ''), 'show story-ran', 'show state-faults', 'show +missing-actors', 'show +given-up',
            'show +deformed-actors', 'repeat 1', 'leave-if story-ran < 1', 'watch', 'show mod-seen', 'show mod-faults', 'show mod-not-here', 'show state-faults',
            'show +missing-actors', 'show +given-up', 'show +deformed-actors', 'end',
            # The other place in the story, when the first one could not be judged: she fell, or an animal had her.
            'repeat 1', 'leave-if story-ran < 1', 'leave-if mod-seen > 0', 'watch 3', 'show mod-seen', 'show mod-faults', 'show mod-not-here', 'show state-faults',
            'show +missing-actors', 'show +given-up', 'show +deformed-actors', 'end']


def batch(out, seconds, only=()):
    lines, rows = read_table()
    todo = []
    for sid, i in rows.items():
        c = cells(lines[i])
        if sid in only or (not only and c[STATE] == NEW):
            todo.append(dict(id=c[0], name=c[1], level=c[2], frames=int(c[4]), crashed=c[CHECKS].startswith('crashed') or 'the short way in' in c[FRIEND]))
    todo.sort(key=lambda s: (s['id'] in LAST, s['level'] != HOME, s['level'], key(s)))
    script = ['# A batch of the cutscene campaign (tests/ingame/campaign/camp.py).', 'wait 3000', 'friend-joins']
    total, taken = 0, []
    with open(SCRIPT_H, encoding='utf-8') as f:
        most = int(re.search(r'kLines = (\d+)', f.read())[1])
    for s in todo:
        lines = block(s, s['crashed'])
        if taken and (total + cost(s) > seconds or len(script) + len(lines) > most):
            break
        script += lines
        total += cost(s)
        taken.append(s['id'])
    open(out, 'w', encoding='utf-8', newline='\n').write('\n'.join(script) + '\n')
    print(f'{len(taken)} of {len(todo)} scenes, about {total / 60:.0f} min, -TimeoutSec {int(total * 1.5) + 600}:', ' '.join(taken))


def told(run):
    """{scene: {'ran', 'from', 'other', 'why', 'faults', 'reasons'}} from the run's log: what the numbers of the result mean"""
    out, now, half = {}, None, 'story'
    path = os.path.join(run, 'trcoop.log')
    for line in open(path, encoding='utf-8', errors='replace') if os.path.exists(path) else []:
        text = re.sub(r'^\S+ ', '', line.strip())
        if m := re.match(r'story: scene (\d+:\d+), (.*)', text):
            now = out.setdefault(m[1], {'why': [], 'faults': {'story': [], 'watch': []}, 'reasons': []})
            now.update(ran=m[2], why=waiting['why'], other=now.get('other'))
            now['faults']['story'] += waiting['faults']
            now['reasons'] += waiting['gifts']
            half = 'watch'
        elif re.match(r'scripted: line \d+, story', text):
            now, waiting = None, {'why': [], 'faults': [], 'gifts': []}
        elif m := re.match(r'story: watched from checkpoint (\d+), (\w+)', text):
            if now:
                now['other'] = f'{m[2]} ({m[1]})'
                now.pop('unseen', None)
        elif m := re.match(r'story: from checkpoint (\d+): (.*)', text):
            if now is None:
                waiting['why'].append(m[2])
        elif m := re.match(r'story: not watched from checkpoint \d+: (.*)', text):
            if now:
                now['unseen'] = m[1]
        elif 'never showed, the level started' in text and now:
            now['unseen'] = 'the level starts a scene of its own there'
        elif 'never showed, she is in a scripted move' in text and now:
            now['unseen'] = "the friend's own Lara is in a scripted move there, which the mod does not break off"
        elif 'has no such other state' in text and now and not now.get('other'):
            now['unseen'] = 'no other state of the level has other pieces'
        elif m := re.match(r'(?:story|witness): (FAULT.*|level piece .*|the state of checkpoint .*|piece .*)', text):
            (now['faults'][half] if now else waiting['faults']).append(m[1])
        elif m := re.match(r'(?:witness: (not the same, .*)|story: ((?:she (?:gets|cannot stand)|the test switched on|scripts change the looks|the short way) .*))', text):
            (now['reasons'] if now else waiting['gifts']).append(m[1] or m[2])
    return out


def short(texts, most=2):
    some = list(dict.fromkeys(texts))
    return '; '.join(some[:most]) + (f'; {len(some) - most} more' if len(some) > most else '')


def fault(texts):
    text = short(texts)
    return text if text.startswith('FAULT') else 'FAULT ' + text


def rows_of(script, run):
    asked = re.findall(r'^note SCENE (\S+)', open(script, encoding='utf-8').read(), re.M)
    path = os.path.join(run, 'trcoop-selftest.txt')
    result = open(path, encoding='utf-8', errors='replace').read().splitlines() if os.path.exists(path) else []
    stamp = os.path.basename(run.rstrip('/\\'))
    current, values, verdict, outcome = None, {}, {}, None
    for line in result:
        if m := re.match(r'NOTE SCENE (\S+)', line):
            if current:
                verdict.setdefault(current, 'pass')
            current = m[1]
        elif current and (m := re.match(r'NOTE line \d+: (\S+) is (-?[\d.]+)', line)):
            values.setdefault(current, {}).setdefault(m[1], []).append(float(m[2]))
        elif line.startswith('RESULT') and 'RUNNING' not in line:
            outcome = line
            if line.startswith('RESULT PASS') and current:
                verdict.setdefault(current, 'pass')
            elif current:
                verdict[current] = 'FAIL ' + re.sub(r'^RESULT \w+ ', '', line)
    if current and outcome is None:
        verdict.setdefault(current, CRASHED)
    for scene, seen in values.items():
        off = [f'{n.lstrip("+")} {max(seen[n]):g}' for n in ('+missing-actors', '+given-up', '+deformed-actors') if max(seen.get(n, [0]))]
        if off and verdict.get(scene) == 'pass':
            verdict[scene] = 'FAIL ' + ', '.join(off)
    lines, rows = read_table()
    log = told(run)
    bad = []
    for scene, text in verdict.items():
        c, info = cells(lines[rows[scene]]), log.get(scene, {})
        seen = values.get(scene, {})
        faults = info.get('faults', {'story': [], 'watch': []})
        ran = seen.get('story-ran', [0])[0]
        if text == CRASHED and not c[CHECKS].startswith('crashed'):  # once more, the short way in
            c[CHECKS], c[RUN] = 'crashed once', stamp
            lines[rows[scene]] = '| ' + ' | '.join(c) + ' |'
            bad.append(f'  {scene} {text}')
            continue
        half = lambda name: seen.get(name, [0])
        if ran < 1:
            c[STATE], c[FRIEND] = f"not judged: {short(info.get('why', [])) or 'no answer'}", 'not judged'
        else:
            c[STATE] = (fault(faults['story']) if half('state-faults')[0] else 'not judged: no script starts it' if ran == 2
                        else 'right' if c[HOW] in SURE and not info.get('why') and not any('the test switched on' in r for r in info.get('reasons', [])) else 'right, checkpoint guessed')
            now = fault(faults['watch']) if half('mod-faults')[-1] or half('state-faults')[-1] > half('state-faults')[0] else 'same' if half('mod-seen')[-1] else 'FAULT never shown'
            c[FRIEND] = f"not judged: {info['unseen']}" if 'unseen' in info else f"{now}, {info.get('other', '')}"
            if info.get('reasons'):
                c[FRIEND] += '; ' + short(info['reasons'], 3)
        c[RUN], c[CHECKS] = stamp, text
        c = [x.replace('|', '/')[:400] for x in c]
        lines[rows[scene]] = '| ' + ' | '.join(c) + ' |'
        if 'FAULT' in c[STATE] + c[FRIEND] or 'not judged' in c[STATE] or not text.startswith('pass'):
            bad.append(f'  {scene} state: {c[STATE][:150]} | friend: {c[FRIEND][:150]} | {text[:80]}')
    write_table(lines)
    print(stamp, outcome or 'NO RESULT', f'; {len(verdict)} of {len(asked)} scenes reached')
    print('\n'.join(bad))


def counts(lines):
    rows = [cells(line) for line in lines if re.match(r'\| \d+:\d+ \|', line)]
    played = [c for c in rows if c[STATE] not in (NEW, UNUSED)]
    def n(test):
        return sum(1 for c in played if test(c))
    text = (f"**{n(lambda c: c[STATE] == 'right')} scenes proven in the state of the story, "
            f"{n(lambda c: c[STATE] == 'right, checkpoint guessed')} right but at a guessed checkpoint, "
            f"{n(lambda c: 'no script starts it' in c[STATE])} that no script starts, "
            f"{n(lambda c: c[STATE].startswith('not judged') and 'no script' not in c[STATE])} not judged for another reason, "
            f"{n(lambda c: c[STATE].startswith('FAULT'))} with a fault of the state. "
            f"Friend: {n(lambda c: c[FRIEND].startswith('same,'))} the same "
            f"({n(lambda c: c[FRIEND].startswith('same,') and 'not the same' in c[FRIEND])} of them but for a listed reason), "
            f"{n(lambda c: c[FRIEND].startswith('FAULT'))} with a fault, {n(lambda c: c[FRIEND].startswith(STALE))} {STALE}, {n(lambda c: c[FRIEND].startswith('not judged'))} not judged. "
            f"Of them {n(lambda c: 'differs: fire/light' in c[PICTURES])} differ in fire or light, which is not carried yet. "
            f"{sum(c[STATE] == UNUSED for c in rows)} unused, {sum(c[STATE] == NEW for c in rows)} not played.**")
    return text


def fill(path, column, text_of):
    lines, rows = read_table()
    for line in open(path, encoding='utf-8').read().splitlines():
        if '|' in line:
            scene, text = line.split('|', 1)
            c = cells(lines[rows[scene]])
            c[column] = text_of(text, c[column])
            lines[rows[scene]] = '| ' + ' | '.join(c) + ' |'
    write_table(lines)


if __name__ == '__main__':
    sys.stdout = io.TextIOWrapper(sys.stdout.buffer, encoding='utf-8')
    what, args = sys.argv[1], sys.argv[2:]
    if what == 'init':
        init(args[0])
    elif what == 'batch':
        batch(args[0], int(args[1]) if len(args) > 1 else 1000, args[2:])
    elif what == 'rows':
        rows_of(*args)
    elif what == 'count':
        print(counts(read_table()[0]))
    elif what == 'repaired':
        fill(args[0], FRIEND, lambda text, old: f'{STALE} ({text}): {old}' if old.startswith('FAULT') else old)
    else:
        fill(args[0], PICTURES, lambda text, old: text)
