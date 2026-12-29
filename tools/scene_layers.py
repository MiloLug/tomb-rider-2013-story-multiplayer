"""Tells which pieces (stream layers) of its level a scene was made for. The game files are only read.

scene_layers.py <game folder> <scene name>             for example archer_intro
scene_layers.py <game folder> <level>:<scene number>   for example mountain_climb:0
scene_layers.py <game folder> <level> --level          one line for each scene of the level
    --mask    print only the best state's layers and those of the actors it leaves out, as four hexadecimal words (bit = layer + 1),
              then 1 if Lara acts in the scene, else 0. With --level one such line for each scene, after its unit
              and number; all words are 0 when no actor stands in a layer that can be switched

A level holds states, one per part of the story, and each switches layers on and off. The states that have the layers
of all the scene's actors on are listed, best first: of equal ones first that with the actors of the scenes that share an
actor with this one, then that with the fewest switches. Conditions inside a state are not evaluated: a layer that is
switched both ways is marked with "?" and counts as on.
"""
import argparse, collections, sys

from scene_dump import cine_stream, read_header
from tr_files import DATA, Archives, Bad, need

SCENE_COUNT, SCENES = 0x74, 0x80  # of the unit data, like the next four
LAYERS, LAYER_COUNT, STATES, STATE_COUNT = 0xDAC, 0xDB4, 0xDBC, 0xDC0
STREAM_LAYER_NODE, SCENE_NODE, DEBUG_NODE, START_NODE = 425, 40, 51, 325
UNIT_NUMBER, LEVEL_DATA = 0x18, 0x2C  # of the level's main resource; the second is a pair: unit data, placed data


class Graph:
    """A script: kinds and values (their place in the resource, or None) by node; edges (from, to, output, input), -1 is outside.
    Nodes that the developers switched off keep their kind and have no edges: the game does not make them, or the start of a
    script does not send its signal."""
    def __init__(self, r, at):
        nodes, edges = r.read('2I', at)
        first, edge = r.pointers.get(at + 8), r.pointers.get(at + 12)
        self.at = at
        self.kinds = [r.read('h', first + 16 * i)[0] for i in range(nodes)]
        self.values = [r.pointers.get(first + 16 * i + 4) for i in range(nodes)]
        on = [r.read('I', first + 16 * i + 8)[0] and not (self.kinds[i] == START_NODE and self.values[i] is not None and r.read('B', self.values[i] + 1)[0])
              for i in range(nodes)]
        self.edges = [e for e in (r.read('4h', edge + 8 * i) for i in range(edges if edge is not None else 0))
                      if all(n < 0 or n < nodes and on[n] for n in e[:2])]


def graphs(r):
    for at in r.pointers:
        if at < 8 or at + 4 not in r.pointers:
            continue
        nodes, edges = r.read('2I', at - 8)
        first, edge = r.pointers[at], r.pointers[at + 4]
        if not (0 < nodes < 3000 and 0 < edges < 8000) or first + 16 * nodes > len(r.data) or edge + 8 * edges > len(r.data):
            continue
        g = Graph(r, at - 8)
        if all(0 <= kind < 900 for kind in g.kinds):
            yield g


class Level:
    def __init__(self, archives, name):
        main, entries = archives.main('pc-w\\%s.drm' % name)
        parts = [entries.get((ref >> 24, ref & 0xFFFFFF)) for ref in main.read('2I', LEVEL_DATA)]
        need(all(parts), 'no level data in ' + name)
        self.unit, self.placed = (archives.resource(part) for part in parts)
        self.archives, self.entries, self.casts = archives, entries, None
        self.number = main.read('i', UNIT_NUMBER)[0]
        r = self.unit
        self.layers = [self.text(r.pointers.get(r.pointers[LAYERS] + 0x18 * i)) for i in range(r.read('I', LAYER_COUNT)[0])]
        self.states = []
        for i in range(r.read('I', STATE_COUNT)[0]):
            at = r.pointers[STATES] + 8 * i
            self.states.append((r.read('i', at)[0], self.switches(r.pointers.get(at + 4))))

        first = r.pointers[LAYERS]
        self.always = {i for i in range(len(self.layers)) if r.read('B', first + 0x18 * i + 4)[0]}

    def text(self, at):
        return self.unit.data[at:self.unit.data.index(b'\0', at)].decode('latin1') if at is not None else ''

    def switches(self, graph):
        """[(unit, layer, input)] in the order of the graph's edges: input 0 on, 1 off, 3 load, 4 unload, 5 hide"""
        g = Graph(self.unit, graph) if graph is not None else None
        return [self.unit.read('H2xi', g.values[to]) + (socket,) for _, to, _, socket in g.edges if to >= 0 and g.kinds[to] == STREAM_LAYER_NODE] if g else []

    def started_scenes(self):
        """{(unit, scene number)} the level's scripts can start, other than from the developers' menu"""
        out = set()
        for (kind, _), entry in self.entries.items():
            if kind == DATA:
                for scene in scene_nodes(self.archives.resource(entry)):
                    out.add(scene)
        return out

    def partners(self, name, actors):
        """The actors of the level's other scenes that share one with this scene: they belong to one part of the story"""
        if self.casts is None:
            self.casts = {}
            for other in filter(None, self.scenes()):
                try:
                    self.casts[other] = cast(self.archives, other)[2]
                except Bad:
                    pass
        return {number for other, its in self.casts.items() if other != name and its & actors for number in its}

    def scenes(self):
        r = self.unit
        return [self.text(r.pointers.get(r.pointers[SCENES] + 4 * i)).lower() for i in range(r.read('I', SCENE_COUNT)[0])] if SCENES in r.pointers else []

    def layers_of(self, state, unit):
        """{layer: 'on' | 'off' | '?'} after the state's parents and the state itself"""
        chain, seen = [], set()
        while state >= 0 and state not in seen and state < len(self.states):
            seen.add(state)
            chain.append(state)
            state = self.states[state][0]
        out = {layer: 'on' for layer in self.always}
        for s in reversed(chain):
            ways = {}
            for u, layer, socket in self.states[s][1]:
                if u == unit and 0 <= layer < len(self.layers) and socket in (0, 1, 5):
                    ways.setdefault(layer, set()).add('on' if socket == 0 else 'off')
            for layer, w in ways.items():
                out[layer] = w.pop() if len(w) == 1 else '?'
        return out

    def objects(self):
        """{unique id: (object number, layer)} of everything placed in the level"""
        r, out = self.placed, {}
        for i in range(r.read('I', 0x14)[0]):
            intro = r.pointers.get(r.pointers[0x18] + 4 * i)
            if intro is not None:
                out[r.read('I', intro + 0x58)[0]] = r.read('H', intro + 0x50)[0], r.read('i', intro + 0xB8)[0]
        return out


def scene_nodes(r):
    """(unit, scene number) of every scene in a script graph of the resource, unless only a debug menu entry leads to the nodes that use it"""
    for g in graphs(r):
        links = [(start, to) for start, to, _, _ in g.edges]
        for i, kind in enumerate(g.kinds):
            if kind != SCENE_NODE or g.values[i] is None:
                continue
            before, todo = set(), {to for start, to in links if start == i}
            while todo:
                node = todo.pop()
                new = {start for start, to in links if to == node} - before - {i}
                before |= new
                todo |= new
            if any(n < 0 or g.kinds[n] not in (SCENE_NODE, DEBUG_NODE) for n in before):
                number, unit = r.read('IH', g.values[i])
                yield unit, number


def cast(archives, name):
    """(the scene's header, its unit, {unique id of each placed actor})"""
    scene = read_header(cine_stream(archives.read(archives.find('pc-w\\cinstream\\%s.mul' % name)[0])))
    unique = archives.scene_ids(name)[0]
    return scene, unique[scene['unit']], {unique[a['local_id']] for a in scene['actors'] if a['local_id'] >= 0}


def fit(archives, name, level=None):
    """(level, unit, {actor: layer or None}, best states as (actor layers on, number or -1 in a level without states, {layer: how}), actor layers, Lara acts)"""
    scene, unit, actors = cast(archives, name)
    level = level or Level(archives, scene['name'])
    placed = level.objects()
    where = {number: placed[number][1] if number in placed else None for number in actors}
    wanted = {layer for layer in where.values() if layer is not None and layer >= 0}
    partners = {placed[number][1] for number in level.partners(name, actors) if number in placed}
    ranked, also = [], collections.Counter()
    for i in range(len(level.states)):
        now = level.layers_of(i, unit)
        ranked.append((sum(now.get(layer, 'off') != 'off' for layer in wanted), i, now))
        also[i] = sum(now.get(layer, 'off') != 'off' for layer in partners)
    if not level.states:
        ranked.append((len(wanted & level.always), -1, dict.fromkeys(level.always, 'on')))
    ranked.sort(key=lambda r: (-r[0], -also[r[1]], len(level.states[r[1]][1]) if level.states else 0, r[1]))
    return level, unit, where, [r for r in ranked if r[0] == ranked[0][0]], wanted, any(a['local_id'] == -1 for a in scene['actors'])


def on(state):
    return sorted(layer for layer, how in state[2].items() if how != 'off')


def mask(state, wanted):
    bits = 1
    for layer in wanted.union(on(state)):
        bits |= 1 << layer + 1
    return ' '.join('%08x' % (bits >> 32 * i & 0xFFFFFFFF) for i in range(4))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('game')
    parser.add_argument('scene')
    parser.add_argument('--mask', action='store_true')
    parser.add_argument('--level', action='store_true')
    args = parser.parse_args()
    archives, level, name = Archives(args.game), None, args.scene
    if args.level:
        level = Level(archives, name)
        for number, name in enumerate(level.scenes()):
            try:
                _, unit, where, best, wanted, lara = fit(archives, name, level)
                if args.mask:
                    need(unit == level.number, 'the scene is made for unit %d' % unit)
                    print(level.number, number, mask(best[0], wanted) if wanted - level.always else '0 0 0 0', int(lara))
                    continue
                away = sum(layer is None for layer in where.values())
                print('%3d %-32s %d actors, %d from another level, %d of %d actor layers in state %s' % (
                    number, name, len(where), away, best[0][0], len(wanted), ', '.join(str(b[1]) for b in best[:6]) or '-'))
            except Bad as e:
                print('%3d %-32s not read: %s' % (number, name, e), file=sys.stderr if args.mask else sys.stdout)
        return
    if ':' in name:
        place, number = name.split(':')
        level = Level(archives, place)
        names = level.scenes()
        need(int(number) < len(names), 'no such scene')
        name = names[int(number)]
    level, unit, where, best, wanted, lara = fit(archives, name, level)
    if args.mask:
        print(mask(best[0], wanted), int(lara))
        return
    print('%s: unit %d' % (name, unit))
    for actor, layer in sorted(where.items()):
        print('  actor %d: %s' % (actor, 'not placed in this level' if layer is None else 'layer %d %s' % (layer, level.layers[layer] if layer >= 0 else 'default')))
    for state in best:
        name = 'state %d (after %d)' % (state[1], level.states[state[1]][0]) if level.states else 'no states'
        print('%s, %d of %d actor layers:' % (name, state[0], len(wanted)))
        print('   ', ' '.join('%d:%s%s' % (k, level.layers[k], '?' if state[2][k] == '?' else '') for k in on(state)))


if __name__ == '__main__':
    try:
        main()
    except Bad as e:
        sys.exit('error: %s' % e)
