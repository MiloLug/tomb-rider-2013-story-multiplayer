"""Tells where in the story of its level each scene belongs, and which events of the level's script lead to it. Read-only.

scene_story.py <game folder> <level> [<level> ...]    the list the self-test reads, one line for each fact:
    scene <unit> <scene> <Lara acts: 1 or 0> <how the state was found> <level>
    try <checkpoint> <script object> <node>:<output>:<next node>[p] ...   where to start and what to fire, best first, up to three;
                                                           p: the event comes from the player
    actors <4 words>                                       pieces its actors stand in (bit = layer + 1)
    items <type>:<object> ...                              things of her own that the scene puts in her hands
    looks <number>                                         nodes that change how one of its actors looks and are not on the first way
    other <checkpoint> <before | after> <pieces that differ>
    start <unit> <checkpoint> <other unit> <4 words on> <4 words off>   what the checkpoint's state surely switches

How the state was found: "direct", an event of the checkpoint leads to the scene; "named", the script that plays it deals
with checkpoints of one state only; "same", the pieces are the same in every
state that fits; "guessed", the nearest checkpoint of several states that fit; "part", no state shows all pieces of the
actors; "none", the level has no checkpoint. "try" names only the checkpoint when no script of the level plays the scene.
"""
import collections, math, sys

from scene_layers import DEBUG_NODE, SCENE_NODE, START_NODE, STREAM_LAYER_NODE, Graph, Level, cast, graphs
from tr_files import Archives, Bad

SUBGRAPH_NODE, CALL_NODE, PLAY_SCENE = 564, 565, 631
INSTANCE_NODES = 91, 191          # events of a placed object
PASS_NODE = 213
FIRED = {*range(203, 217), 529, 530, 531, *INSTANCE_NODES}  # logic, timers, events: they carry a signal and no data
WAITS = 141, 176                  # for a move of somebody, for somebody to live
PLAY_INPUT = 2
LOOKS = 110, 145, 146, 147, 148, 149, 150, 168  # nodes that change hidden parts, materials, model or clothes
BORN, HAS_ID, LARA = 133, 136, 154  # nodes that name an instance
SCRIPT, DATA_OF, PLACE, UNIQUE, LAYER = 0x80, 0x84, 0x10, 0x58, 0xB8  # of a placed object
CHECKPOINT_STATE = 28             # of a checkpoint's data
WORLD_GRAPH = 0xDC4
TRIES, EVENTS = 3, 12
# What a scene calls each thing Lara owns, the game's type of it, and the plainest object of that type.
THINGS = {-107: (17, 'g_walkie_talkie'), -106: (3, 'wp_climbing_axe'), -105: (8, 'g_torch'), -104: (1, 'wp_rifle'),
          -103: (0, 'wp_shotgun'), -102: (2, 'wp_pistol'), -101: (14, 'wp_bow')}


class Story(Level):
    def __init__(self, archives, name):
        super().__init__(archives, name)
        r, kinds = self.placed, {n for n, o in archives.object_names().items() if o.lower() in ('checkpoint', 'invis_checkpoint')}
        self.where, self.scripts, self.checkpoints = {}, {}, {}
        for i in range(r.read('I', 0x14)[0]):
            at = r.pointers.get(r.pointers[0x18] + 4 * i)
            if at is None:
                continue
            unique = r.read('I', at + UNIQUE)[0]
            self.where[unique] = r.read('3f', at + PLACE), r.read('i', at + LAYER)[0]
            if at + SCRIPT in r.pointers:
                self.scripts[r.pointers[at + SCRIPT]] = unique
            if r.read('H', at + 0x50)[0] in kinds and at + DATA_OF in r.pointers:
                self.checkpoints[unique] = r.read('i', r.pointers[at + DATA_OF] + CHECKPOINT_STATE)[0]

    def shown(self, state):
        """The layers of the level after a state; one that is switched both ways counts as on, unless its last word is surely off"""
        now = self.layers_of(state, self.number) if state >= 0 else dict.fromkeys(self.always, 'on')
        off = {layer for (unit, layer), on in (self.sure(state) if state >= 0 else {}).items() if unit == self.number and not on}
        return frozenset(layer for layer, how in now.items() if how != 'off') - off

    def sure(self, state):
        """{(unit, layer): on} for the switches that no condition of the state can keep from running"""
        graph = self.unit.pointers.get(self.state_at(state))
        return sure_switches(self.unit, graph) if graph is not None else {}

    def state_at(self, state):
        return self.unit.pointers[0xDBC] + 8 * state + 4 if state >= 0 else None

    def age(self, state):
        """Earlier states have the smaller one"""
        depth, seen = 0, set()
        while 0 <= state < len(self.states) and state not in seen:
            seen.add(state)
            if self.states[state][0] >= 0:
                depth += 1
            state = self.states[state][0]
        return depth

    def players(self):
        """{scene: [(graph, node)]} of this level's placed scripts"""
        out = collections.defaultdict(list)
        for g in graphs(self.placed):
            for node, kind in enumerate(g.kinds):
                if kind != CALL_NODE or g.values[node] is None or self.placed.read('I', g.values[node])[0] != PLAY_SCENE:
                    continue
                for start, to, _, _ in g.edges:
                    if to == node and start >= 0 and g.kinds[start] == SCENE_NODE:
                        number, unit = self.placed.read('IH', g.values[start])
                        out[unit, number].append((g, node))
        return out


def sure_switches(r, at):
    g, reached, out = Graph(r, at), set(), {}
    todo = [i for i, kind in enumerate(g.kinds) if kind == START_NODE]
    while todo:
        node = todo.pop()
        if node in reached:
            continue
        reached.add(node)
        for start, to, _, socket in g.edges:
            if start != node or to < 0:
                continue
            if g.kinds[to] == PASS_NODE:
                todo.append(to)
            elif g.kinds[to] == STREAM_LAYER_NODE and socket in (0, 1, 5):
                unit, layer = r.read('H2xi', g.values[to])
                out.setdefault((unit, layer), set()).add(socket == 0)
    return {key: ways.pop() for key, ways in out.items() if len(ways) == 1}


def back(g, play):
    """{node: (steps to the scene, output that leads there, the node behind it)}"""
    found, todo = {}, collections.deque((start, out, play, 1) for start, to, out, socket in g.edges if to == play and socket == PLAY_INPUT)
    while todo:
        node, out, behind, steps = todo.popleft()
        if node < 0 or node in found or node == play or g.kinds[node] in (DEBUG_NODE, SCENE_NODE):
            continue
        found[node] = steps, out, behind
        todo.extend((start, port, node, steps + 1) for start, to, port, _ in g.edges if to == node)
    return found


def looks(r, g, actors, lara):
    """The nodes that change how one of the scene's actors looks"""
    def names(node):
        if node < 0 or g.kinds[node] not in (BORN, HAS_ID, LARA):
            return False
        return lara if g.kinds[node] == LARA else g.values[node] is not None and r.read('I', g.values[node])[0] in actors
    return {to for start, to, _, _ in g.edges if to >= 0 and g.kinds[to] in LOOKS and names(start)}


def follow(g, fired):
    """The nodes that run when these outputs are sent, by themselves at the start of the level, or as an actor is born"""
    todo, reached = [n for n, kind in enumerate(g.kinds) if kind in (START_NODE, BORN)] + list(fired), set()
    while todo:
        node = todo.pop()
        for start, to, port, _ in g.edges:
            if start == node and to >= 0 and to not in reached and fired.get(node, port) == port:
                reached.add(to)
                if g.kinds[to] in FIRED and g.kinds[to] not in INSTANCE_NODES:
                    todo.append(to)
    return reached


def events(g, chain, changing=()):
    """[(node, output, next node)], farthest first. Of several outputs of a node that lead to the scene the one that also changes looks
    is taken: the shorter way would leave out what the story shows, such as a wound. What waits for somebody comes last, for the
    case that the events alone do not do."""
    fired = sorted((n for n in chain if g.kinds[n] in FIRED), key=lambda n: (-chain[n][0], n))[-EVENTS:]
    out = []
    waits = sorted((n for n in chain if g.kinds[n] in WAITS), key=lambda n: (-chain[n][0], n))
    for n in fired + waits:
        port, behind = chain[n][1:]
        count = collections.Counter(p for start, to, p, _ in g.edges if start == n and to in changing)
        ways = {p: to for start, to, p, _ in reversed(g.edges) if start == n and to in chain and chain[to][0] <= chain[n][0] and to != n}
        best = max(ways, key=lambda p: (count[p], p == port), default=port)
        out.append((n, port, behind) if best == port or count[best] <= count[port] else (n, best, ways[best]))
    return out


def named(r, g, nodes):
    """The placed objects whose events these nodes wait for"""
    return {r.read('I', g.values[n])[0] for n in nodes if g.kinds[n] in INSTANCE_NODES and g.values[n] is not None}


def place(level, ways, actors):
    """(how the state was found, [(checkpoint, way)]). ways: [(script object, objects whose events lead to the scene, all it
    names)]; actors: their layers"""
    if not level.checkpoints:
        return 'none', []
    shown = {c: level.shown(s) for c, s in level.checkpoints.items()}
    out, direct = [], set()
    for i, (owner, objects, _) in enumerate(ways):
        for c in sorted(({owner} | objects) & set(shown)):
            direct.add(c)
            out.append((c, i))
    most = max(len(actors & s) for s in shown.values())
    fit = [c for c in shown if len(actors & shown[c]) == most]
    also = {c: 0 for c in fit}
    for owner, objects, _ in ways:
        layers = {level.where[o][1] for o in objects | {owner} if o in level.where} - {-1}
        for c in fit:
            also[c] += len(layers & shown[c])
    fit = [c for c in fit if also[c] == max(also.values())]
    dealt = [c for c in fit if any(c in names for _, _, names in ways)]
    fit = dealt or fit
    near = []
    for i, (owner, _, _) in enumerate(ways or [(None, (), ())]):
        for c in fit:
            near.append((math.dist(level.where[owner][0], level.where[c][0]) if owner in level.where else 0, c, i))
    if direct:
        states = {shown[c] for c in direct}
        # A state can go by what the player did before, which a clean start does not know: then one that has the actors.
        if max(len(actors & s) for s in states) < most:
            states |= {shown[c] for c in fit}
        out += [(c, i) for _, c, i in sorted(near) if (c, i) not in out and shown[c] in states]
        return 'direct', turns(out)
    out = [(c, i) for _, c, i in sorted(near)]
    how = 'part' if most < len(actors) else 'guessed' if len({shown[c] for c in fit}) > 1 else 'named' if dealt else 'same'
    return how, turns(out)


def turns(tries):
    """The first few, one of each script before the second of any"""
    count, ranked = collections.Counter(), []
    for c, i in tries:
        ranked.append((count[i], len(ranked), c, i))
        count[i] += 1
    return [(c, i) for _, _, c, i in sorted(ranked)[:TRIES]]


def others(level, checkpoint):
    """[(checkpoint, 'before' | 'after', pieces that differ)], for each side the one that differs most"""
    here = level.checkpoints[checkpoint]
    chained = any(parent >= 0 for parent, _ in level.states)
    order = (lambda s: (level.age(s), s)) if chained else (lambda s: s)
    best = {}
    for c, s in sorted(level.checkpoints.items()):
        differ = len(level.shown(s) ^ level.shown(here))
        side = 'before' if order(s) < order(here) else 'after'
        if differ and differ > best.get(side, (0, 0))[0]:
            best[side] = differ, c
    return [(c, side, differ) for side, (differ, c) in best.items()]


def words(layers):
    bits = sum(1 << layer + 1 for layer in layers)
    return ' '.join('%08x' % (bits >> 32 * i & 0xFFFFFFFF) for i in range(4))


def tell(archives, name):
    level, used = Story(archives, name), set()
    players = level.players()
    placed = [g for g in graphs(level.placed) if g.at in level.scripts]
    numbers = {n: i for i, n in archives.object_names().items()}
    for number, scene in enumerate(level.scenes()):
        try:
            header, unit, actors = cast(archives, scene)
        except Bad as e:
            print('%s: not read: %s' % (scene, e), file=sys.stderr)
            continue
        layers = {level.where[a][1] for a in actors if a in level.where} - {-1}
        lara = any(a['local_id'] == -1 for a in header['actors'])
        ways = []
        for g, node in players.get((level.number, number), []):
            chain = back(g, node)
            if g.at in level.scripts and events(g, chain):
                ways.append((level.scripts[g.at], named(level.placed, g, chain), named(level.placed, g, range(len(g.kinds))),
                             [(*e, 'p' * (g.kinds[e[0]] in INSTANCE_NODES)) for e in events(g, chain, looks(level.placed, g, actors, lara))]))
        how, tries = place(level, [w[:3] for w in ways], layers)
        print('scene', level.number, number, int(lara), how, name)
        for c, i in tries:
            print('try', c, *([ways[i][0], *('%d:%d:%d%s' % e for e in ways[i][3])] if ways else []))
        print('actors', words(layers))
        if hers := {a['section'] for a in header['actors'] if a['local_id'] == -1} & set(THINGS):
            print('items', *('%d:%d' % (THINGS[t][0], numbers[THINGS[t][1]]) for t in sorted(hers)))
        way = {(ways[tries[0][1]][0], n): out for n, out, *_ in ways[tries[0][1]][3]} if ways and tries else {}
        left = sum(len(looks(level.placed, g, actors, False) - follow(g, {n: out for (o, n), out in way.items() if o == level.scripts[g.at]})) for g in placed)
        if left:
            print('looks', left)
        for c, side, differ in others(level, tries[0][0]) if tries else []:
            print('other', c, side, differ)
            used.add(c)
        used.update(c for c, _ in tries)
    world = level.unit.pointers.get(WORLD_GRAPH)
    for c in sorted(used):
        switches = sure_switches(level.unit, world) if world is not None else {}
        for key, on in level.sure(level.checkpoints[c]).items():
            switches[key] = on
        for unit in sorted({unit for unit, _ in switches}):
            print('start', level.number, c, unit, *(words(l for (u, l), on in switches.items() if u == unit and on == way) for way in (True, False)))


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    archives = Archives(sys.argv[1])
    for name in dict.fromkeys(sys.argv[2:]):
        tell(archives, name)


if __name__ == '__main__':
    try:
        main()
    except Bad as e:
        sys.exit('error: %s' % e)
