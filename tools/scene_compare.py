"""Compares where the bones were in the running game with where the game's own scene file puts them.

scene_compare.py <game folder> <bones.csv of a test run>

For every sampled frame and actor the bones are matched by bone id. A bone counts as off when its place relative to its
parent is more than 1 unit, or its turn more than 15 degrees, from the way the file moves it around that frame (the pose
can lag the frame number by four) and around the frame drawn before, which is further back when the game draws slowly. It
also counts as off when the file hides it (no size) and the game does not, or the other way round; a hidden bone has no
turn. What hangs on a hidden bone is compared by its distance and along the axes that are left, and its turn with the
nearest bone above that is not hidden; where there is none, the turn is listed, not judged. Bones without a scene id and bones the file does not tie to their parent are listed,
not judged. An actor whose scene was made for another model (scene_fit.py) has to keep the joint places of its own; "own
places" marks it.
Exit 1 when a bone is off, an actor is missing, or a scene could not be compared.
"""
import collections, csv, math, sys

import scene_dump, scene_fit
from tr_files import Archives, Bad, need

FAR = 1.0
LAG = 4  # frames
TURNED = 15.0  # degrees
HIDDEN = 0.1  # of the full size


def turn(rest, v):  # the file's rest rotation, columns of a matrix, times v
    return [sum(rest[4 * c + r] * v[c] for c in range(3)) for r in range(3)]


def sizes(m):
    return [math.sqrt(sum(m[3 * c + r] ** 2 for r in range(3))) for c in range(3)]


def placed(parent, place):
    """A place in the parent's axes as an offset in the world; matrices are 9 basis values and 3 of translation."""
    return [sum(parent[3 * c + r] * place[c] for c in range(3)) for r in range(3)]


def times(a, b):
    return [[sum(a[i][k] * b[k][j] for k in range(3)) for j in range(3)] for i in range(3)]


def basis(m, stride):
    """The matrix of a bone, without its scale."""
    size = [math.sqrt(sum(m[stride * c + r] ** 2 for r in range(3))) or 1 for c in range(3)]
    return [[m[stride * c + r] / size[c] for c in range(3)] for r in range(3)]


def euler(v):
    (a, b, c), (x, y, z) = map(math.cos, v), map(math.sin, v)
    return times(times([[c, -z, 0], [z, c, 0], [0, 0, 1]], [[b, 0, y], [0, 1, 0], [-y, 0, b]]), [[1, 0, 0], [0, a, -x], [0, x, a]])


def angle(a, b):
    trace = sum(a[r][c] * b[r][c] for r in range(3) for c in range(3))
    return math.degrees(math.acos(max(-1, min(1, (trace - 1) / 2))))


def chained(angles):
    """The turn of a chain of bones; angles: three of each, one bone after the other."""
    out = euler(angles[:3])
    for i in range(3, len(angles), 3):
        out = times(out, euler(angles[i:i + 3]))
    return out


def to_turn(live, angles):
    """Smallest angle between a turn and the way through the angles of successive frames: the game blends two."""
    least = min(angle(live, chained(a)) for a in angles)
    for a, b in zip(angles, angles[1:]):
        if least <= TURNED:
            break
        way = [(y - x + math.pi) % (2 * math.pi) - math.pi for x, y in zip(a, b)]
        steps = 2 + int(math.degrees(max(map(abs, way))) / 5)
        least = min(least, *(angle(live, chained([x + w * i / steps for x, w in zip(a, way)])) for i in range(1, steps)))
    return least


def about(axes, place):
    """A place as its parts along the axes that have a size (others 0), and the length of the rest."""
    parts = [sum(p * x for p, x in zip(place, axis)) / size if size >= HIDDEN else 0 for axis, size in axes]
    return parts + [math.sqrt(max(0, sum(p * p for p in place) - sum(p * p for p in parts)))]


def own_places(scene, a, actor, first):
    """{bone id: what the mod adds to its place} for an actor whose scene was made for another model."""
    ids = [actor['ids'][k] for k in sorted(actor['ids'])]
    bones = {k: (rest, parent) for k, (_, parent, _, rest) in actor['bones'].items()}
    model_ids = {k: bone for k, (bone, *_) in actor['bones'].items() if bone >= 0}
    if actor['id'] < 0 or not ids or ids[0] < 0:
        return {}
    fit = scene_fit.fit(scene, ids, a, first, bones, model_ids)
    if not fit or fit.off <= scene_fit.LIMIT:
        return {}
    number, moved = {bone: k for k, bone in enumerate(ids)}, {}
    for k, bone in model_ids.items():
        place, parent = bones[k]
        if parent < 1 or bone not in number or model_ids.get(parent) not in number:
            continue
        at = turn(scene['actors'][a]['rest'][number[model_ids[parent]]], scene_dump.bone(scene, first, a, number[bone])[6:9])
        if scene_fit.NEAR < math.dist(at, place) < scene_fit.BY_GAME:
            moved[bone] = [place[i] - at[i] for i in range(3)]
    return moved


def to_line(point, a, b):
    """Distance from the point to the line piece a-b: the game blends two frames."""
    along = [y - x for x, y in zip(a, b)]
    length = sum(x * x for x in along)
    t = sum((p - x) * w for p, x, w in zip(point, a, along)) / length if length else 0
    t = min(max(t, 0), 1)
    return math.dist(point, [x + t * w for x, w in zip(a, along)])


def load(path):
    runs = []
    with open(path, newline='') as f:
        for row in csv.reader(f):
            if row[0] == 'scene':
                runs.append({'name': row[1], 'actors': {}, 'before': {}, 'samples': collections.defaultdict(dict)})
                run = runs[-1]
            elif row[0] == 'actor':
                run['actors'][int(row[1])] = {'id': int(row[2]), 'object': int(row[4]), 'there': row[3] == '1',
                                             'ids': {}, 'bones': {}}
            elif row[0] == 'id':
                run['actors'][int(row[1])]['ids'][int(row[2])] = int(row[3])
            elif row[0] == 'bone':
                run['actors'][int(row[1])]['bones'][int(row[2])] = (int(row[3]), int(row[4]), int(row[5]), [float(v) for v in row[6:9]])
            elif row[0] == 'before':
                run['before'][row[1], int(row[2])] = int(row[3])
            elif row[0] == 'sample':
                run['samples'][row[1], int(row[2]), int(row[4])][int(row[5])] = [float(v) for v in row[6:18]]
    return runs


def compare(archives, run):
    data = scene_dump.cine_stream(archives.read(archives.find('pc-w\\cinstream\\%s.mul' % run['name'])[0]))
    scene = scene_dump.read_header(data)
    # The frames of a sample's pose: around its own number, and around the one drawn before.
    around = {(where, f): [range(f - LAG, f + 2)] + [range(b - 1, b + 2) for b in [run['before'].get((where, f), -1)] if 0 <= b <= f - LAG]
              for where, f, _ in run['samples']}
    wanted = {0} | {f for spans in around.values() for span in spans for f in span}
    rows = {i: list(v) for i, v in enumerate(scene_dump.packets(scene, data)) if i in wanted}
    off_total = judged_total = 0
    moved = {a: own_places(scene, a, actor, rows[0]) for a, actor in run['actors'].items()}
    for (where, frame, a), matrices in sorted(run['samples'].items()):
        actor, file_actor = run['actors'][a], scene['actors'][a]
        number = {bone: k for k, bone in actor['ids'].items()}
        need(len(number) == file_actor['bones'], 'actor %d: %d ids for %d bones' % (actor['id'], len(number), file_actor['bones']))
        off, free, unknown, unturned, judged = [], [], [], [], 0
        gone = {k for k, m in matrices.items() if any(x < HIDDEN for x in sizes(m))}

        def turned_to_rest(x):  # the file's turns are between these
            return times(basis(matrices[x], 3), basis(file_actor['rest'][number[actor['bones'][x][0]]], 4))
        for k, (bone, parent, _, _) in actor['bones'].items():
            if parent < 0 or k not in matrices:
                continue
            up = actor['bones'][parent][0]
            if bone not in number or up not in number:
                unknown.append(bone)
                continue
            rest = file_actor['rest'][number[up]]
            live = [matrices[k][9 + i] - matrices[parent][9 + i] for i in range(3)]
            spans = [[scene_dump.bone(scene, rows[f], a, number[bone]) for f in span if f in rows] for span in around[where, frame]]
            values = [v for span in spans for v in span]
            if any(int(v[9]) & scene_dump.NOT_RELATIVE for v in values):
                free.append(bone)
                continue
            shift = moved[a].get(bone, (0, 0, 0))
            best = math.inf
            if parent in gone:
                # Its axes without a size show no direction. The file's place is divided by the size, however small.
                frames = [[scene_dump.bone(scene, rows[f], a, number[up])[:3] for f in span if f in rows] for span in around[where, frame]]
                whole = times([[matrices[parent][3 * c + r] for c in range(3)] for r in range(3)], basis(rest, 4))
                axes = [(axis, math.hypot(*axis)) for axis in zip(*whole)]
                live = about(axes, live)
            for i, span in enumerate(spans):
                if parent in gone:
                    straight = [[x * s for x, s in zip(v[6:9], size)] for v, size in zip(span, frames[i])]
                    places = [about([([j == n for n in range(3)], size) for j, (_, size) in enumerate(axes)], x) for x in straight]
                else:
                    places = [placed(matrices[parent], [x + d for x, d in zip(turn(rest, v[6:9]), shift)]) for v in span]
                best = min([best] + [to_line(live, *pair) for pair in zip(places, places[1:] or places)])
            by_file = {any(abs(x) < HIDDEN for x in v[:3]) for v in values}
            if parent in gone and not any(int(v[9]) & scene_dump.OWN_SIZE for v in values):
                by_file = {True}
            chain = [k]
            while actor['bones'][chain[0]][1] in gone:
                chain.insert(0, actor['bones'][chain[0]][1])
            above = actor['bones'][chain[0]][1]
            ids = [number.get(actor['bones'][x][0]) for x in [above] + chain if x >= 0]
            least_turn = 0
            if k not in gone and (above not in matrices or None in ids):
                unturned.append(bone)
            elif k not in gone:
                turned = times([list(row) for row in zip(*turned_to_rest(above))], turned_to_rest(k))
                least_turn = min(to_turn(turned, [sum((list(scene_dump.bone(scene, rows[f], a, n)[3:6]) for n in ids[1:]), []) for f in span if f in rows])
                                 for span in around[where, frame] if any(f in rows for f in span))
            judged += 1
            if (k in gone) not in by_file:
                off.append(('hidden' if k in gone else 'not hidden', bone))
            elif best > FAR:
                off.append((round(best, 1), bone))
            elif least_turn > TURNED:
                off.append(('%.0f degrees' % least_turn, bone))
        off_total += len(off)
        judged_total += judged
        print('%-7s frame %4d actor %6d object %4d: %3d bones judged, %3d off%s%s%s' % (
            where, frame, actor['id'], actor['object'], judged, len(off), ' ' + str(sorted(off, key=str, reverse=True)[:8]) if off else '',
            '; no scene id: %s' % unknown[:8] if unknown else '', ('; not tied to the parent: %d' % len(free) if free else '') + ('; turn not compared: %d' % len(unturned) if unturned else '') + ('; own places: %d' % len(moved[a]) if moved[a] else '')))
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
