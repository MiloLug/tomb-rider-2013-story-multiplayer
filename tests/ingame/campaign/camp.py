"""The cutscene campaign: the table of all scenes, the script of the next batch, and what a batch's run showed.

camp.py init <game>            writes the table (all "not played", but for scenes the game does not use) and the cards in local-tmp/campaign
camp.py batch <out> [seconds]  a script of the scenes not yet played, one level after another, of about that much game
camp.py rows <script> <run>    puts the run's results into the table; prints the scenes that did not pass
camp.py pictures <verdicts>    a file of lines "scene|verdict" into the table
"""
import collections, io, os, re, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
TABLE = os.path.join(ROOT, 'notes/progress/cutscene-tests.md')
WORK = os.path.join(ROOT, 'local-tmp/campaign')
SCRIPT_H = os.path.join(ROOT, 'src/selftest/script.h')  # how many lines a script may have
HOME = 'mountain_climb'   # the level of the test save
LAST = ['49:5']           # ends in the main menu
# What the acting player's scripts set before or during a scene, sent by the friend: at once, or once the scene runs.
EARLY = {'49:2': ['friend-looks 10831 271 0x01481001 0x310e']}
LATE = {
    '49:1': ['friend-looks 99999 271 0 0', 'friend-scene-version 1'],
    '33:5': ['friend-node 11020 210'],
    '48:0': ['friend-node 10724 20', 'friend-node 10726 17'],
    '49:0': ['friend-node 10739 73'],
}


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


def key(scene):
    return tuple(map(int, scene['id'].split(':')))


def read_table():
    lines = open(TABLE, encoding='utf-8').read().splitlines()
    rows = {m[1]: i for i, line in enumerate(lines) if (m := re.match(r'\| (\d+:\d+) \|', line))}
    return lines, rows


def cells(line):
    return [c.strip() for c in line.strip().strip('|').split('|')]


def write_table(lines):
    open(TABLE, 'w', encoding='utf-8', newline='\n').write('\n'.join(lines) + '\n')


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
    lines = ['# Cutscene tests', '',
             'Every scene of the game, played once by `tests/ingame/campaign/camp.py` as the simulated friend\'s scene.',
             'Automatic: the self-test\'s checks. Pictures: two picture readers. What was seen: '
             '[cutscene-oddities.md](../dev-context/cutscene-oddities.md).',
             '"not sent": the story sets wounds, clothes, pieces, picture or effects before many scenes, and the friend sent none.', '',
             '| Scene | Name | Level | Actors | Frames | Script state | Run | Automatic | Pictures |',
             '|---|---|---|---|---|---|---|---|---|']
    for s in sorted(found, key=key):
        state = 'partly sent' if s['id'] in EARLY or s['id'] in LATE else 'not sent'
        lines.append(f"| {s['id']} | {s['name']} | {s['level']} | {s['actors']} | {s['frames']} | {state} | - | {UNUSED if 'unused' in s['marks'] else 'not played'} | - |")
    write_table(lines)
    print(len(found), 'scenes')


# "unused" comes from scene_check.py: no script starts the scene, and it could not play.
UNUSED = 'unused, left out'


def cost(scene):
    return scene['frames'] / 30 + 20


def arrive(frames):
    """frames: of all scenes of the level; its own story may play them one after another."""
    return ['wait 10000', f'until scene-rest > 3000 {frames * 1000 // 30 + 60000}', 'until own-input = 1 15000']


def block(s, others):
    """others: frames of the level's other scenes. The level's own script may play some of them one after another, as in the
    story: they are waited out, and longer than the game keeps the data of a scene, or it would not play again.
    drop-scene: the mod shows nobody a scene of a friend that the own story has just played.
    The story may also have walked on into another level by then, where this scene and its place no longer exist."""
    sid, index = s['id'], s['id'].split(':')[1]
    half = max(1, min(30, s['frames'] // 3))
    out = [f"note SCENE {sid} {s['name']}", f'until scene-rest > {9000 if others else 2500} {others * 1000 // 30 + 20000}',
           'show level-gone', 'repeat 1', 'leave-if level-gone = 1', 'place 0 0', 'friend-at 0 0', 'mark', 'drop-scene', f'friend-scene {index}',
           *EARLY.get(sid, []), 'until borrowed-scene = 1 20000', 'until scene = 1 40000', f'until scene-frame > {half} 30000', *LATE.get(sid, []),
           f"until borrowed-scene = 0 {s['frames'] * 1000 // 30 + 60000}", 'friend-nodes-over' if sid in LATE else None,
           'friend-scene-ends', f'until scene-rest > 1000 {others * 1000 // 30 + 10000}', 'until own-pieces = 1 15000', 'until own-input = 1 10000', 'show +missing-actors',
           'show +given-up', 'show +deformed-actors', 'show own-places', 'end']
    return [line for line in out if line]


def batch(out, seconds):
    lines, rows = read_table()
    todo, frames = [], collections.Counter()
    for sid, i in rows.items():
        c = cells(lines[i])
        frames[c[2]] += int(c[4])
        if c[7] == 'not played':
            todo.append(dict(id=c[0], name=c[1], level=c[2], frames=int(c[4])))
    todo.sort(key=lambda s: (s['id'] in LAST, s['level'] != HOME, s['level'], key(s)))
    script = ['# A batch of the cutscene campaign (tests/ingame/campaign/camp.py).',
              *arrive(frames[HOME]), 'friend-joins', 'friend-at 0 0']
    level, total, taken = HOME, 0, []
    with open(SCRIPT_H, encoding='utf-8') as f:
        most = int(re.search(r'kLines = (\d+)', f.read())[1])
    for s in todo:
        more = cost(s) + (30 if s['level'] != level else 0)
        lines = [f"level {s['level']}", *arrive(frames[s['level']])] if s['level'] != level else []
        lines += block(s, frames[s['level']] - s['frames'])
        if taken and (total + more > seconds or len(script) + len(lines) > most):
            break
        level = s['level']
        script += lines
        total += more
        taken.append(s['id'])
    open(out, 'w', encoding='utf-8', newline='\n').write('\n'.join(script) + '\n')
    print(f'{len(taken)} of {len(todo)} scenes, about {total / 60:.0f} min, -TimeoutSec {int(total * 1.5) + 300}:', ' '.join(taken))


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
            values.setdefault(current, {})[m[1]] = float(m[2])
        elif line.startswith('RESULT'):
            outcome = line
            if line.startswith('RESULT PASS') and current:
                verdict.setdefault(current, 'pass')
            elif current:
                verdict[current] = 'FAIL ' + re.sub(r'^RESULT \w+ ', '', line)
    if current and outcome is None:
        verdict.setdefault(current, 'FAIL no result (crash or hang)')
    for scene, seen in values.items():
        if seen.pop('level-gone', 0):
            verdict[scene] = 'left out, the story has left the level by then'
        bad = [f'{n.lstrip("+")} {v:g}' for n, v in seen.items() if v and n != 'own-places']
        if bad and verdict.get(scene) == 'pass':
            verdict[scene] = 'FAIL ' + ', '.join(bad)
        if seen.get('own-places') and verdict.get(scene) == 'pass':
            verdict[scene] = f"pass, own-places {seen['own-places']:g}"
    lines, rows = read_table()
    for scene, text in verdict.items():
        c = cells(lines[rows[scene]])
        c[6], c[7] = stamp, text.replace('|', '/')[:120]
        lines[rows[scene]] = '| ' + ' | '.join(c) + ' |'
    write_table(lines)
    print(stamp, outcome or 'NO RESULT', f'; {len(verdict)} of {len(asked)} scenes reached')
    for scene, text in verdict.items():
        if not text.startswith('pass'):
            print(' ', scene, text[:200])
    if outcome is None or (outcome.startswith('RESULT FAIL') and not current):
        print('  no scene reached')


def pictures(path):
    lines, rows = read_table()
    for line in open(path, encoding='utf-8').read().splitlines():
        if '|' in line:
            scene, text = line.split('|', 1)
            c = cells(lines[rows[scene]])
            c[8] = text
            lines[rows[scene]] = '| ' + ' | '.join(c) + ' |'
    write_table(lines)


if __name__ == '__main__':
    sys.stdout = io.TextIOWrapper(sys.stdout.buffer, encoding='utf-8')
    what, args = sys.argv[1], sys.argv[2:]
    if what == 'init':
        init(args[0])
    elif what == 'batch':
        batch(args[0], int(args[1]) if len(args) > 1 else 1000)
    elif what == 'rows':
        rows_of(*args)
    else:
        pictures(args[0])
