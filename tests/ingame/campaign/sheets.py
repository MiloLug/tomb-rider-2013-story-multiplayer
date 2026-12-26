"""What a run of tests/ingame/run.ps1 showed, short enough to read whole: a line per scene, and its pictures on sheets.

sheets.py <run folder> <out folder> [name]     name: stands on the sheets in place of the run's
A sheet holds up to 9 pictures of about 45 s of one scene, with its name on it: <run>_<unit>-<scene>_<part>.jpg.
index.txt in the out folder names the full-size picture behind every tile.
"""
import os, re, subprocess, sys

TILE, COLUMNS, TILES, SPAN, HEAD = 512, 3, 9, 1350, 32
FONT = "fontfile='C\\:/Windows/Fonts/arialbd.ttf'"

run, out = sys.argv[1].rstrip('/\\'), sys.argv[2]
stamp = sys.argv[3] if len(sys.argv) > 3 else os.path.basename(run)
os.makedirs(out, exist_ok=True)


def read(name):
    path = os.path.join(run, name)
    return open(path, encoding='utf-8', errors='replace').read().splitlines() if os.path.exists(path) else []


def seconds(text):
    return int(text[:2]) * 3600 + int(text[2:4]) * 60 + int(text[4:6])


log = read('trcoop.log')
names, plays = {}, []
for line in log:
    if m := re.search(r'unit (\d+) scene (\d+) is (\S+)', line):
        names[f'{m[1]}:{m[2]}'] = m[3]
    if m := re.match(r'(\d\d):(\d\d):(\d\d)\S* scenes: scene (\d+:\d+) .*(started|released)', line):
        if not plays or plays[-1][0] != m[4] or seconds(m[1] + m[2] + m[3]) - seconds(plays[-1][1]) > 3:
            plays.append((m[4], m[1] + m[2] + m[3]))
shots = sorted(n for n in os.listdir(os.path.join(run, 'shots')) if re.fullmatch(r'\d{6}-scene-\d+\.jpg', n))


def sheet(label, picked):
    inputs, chain, rows = [], [], -(-len(picked) // COLUMNS)
    height = TILE * 9 // 16
    for i, name in enumerate(picked):
        inputs += ['-i', os.path.join(run, 'shots', name)]
        chain.append(f"[{i}:v]scale={TILE}:{height}:flags=area,setsar=1,eq=gamma=1.4,drawtext={FONT}:text='{i + 1}':x=6:y=4:"
                     f"fontsize=26:fontcolor=yellow:box=1:boxcolor=black:boxborderw=4[t{i}]")
    chain.append(f'color=black:{TILE * COLUMNS}x{height * rows + HEAD}:d=1,'
                 f"drawtext={FONT}:text='{label}':x=8:y=4:fontsize=24:fontcolor=white[b]")
    under = '[b]'
    for i in range(len(picked)):
        chain.append(f'{under}[t{i}]overlay={i % COLUMNS * TILE}:{HEAD + i // COLUMNS * height}[o{i}]')
        under = f'[o{i}]'
    subprocess.run(['ffmpeg', '-v', 'error', '-y', *inputs, '-filter_complex', ';'.join(chain), '-map', under,
                    '-frames:v', '1', '-q:v', '3', os.path.join(out, label + '.jpg')], check=True)
    with open(os.path.join(out, 'index.txt'), 'a') as index:
        for i, name in enumerate(picked):
            index.write(f'{label} {i + 1} {run}/shots/{name}\n'.replace('\\', '/'))


for i, (scene, since) in enumerate(plays):
    until = seconds(plays[i + 1][1]) if i + 1 < len(plays) else 10 ** 6
    mine, last = [], -1
    for name in shots:
        frame = int(name[13:-4])
        if seconds(since) <= seconds(name[:6]) < until:
            if frame < last:
                break
            if frame >= 10:
                mine.append(name)
            last = frame
    before = sum(other == scene for other, _ in plays[:i])
    again = f'_play{before + 1}' if before else ''
    labels = []
    parts = max(1, round(last / SPAN))
    for part in range(parts):
        some = mine[part * len(mine) // parts:(part + 1) * len(mine) // parts]
        if not some:
            continue
        n = min(TILES, len(some))
        labels.append(f"{stamp}_{scene.replace(':', '-')}_{part + 1}{again}")
        sheet(labels[-1], [some[round(k * (len(some) - 1) / max(1, n - 1))] for k in range(n)])
    print(f"{scene} {names.get(scene, '?')}: from {since}, {len(mine)} pictures, last at frame {last}; {' '.join(labels) or 'NO SHEET'}")

# Only what is not as it should be, and each thing once.
for line in read('trcoop-selftest.txt'):
    if re.search(r'FAIL|RESULT|SKIP', line):
        print(line[:220])
seen = set()
for line in log:
    if re.search(r'STANDS STILL|refused|given up|could not|cannot|missing|failed|timed out|not found', line, re.I):
        text = line.split(' ', 1)[-1][:180]
        if (key := re.sub(r'\d+', '#', text)) not in seen:
            seen.add(key)
            print('log:', text)
for name in os.listdir(run):
    if name.endswith('.dmp'):
        print('CRASH DUMP', name)
