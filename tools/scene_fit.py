"""Which object's model was a scene's actor animated for? Compares bone places, matched by bone id. Read-only.

scene_fit.py <game folder> <scene name> [object name ...]
    For every actor with 10 bones or more: the objects whose skeleton is nearest to the places in the scene's first
    frame, or how far the named objects are. "off" counts the bones more than 0.5 units from the model's own place.

A scene moves face and hand joints little, so the right model has few bones off. A wrong one, in particular another
character's face, has dozens, and the face looks deformed in the game.
"""
import argparse, concurrent.futures, math, os, sys

import scene_dump
from tr_files import MESH, MODEL_KIND, Archives, Bad

BY_GAME = 50.0  # farther than this from its parent, a bone is moved freely by the scene (hips, props), not a joint


def fit(scene, ids, actor, values, bones, model_ids):
    """(bones off, sum of distances, shared bones, worst bones) or None when the skeletons have little in common."""
    number = {bone: i for i, bone in enumerate(ids)}
    shared = [i for i in model_ids if model_ids[i] in number]
    if len(shared) < 0.6 * len(ids):
        return None
    far = []
    for i in shared:
        parent = bones[i][1] if i < len(bones) else -1
        if parent < 1 or model_ids.get(parent) not in number:
            continue
        place = scene_dump.bone(scene, values, actor, number[model_ids[i]])[6:9]
        rest = scene['actors'][actor]['rest'][number[model_ids[parent]]]
        turned = [sum(rest[4 * c + r] * place[c] for c in range(3)) for r in range(3)]
        distance = math.dist(turned, bones[i][0])
        if distance < BY_GAME:
            far.append((round(distance, 1), model_ids[i]))
    far.sort(reverse=True)
    return sum(d > 0.5 for d, _ in far), round(sum(d for d, _ in far), 1), len(shared), far[:4]


def models(job):
    game, names = job
    archives, out = Archives(game), []
    for name in names:
        try:
            out += [(name, bones, ids) for _, bones, ids in archives.model(name) if len(bones) >= 10]
        except (Bad, OSError):
            pass  # no file of that name, or a resource of a kind that is not read here
    return out


def object_names(archives):
    names = set()
    for entry in archives.find('pc-w\\objectlist.txt'):
        for line in archives.read(entry).decode('latin1').split():
            names.add(line.split(',')[-1])
    return sorted(names)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('game')
    p.add_argument('scene')
    p.add_argument('object', nargs='*')
    a = p.parse_args()
    archives = Archives(a.game)
    data = scene_dump.cine_stream(archives.read(archives.find('pc-w\\cinstream\\%s.mul' % a.scene)[0]))
    scene = scene_dump.read_header(data)
    values = next(iter(scene_dump.packets(scene, data)))
    unique, bone_ids = archives.scene_ids(a.scene)
    if a.object:
        found = models((a.game, a.object))
    else:
        names, workers = object_names(archives), min(8, os.cpu_count() or 1)
        with concurrent.futures.ProcessPoolExecutor(workers) as pool:
            found = [m for part in pool.map(models, [(a.game, names[i::workers]) for i in range(workers)]) for m in part]
    for i, actor in enumerate(scene['actors']):
        if actor['bones'] < 10:
            continue
        print('actor %d, %d bones' % (unique[actor['local_id']] if actor['local_id'] >= 0 else -1, actor['bones']))
        ranked = []
        for name, bones, ids in found:
            result = fit(scene, bone_ids[i], i, values, bones, ids)
            if result:
                ranked.append((result, name))
        ranked.sort(key=lambda r: (r[0][0] - r[0][2], r[0][1]))
        for (off, total, shared, worst), name in ranked[:None if a.object else 3]:
            print('  %-32s %3d off of %3d shared, sum %7.1f, worst %s' % (name, off, shared, total, worst))
    return 0


if __name__ == '__main__':
    try:
        sys.exit(main())
    except Bad as e:
        sys.exit('error: %s' % e)
