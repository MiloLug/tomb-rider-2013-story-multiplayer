"""Tells which pieces (stream layers) of its level a scene was made for. The game files are only read.

scene_layers.py <game folder> <scene name>             for example archer_intro
scene_layers.py <game folder> <level>:<scene number>   for example mountain_climb:0
scene_layers.py <game folder> <level> --level          one line for each scene of the level
    --mask    print only the best state's layers, as four hexadecimal words (bit = layer + 1),
              then 1 if Lara acts in the scene, else 0

A level holds states, one per part of the story, and each switches layers on and off. The states that have the layers
of all the scene's actors on are listed, best first. Conditions inside a state are not evaluated: a layer that is
switched both ways is marked with "?" and counts as on.
"""
import argparse, sys

from scene_dump import cine_stream, read_header
from tr_files import Archives, Bad, need

SCENE_COUNT, SCENES = 0x74, 0x80  # of the unit data, like the next four
LAYERS, LAYER_COUNT, STATES, STATE_COUNT = 0xDAC, 0xDB4, 0xDBC, 0xDC0
STREAM_LAYER_NODE = 425
DATA = 7


class Level:
    def __init__(self, archives, name):
        self.unit = self.placed = None
        for entry in sorted(archives.drm('pc-w\\%s.drm' % name), reverse=True):
            if entry[1] != DATA or entry[0] < STATE_COUNT + 4:
                continue
            r = archives.resource(entry)
            p = r.pointers
            if self.placed is None and 0x18 in p and 0xB4 in p:
                self.placed = r
            elif LAYERS in p and STATES in p and 0 < r.read('I', LAYER_COUNT)[0] < 128:
                self.unit = r
                break
        need(self.unit and self.placed, 'no layer list in level ' + name)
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
        r, out = self.unit, []
        if graph is None:
            return out
        nodes, edges = r.read('2I', graph)
        first, edge = r.pointers.get(graph + 8), r.pointers.get(graph + 12)
        for i in range(edges if edge is not None else 0):
            _, to, _, socket = r.read('4h', edge + 8 * i)
            if 0 <= to < nodes and r.read('h', first + 16 * to)[0] == STREAM_LAYER_NODE:
                unit, layer = r.read('H2xi', r.pointers[first + 16 * to + 4])
                out.append((unit, layer, socket))
        return out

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

    def actor_layers(self, ids):
        r, out = self.placed, {}
        for i in range(r.read('I', 0x14)[0]):
            intro = r.pointers.get(r.pointers[0x18] + 4 * i)
            if intro is not None and r.read('I', intro + 0x58)[0] in ids:
                out[r.read('I', intro + 0x58)[0]] = r.read('i', intro + 0xB8)[0]
        return out


def fit(archives, name, level=None):
    """(level, unit, {actor: layer or None}, best states as (actor layers on, number, {layer: how}), actor layers, Lara acts)"""
    scene = read_header(cine_stream(archives.read(archives.find('pc-w\\cinstream\\%s.mul' % name)[0])))
    level = level or Level(archives, scene['name'])
    unique = archives.scene_ids(name)[0]
    unit = unique[scene['unit']]
    where = {unique[a['local_id']]: None for a in scene['actors'] if a['local_id'] >= 0}
    where.update(level.actor_layers(set(where)))
    wanted = {layer for layer in where.values() if layer is not None and layer >= 0}
    ranked = []
    for i in range(len(level.states)):
        now = level.layers_of(i, unit)
        ranked.append((sum(now.get(layer, 'off') != 'off' for layer in wanted), i, now))
    ranked.sort(key=lambda r: (-r[0], len(level.states[r[1]][1]), r[1]))
    return level, unit, where, [r for r in ranked if r[0] == ranked[0][0]], wanted, any(a['local_id'] == -1 for a in scene['actors'])


def on(state):
    return sorted(layer for layer, how in state[2].items() if how != 'off')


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
                _, _, where, best, wanted, _ = fit(archives, name, level)
                away = sum(layer is None for layer in where.values())
                print('%3d %-32s %d actors, %d from another level, %d of %d actor layers in state %s' % (
                    number, name, len(where), away, best[0][0] if best else 0, len(wanted), ', '.join(str(b[1]) for b in best[:6]) or '-'))
            except Bad as e:
                print('%3d %-32s not read: %s' % (number, name, e))
        return
    if ':' in name:
        place, number = name.split(':')
        level = Level(archives, place)
        names = level.scenes()
        need(int(number) < len(names), 'no such scene')
        name = names[int(number)]
    level, unit, where, best, wanted, lara = fit(archives, name, level)
    if args.mask:
        bits = 1
        for layer in on(best[0]) if best else ():
            bits |= 1 << layer + 1
        print(' '.join('%08x' % (bits >> 32 * i & 0xFFFFFFFF) for i in range(4)), int(lara))
        return
    print('%s: unit %d' % (name, unit))
    for actor, layer in sorted(where.items()):
        print('  actor %d: %s' % (actor, 'not placed in this level' if layer is None else 'layer %d %s' % (layer, level.layers[layer] if layer >= 0 else 'default')))
    for state in best:
        print('state %d (after %d), %d of %d actor layers:' % (state[1], level.states[state[1]][0], state[0], len(wanted)))
        print('   ', ' '.join('%d:%s%s' % (k, level.layers[k], '?' if state[2][k] == '?' else '') for k in on(state)))


if __name__ == '__main__':
    try:
        main()
    except Bad as e:
        sys.exit('error: %s' % e)
