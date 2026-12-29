"""The pictures of a campaign run in pairs: left the scene as it was played, right the same moment as a friend saw it.

pairs.py <run folder> <out folder> [name]     name: stands on the sheets in place of the run's
A sheet is <run>_<unit>-<scene>_<friend>_<part>.jpg with up to 5 pairs, one from every 8 s. pairs.txt in the out folder names the
two full-size pictures of every pair.
"""
import os, re, subprocess, sys

WIDTH, HEIGHT, HEAD, ROWS, APART, NEAR = 640, 360, 32, 5, 240, 45
FONT = "fontfile='C\\:/Windows/Fonts/arialbd.ttf'"


def plays(log):
    """[(scene, 'played' or where the friend stood, first second, last second)]"""
    out, names, shown, scene, side, begun = [], {}, [], None, 'played', None
    for line in log:
        if not (m := re.match(r'(\d\d):(\d\d):(\d\d)\S* (.*)', line)):
            continue
        at, text = int(m[1]) * 3600 + int(m[2]) * 60 + int(m[3]), m[4]
        if m := re.match(r'sceneprobe: unit (\d+) scene (\d+) is (\S+)', text):
            names[f'{m[1]}:{m[2]}'] = m[3]
        elif m := re.match(r'sceneprobe: SCENE ON ([^\s,]+)', text):
            shown.append((at, m[1]))
        elif m := re.match(r'story: scene (\d+:\d+), played', text):
            scene = m[1]
            if own := [i for i, (_, name) in enumerate(shown) if name == names.get(scene)]:
                out.append((scene, 'played', shown[own[-1]][0], shown[own[-1] + 1][0] - 1 if own[-1] + 1 < len(shown) else at))
        elif m := re.match(r'story: watched from checkpoint \d+, (\w+)', text):
            side, begun = m[1], None
        elif re.match(r'scenes: scene (\d+:\d+) started without', text):
            begun = at
        elif text.startswith('witness: over') and scene and begun is not None:
            out.append((scene, side, begun, at))
    return out


def main(run, out, stamp):
    os.makedirs(out, exist_ok=True)
    shots = []
    for name in sorted(os.listdir(os.path.join(run, 'shots'))):
        if m := re.fullmatch(r'(\d\d)(\d\d)(\d\d)-scene-(\d+)\.jpg', name):
            if int(m[4]) >= 10:  # the first ones may still show what was before the scene
                shots.append((int(m[1]) * 3600 + int(m[2]) * 60 + int(m[3]), int(m[4]), name))
    with open(os.path.join(run, 'trcoop.log'), encoding='utf-8', errors='replace') as f:
        told = plays(f)
    played = {}
    for scene, side, first, last in told:
        mine = [(frame, name) for at, frame, name in shots if first <= at <= last]
        if side == 'played':
            played[scene] = mine
            continue
        best = {}  # by 8 s of the scene: the two pictures closest in time
        for frame, name in mine:
            left = min(played.get(scene, ()), key=lambda p: abs(p[0] - frame), default=None)
            gap = abs(left[0] - frame) if left else NEAR + 1
            if gap <= NEAR and gap < best.get(frame // APART, (NEAR + 1,))[0]:
                best[frame // APART] = gap, frame, left[1], name
        pairs = [best[part][1:] for part in sorted(best)]
        if not pairs:
            print(scene, side, 'no pair of pictures')
        for part in range(0, len(pairs), ROWS):
            sheet(run, out, f'{stamp}_{scene.replace(":", "-")}_{side}_{part // ROWS + 1}', pairs[part:part + ROWS])


def sheet(run, out, label, pairs):
    inputs, chain = [], [f"color=black:{WIDTH * 2}x{HEIGHT * len(pairs) + HEAD}:d=1,drawtext={FONT}:"
                         f"text='{label}      left  played      right  seen by the friend':x=8:y=6:fontsize=20:fontcolor=white[b]"]
    under = 'b'
    for i, name in enumerate(n for _, *both in pairs for n in both):
        inputs += ['-i', os.path.join(run, 'shots', name)]
        chain.append(f'[{i}:v]scale={WIDTH}:{HEIGHT}:flags=area,setsar=1,eq=gamma=1.4,drawtext={FONT}:text=\'{i // 2 + 1}{"LR"[i % 2]}\':'
                     f'x=w-60:y=6:fontsize=24:fontcolor=yellow:box=1:boxcolor=black:boxborderw=4[t{i}]')
        chain.append(f'[{under}][t{i}]overlay={i % 2 * WIDTH}:{HEAD + i // 2 * HEIGHT}[o{i}]')
        under = f'o{i}'
    subprocess.run(['ffmpeg', '-v', 'error', '-y', *inputs, '-filter_complex', ';'.join(chain), '-map', f'[{under}]',
                    '-frames:v', '1', '-q:v', '3', os.path.join(out, label + '.jpg')], check=True)
    with open(os.path.join(out, 'pairs.txt'), 'a', encoding='utf-8') as index:
        for i, (frame, left, right) in enumerate(pairs):
            index.write(f'{label} {i + 1} frame {frame} {run}/shots/{left} {run}/shots/{right}\n'.replace('\\', '/'))
    print(label, len(pairs))


if __name__ == '__main__':
    main(sys.argv[1].rstrip('/\\'), sys.argv[2], sys.argv[3] if len(sys.argv) > 3 else os.path.basename(sys.argv[1].rstrip('/\\')))
