"""Which object's model was a scene's actor animated for? Compares joint places, matched by bone id. Read-only.

scene_fit.py <game folder> <scene name> [object name ...]
    For every actor with 10 bones or more: the objects whose skeleton is nearest to the places in the scene's first
    frame, or how far the named objects are.

"off" counts the joints that the scene puts more than 0.5 units from the model's own place. "left" counts the model's
joints that the scene does not hold and the game does not move, "lacks" the scene's joints that the model does not
have. The right model has few off. A wrong one, in particular another character's face, has dozens, and the face looks
deformed in the game.
"""
import argparse, collections, concurrent.futures, math, os, sys

import scene_dump
from tr_files import Archives, Bad, Missing, need

NEAR = 0.5
BY_GAME = 50.0  # farther than this from its parent, a bone is moved freely by the scene (hips, props), not a joint
LIMIT = 50      # halfway between the worst right model (34 off) and the only wrong one (67), over all scenes
HELD = 0.9      # what a replacement must share, of its joints and of the scene's: with few shared, few can be off

Fit = collections.namedtuple('Fit', 'off left lacks total shared worst')


def fit(scene, ids, actor, values, bones, model_ids):
    """How the model's joints lie in the scene's first frame, or None when the two share no bone."""
    if ids and ids[0] < 0:  # then the game matches by position in the list
        ids, model_ids = range(len(ids)), {i: i for i in range(len(bones))}
    number = {bone: i for i, bone in enumerate(ids)}
    shared = [i for i in model_ids if model_ids[i] in number]
    if not shared:
        return None
    far = []
    for i in shared:
        parent = bones[i][1]
        if parent < 1 or model_ids.get(parent) not in number:
            continue
        place = scene_dump.bone(scene, values, actor, number[model_ids[i]])[6:9]
        rest = scene['actors'][actor]['rest'][number[model_ids[parent]]]
        turned = [sum(rest[4 * c + r] * place[c] for c in range(3)) for r in range(3)]
        distance = math.dist(turned, bones[i][0])
        if distance < BY_GAME:
            far.append((round(distance, 1), distance > NEAR, model_ids[i]))
    far.sort(reverse=True)
    return Fit(sum(f[1] for f in far), len(model_ids) - len(shared), len(number) - len(shared), round(sum(f[0] for f in far), 1), len(shared),
               [(f[0], f[2]) for f in far[:4]])


def order(candidate, placed=()):
    """Sorts (object number, Fit, ...): what replaces a model that does not fit comes first."""
    number, f = candidate[:2]
    return f.shared < HELD * (f.shared + max(f.left, f.lacks)), f.off, number not in placed, number


def read_models(job):
    game, objects = job
    archives, out = Archives(game), []
    for number, name in objects:
        try:
            found = archives.model(name)
        except Missing:
            continue  # listed, but not on the disc
        if found and len(found[0][1]) >= 10:
            out.append((number, name, *found[0][1:]))
    return out


def models(game, objects):
    """[(number, name, bones, ids)] of the objects {number: name} whose default model has 10 bones or more"""
    objects, workers = list(objects.items()), min(8, os.cpu_count() or 1)
    if len(objects) < 50:
        return read_models((game, objects))
    with concurrent.futures.ProcessPoolExecutor(workers) as pool:
        return [m for part in pool.map(read_models, [(game, objects[i::workers]) for i in range(workers)]) for m in part]


def first_frame(archives, name):
    """(scene, channel values of the first frame, unique ids by local id, [bone ids of each actor])"""
    data = scene_dump.cine_stream(archives.read(archives.find('pc-w\\cinstream\\%s.mul' % name)[0]))
    scene = scene_dump.read_header(data)
    return scene, next(iter(scene_dump.packets(scene, data)), None), *archives.scene_ids(name)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('game')
    p.add_argument('scene')
    p.add_argument('object', nargs='*')
    a = p.parse_args()
    archives = Archives(a.game)
    scene, values, unique, bone_ids = first_frame(archives, a.scene)
    objects = archives.object_names()
    if a.object:
        need(set(a.object) <= set(objects.values()), 'no such object')
        objects = {number: name for number, name in objects.items() if name in a.object}
    found = models(a.game, objects)
    for i, actor in enumerate(scene['actors']):
        if actor['bones'] < 10:
            continue
        print('actor %d, %d bones' % (unique[actor['local_id']] if actor['local_id'] >= 0 else -1, actor['bones']))
        ranked = [(number, f, name) for number, name, bones, ids in found if (f := fit(scene, bone_ids[i], i, values, bones, ids))]
        ranked.sort(key=order)
        for number, f, name in ranked[:None if a.object else 3]:
            print('  %4d %-32s %3d off, %3d left, lacks %3d, %3d shared, sum %7.1f, worst %s' % (number, name, *f[:3], f.shared, f.total, f.worst))
    return 0


if __name__ == '__main__':
    try:
        sys.exit(main())
    except Bad as e:
        sys.exit('error: %s' % e)
