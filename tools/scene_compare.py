"""Compares where the bones were in the running game with where the game's own scene file puts them.

scene_compare.py <game folder> <bones.csv of a test run>

For every sampled frame and actor the bones are matched by bone id. A bone counts as off when its place relative to its
parent is more than 1 unit from the way the file moves it around that frame (the pose can lag the frame number by four when the game draws slowly). Bones without a scene id and bones the
file does not tie to their parent are listed, not judged. Whether the file fits the actor's model is another question,
answered by scene_fit.py.
Exit 1 when a bone is off, an actor is missing, or a scene could not be compared.
"""
import collections, csv, math, sys

import scene_dump
from tr_files import Archives, Bad, need

FAR = 1.0
LAG = 4  # frames


def turn(rest, v):  # the file's rest rotation, columns of a matrix, times v
    return [sum(rest[4 * c + r] * v[c] for c in range(3)) for r in range(3)]


def relative(parent, child):
    """The child's place in the parent's axes; matrices are 9 basis values and 3 of translation."""
    d = [child[9 + i] - parent[9 + i] for i in range(3)]
    size = [sum(parent[3 * c + r] ** 2 for r in range(3)) for c in range(3)]
    return [sum(parent[3 * c + r] * d[r] for r in range(3)) / size[c] if size[c] else math.inf for c in range(3)]


def to_line(point, a, b):
    """Distance from the point to the line piece a-b: the game blends two frames."""
    along = [b[i] - a[i] for i in range(3)]
    length = sum(x * x for x in along)
    t = sum((point[i] - a[i]) * along[i] for i in range(3)) / length if length else 0
    t = min(max(t, 0), 1)
    return math.dist(point, [a[i] + t * along[i] for i in range(3)])


def load(path):
    runs = []
    with open(path, newline='') as f:
        for row in csv.reader(f):
            if row[0] == 'scene':
                runs.append({'name': row[1], 'actors': {}, 'samples': collections.defaultdict(dict)})
                run = runs[-1]
            elif row[0] == 'actor':
                run['actors'][int(row[1])] = {'id': int(row[2]), 'object': int(row[4]), 'there': row[3] == '1',
                                             'ids': {}, 'bones': {}}
            elif row[0] == 'id':
                run['actors'][int(row[1])]['ids'][int(row[2])] = int(row[3])
            elif row[0] == 'bone':
                run['actors'][int(row[1])]['bones'][int(row[2])] = (int(row[3]), int(row[4]), int(row[5]), [float(v) for v in row[6:9]])
            elif row[0] == 'sample':
                run['samples'][row[1], int(row[2]), int(row[4])][int(row[5])] = [float(v) for v in row[6:18]]
    return runs


def compare(archives, run):
    data = scene_dump.cine_stream(archives.read(archives.find('pc-w\\cinstream\\%s.mul' % run['name'])[0]))
    scene = scene_dump.read_header(data)
    wanted = {f + d for _, f, _ in run['samples'] for d in range(-LAG, 2)}
    rows = {i: list(v) for i, v in enumerate(scene_dump.packets(scene, data)) if i in wanted}
    off_total = judged_total = 0
    for (where, frame, a), matrices in sorted(run['samples'].items()):
        actor, file_actor = run['actors'][a], scene['actors'][a]
        number = {bone: k for k, bone in actor['ids'].items()}
        need(len(number) == file_actor['bones'], 'actor %d: %d ids for %d bones' % (actor['id'], len(number), file_actor['bones']))
        off, free, unknown, judged = [], [], [], 0
        for k, (bone, parent, _, _) in actor['bones'].items():
            if parent < 0 or k not in matrices:
                continue
            up = actor['bones'][parent][0]
            if bone not in number or up not in number:
                unknown.append(bone)
                continue
            rest = file_actor['rest'][number[up]]
            live = relative(matrices[parent], matrices[k])
            values = [scene_dump.bone(scene, rows[f], a, number[bone]) for f in range(frame - LAG, frame + 2) if f in rows]
            if any(int(v[9]) & scene_dump.NOT_RELATIVE for v in values):
                free.append(bone)
                continue
            places = [turn(rest, v[6:9]) for v in values]
            best = min(to_line(live, *pair) for pair in zip(places, places[1:] or places))
            judged += 1
            if best > FAR:
                off.append((round(best, 1), bone))
        off_total += len(off)
        judged_total += judged
        print('%-7s frame %4d actor %6d object %4d: %3d bones judged, %3d off%s%s%s' % (
            where, frame, actor['id'], actor['object'], judged, len(off), ' ' + str(sorted(off, reverse=True)[:8]) if off else '',
            '; no scene id: %s' % unknown[:8] if unknown else '', '; not tied to the parent: %d' % len(free) if free else ''))
    return off_total, judged_total


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    archives, off, judged = Archives(sys.argv[1]), 0, 0
    for run in load(sys.argv[2]):
        print('scene', run['name'])
        for actor in run['actors'].values():
            if not actor['there']:
                # The game leaves out an actor whose later state the save already holds.
                print('  actor %d IS MISSING' % actor['id'])
                off += 1
        if not run['name']:
            print('  WITHOUT A NAME, not compared')
            off += 1
            continue
        bad, seen = compare(archives, run)
        if not seen and (not run['samples'] or any(len(a['bones']) > 1 for a in run['actors'].values())):
            print('  NOTHING COMPARED')
            off += 1
        off, judged = off + bad, judged + seen
    print('RESULT %d bones judged, %d off' % (judged, off))
    return 1 if off or not judged else 0


if __name__ == '__main__':
    try:
        sys.exit(main())
    except Bad as e:
        sys.exit('error: %s' % e)
