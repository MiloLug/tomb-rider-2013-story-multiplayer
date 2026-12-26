"""Checks every cutscene of the game: who acts in it, with which model, and among which level pieces. Read-only.

scene_check.py <game folder>                 one block per scene, then what is wrong, by cause
scene_check.py <game folder> --scene NAME    only this scene
scene_check.py <game folder> --rank [KEY]    one line per scene, the hardest first. KEY: actors (default), pieces,
                                             length, no-lara, split. The other keys, in this order, settle ties.

"off", "left" and "lacks" are explained in scene_fit.py. "split" means that no state of the level has the pieces of all
actors on. "unused": no level's script starts the scene, and it could not play, because an actor is placed in no level or
the level that lists it is not the one it was made for. Exit 1 when a scene or model could not be read, or when no object fits a placed actor.
"""
import argparse, collections, concurrent.futures, os, sys

import scene_dump, scene_fit, scene_layers
from tr_files import Archives, Bad, Missing

KEYS = ('actors', 'pieces', 'length', 'no-lara', 'split')
UNREAD, NO_FIT = 'could not be read', 'no object fits'
WRONG, LEFT = 'wrong model', 'joints the scene leaves alone'
NOWHERE, ELSEWHERE = 'placed in no level, so the game waits for it', 'placed in another level'

Placed = collections.namedtuple('Placed', 'level object layer')
Pieces = collections.namedtuple('Pieces', 'state found wanted on layers')
Found = collections.namedtuple('Found', 'level unit scenes placed pieces bad started')


def level_names(archives):
    names = set()
    for entry in archives.find('pc-w\\unitlist.txt'):
        names.update(line.split('\\')[-1].lower() for line in archives.read(entry).decode('latin1').split()[1:])
    return sorted(names)


def read_levels(job):
    game, names = job
    archives, out, missing = Archives(game), [], 0
    for name in names:
        try:
            level = scene_layers.Level(archives, name)
        except Missing:
            missing += 1
            continue
        pieces, bad = {}, {}
        for scene in filter(None, level.scenes()):
            try:
                _, _, _, best, wanted, _ = scene_layers.fit(archives, scene, level)
            except Bad as e:
                bad[scene] = str(e)
                continue
            pieces[scene] = Pieces(best[0][1], best[0][0], len(wanted), scene_layers.on(best[0]), level.layers)
        placed = {number: Placed(name, *where) for number, where in level.objects().items()}
        out.append(Found(name, level.number, level.scenes(), placed, pieces, bad, level.started_scenes()))
    return out, missing


class Checker:
    def __init__(self, game):
        self.archives = Archives(game)
        names, workers = level_names(self.archives), min(8, os.cpu_count() or 1)
        self.names = self.archives.object_names()
        with concurrent.futures.ProcessPoolExecutor(workers) as pool:
            parts = pool.map(read_levels, [(game, names[i::workers]) for i in range(workers)])
            self.models = scene_fit.models(game, self.names)
            parts = list(parts)
        self.levels = [level for found, _ in parts for level in found]
        self.missing = sum(missing for _, missing in parts)
        self.own = {number: (bones, ids) for number, _, bones, ids in self.models}
        self.placed = {number: where for level in self.levels for number, where in level.placed.items()}
        self.started = {scene for level in self.levels for scene in level.started}

    def scenes(self):
        """{name: [(level, number)]} in the order of the units"""
        out = {}
        for level in sorted(self.levels, key=lambda level: level.unit):
            for i, name in enumerate(level.scenes):
                if name:
                    out.setdefault(name, []).append((level, i))
        return out

    def check(self, name, listed):
        """What the scene holds, or None for one that has no actors"""
        scene, values, unique, bone_ids = scene_fit.first_frame(self.archives, name)
        if not scene['actors']:
            return None
        unit = unique[scene['unit']]
        level, number = next((at for at in listed if at[0].unit == unit), listed[0])
        if name in level.bad:
            raise Bad(level.bad[name])
        row = {'name': name, 'id': '%d:%d' % (level.unit, number), 'level': level.level, 'length': scene['frames'],
               'lara': any(a['local_id'] == -1 and a['section'] == -1 for a in scene['actors']),
               'hers': sum(a['local_id'] < 0 for a in scene['actors']), 'pieces': level.pieces[name], 'actors': []}
        here = {o.object for o in level.placed.values()}
        for i, actor in enumerate(scene['actors']):
            if actor['local_id'] < 0:
                continue
            uid = unique[actor['local_id']]
            where, own, use, wrong = self.placed.get(uid), None, None, []
            if where is None:
                wrong.append(NOWHERE)
            elif where.level != level.level:
                wrong.append(ELSEWHERE)
            if where and where.object in self.own:
                own = scene_fit.fit(scene, bone_ids[i], i, values, *self.own[where.object])
            judged = actor['bones'] >= 10
            if judged and where and own is None:
                wrong.append(UNREAD)
            if judged and (where is None or own and own.off > scene_fit.LIMIT):
                fits = ((n, scene_fit.fit(scene, bone_ids[i], i, values, bones, ids)) for n, _, bones, ids in self.models)
                use = min((f for f in fits if f[1]), key=lambda f: scene_fit.order(f, here), default=None)
                if use and (use[1].off > scene_fit.LIMIT or scene_fit.order(use)[0]):
                    use = None
                if where:
                    wrong.append(WRONG if use else NO_FIT)
            if judged and own and own.left:
                wrong.append(LEFT)
            row['actors'].append((uid, actor['bones'], where, own, use, wrong))
        row['unused'] = (level.unit, number) not in self.started and (level.unit != unit or any(NOWHERE in actor[-1] for actor in row['actors']))
        return row

    def named(self, number):
        return '%d %s' % (number, self.names.get(number, '?'))

    def describe(self, row, actor):
        uid, bones, where, own, use, wrong = actor
        layers = row['pieces'].layers
        text = 'actor %d, %d bones' % (uid, bones)
        if where:
            text += ', object ' + self.named(where.object)
        if where and where.level == row['level']:
            text += ', piece ' + (layers[where.layer] if 0 <= where.layer < len(layers) else 'default')
        elif where:
            text += ', level ' + where.level
        if bones < 10:
            text += ', fit not judged'
        elif own:
            text += ', %d off, %d left, lacks %d' % own[:3]
        elif not use:
            text += ', no object fits'
        if wrong:
            text += ': ' + ', '.join(wrong)
        if use:
            text += '; fits %s, %d off' % (self.named(use[0]), use[1].off)
        return text


def rank(row):
    p = row['pieces']
    return {'actors': len(row['actors']) + row['lara'], 'pieces': len(p.on), 'length': row['length'],
            'no-lara': not row['lara'], 'split': p.found < p.wanted}


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('game')
    p.add_argument('--scene')
    p.add_argument('--rank', nargs='?', const='actors', choices=KEYS)
    a = p.parse_args()
    checker = Checker(a.game)
    rows, bare, causes = [], [], collections.defaultdict(list)
    listed = checker.scenes()
    if a.scene and a.scene not in listed:
        raise Bad('no level lists a scene ' + a.scene)
    for name, places in listed.items():
        if a.scene in (None, name):
            try:
                row = checker.check(name, places)
            except Bad as e:
                causes[UNREAD].append('%s: %s' % (name, e))
                continue
            rows.append(row) if row else bare.append(name)
    if a.rank:
        order = [a.rank] + [k for k in KEYS if k != a.rank]
        rows.sort(key=lambda row: [-rank(row)[k] for k in order])
    judged = able = 0
    for row in rows:
        r, pieces = rank(row), row['pieces']
        marks = ('' if row['lara'] else ', no Lara') + (', split' if r['split'] else '') + (', unused' if row['unused'] else '')
        print('%-7s %-36s %-34s %2d actors, %2d pieces, %4d frames%s' % (
            row['id'], row['name'], row['level'], r['actors'], r['pieces'], row['length'], marks))
        if not a.rank:
            print('    state %s has the pieces of %d of %d' % (pieces.state if pieces.state >= 0 else '-', pieces.found, pieces.wanted))
        for actor in row['actors']:
            text = checker.describe(row, actor)
            if actor[1] >= 10 and actor[3]:
                judged += 1
                able += actor[3].shared > scene_fit.LIMIT
            if not a.rank:
                print('    ' + text)
            for cause in actor[-1]:
                causes[cause].append('%s %s: %s' % (row['id'], row['name'], text))
    print('\n%d scenes with actors, %d without (%s). %d models judged, %d of them have joints enough to fail' % (
        len(rows), len(bare), ', '.join(bare), judged, able))
    print('%d levels read, %d listed without a file. %d actors are Lara or what she holds, not checked' % (
        len(checker.levels), checker.missing, sum(row['hers'] for row in rows)))
    for cause in (UNREAD, NO_FIT, WRONG, LEFT, NOWHERE, ELSEWHERE):
        print('%s: %d' % (cause, len(causes[cause])))
        for text in causes[cause]:
            print('    ' + text)
    return 1 if causes[UNREAD] or causes[NO_FIT] else 0


if __name__ == '__main__':
    try:
        sys.exit(main())
    except Bad as e:
        sys.exit('error: %s' % e)
