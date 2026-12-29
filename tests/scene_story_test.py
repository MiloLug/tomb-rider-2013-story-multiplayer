"""The rules of tools/scene_story.py on made-up levels: python tests/scene_story_test.py"""
import os, struct, sys, unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'tools'))
import scene_story as story
from tr_files import Resource


class Script:
    def __init__(self, kinds, edges):
        self.at, self.kinds, self.edges, self.values = 0, kinds, edges, [None] * len(kinds)


class Made:
    """States as {number: layers shown}; checkpoints as {id: (state, x)}; objects as {id: (x, layer)}"""
    def __init__(self, states, checkpoints, objects=(), parents=None):
        self.kept, self.checkpoints = states, {c: s for c, (s, _) in checkpoints.items()}
        self.where = {c: ((x, 0, 0), -1) for c, (_, x) in checkpoints.items()}
        self.where.update({o: ((x, 0, 0), layer) for o, (x, layer) in dict(objects).items()})
        self.states = [((parents or {}).get(s, -1), []) for s in states]
        self.age = lambda s: story.Story.age(self, s)

    def shown(self, state):
        return frozenset(self.kept[state])


LEVEL = Made({0: {1}, 1: {2}, 2: {2}}, {10: (0, 0), 11: (1, 100), 12: (2, 200)}, {5: (190, -1), 6: (0, 1)})


class Places(unittest.TestCase):
    def test_a_piece_whose_last_switch_is_surely_off_is_not_shown(self):
        level = Made({}, {})
        level.number, level.layers_of, level.sure = 7, lambda *_: {1: 'both', 2: 'both', 3: 'off'}, lambda _: {(7, 1): False, (8, 2): False}
        self.assertEqual(story.Story.shown(level, 0), {2})

    def test_an_event_of_a_checkpoint_decides(self):
        how, tries = story.place(LEVEL, [(5, {10}, {10})], {2})
        self.assertEqual((how, tries[0]), ('direct', (10, 0)))
        self.assertEqual([c for c, _ in tries], [10, 12, 11])  # its state lacks the actor's piece, so others follow

    def test_the_pieces_are_the_same_in_all_that_fit(self):
        self.assertEqual(story.place(LEVEL, [(5, set(), set())], {2}), ('same', [(12, 0), (11, 0)]))

    def test_the_script_deals_with_one_state(self):
        self.assertEqual(story.place(LEVEL, [(5, set(), {10})], set()), ('named', [(10, 0)]))

    def test_nothing_tells_the_states_apart(self):
        self.assertEqual(story.place(LEVEL, [(5, set(), set())], set())[0], 'guessed')

    def test_the_piece_of_a_trigger_tells_them_apart(self):
        self.assertEqual(story.place(LEVEL, [(5, {6}, {6})], set()), ('same', [(10, 0)]))

    def test_no_state_has_all_actors(self):
        self.assertEqual(story.place(LEVEL, [(5, set(), set())], {2, 9})[0], 'part')

    def test_a_level_without_checkpoints(self):
        self.assertEqual(story.place(Made({}, {}), [], set()), ('none', []))

    def test_each_script_has_its_turn(self):
        self.assertEqual({i for _, i in story.place(LEVEL, [(5, {10}, {10}), (6, set(), set())], set())[1]}, {0, 1})

    def test_no_script(self):
        self.assertEqual(story.place(LEVEL, [], {1}), ('same', [(10, 0)]))


class Others(unittest.TestCase):
    def test_the_most_different_on_each_side(self):
        level = Made({0: {1, 2, 3}, 1: {4}, 2: {4, 5}, 3: {4, 5, 6}}, {10: (0, 0), 11: (1, 0), 12: (2, 0), 13: (3, 0)})
        self.assertEqual(sorted(story.others(level, 11)), [(10, 'before', 4), (13, 'after', 2)])

    def test_the_order_goes_by_the_parents(self):
        level = Made({0: {1}, 1: {2}}, {10: (0, 0), 11: (1, 0)}, parents={0: 1})
        self.assertEqual(story.others(level, 10), [(11, 'before', 2)])

    def test_a_state_with_the_same_pieces_is_no_other(self):
        self.assertEqual([c for c, _, _ in story.others(LEVEL, 12)], [10])


class SwitchedOff(unittest.TestCase):
    def test_a_node_the_game_does_not_make_has_no_edges(self):
        nodes = struct.pack('<hhIII', 325, 0, 0, 1, 0) + struct.pack('<hhIII', 425, 0, 0, 0, 0) + struct.pack('<hhIII', 425, 0, 0, 1, 0)
        edges = struct.pack('<4h', 0, 1, 0, 0) + struct.pack('<4h', 0, 2, 0, 0) + struct.pack('<4h', 0, 9, 0, 0)
        made = Resource(struct.pack('<4I', 3, 3, 0, 0) + nodes + edges, 0)
        made.pointers = {8: 16, 12: 16 + len(nodes)}
        self.assertEqual([tuple(e) for e in story.Graph(made, 0).edges], [(0, 2, 0, 0)])

    def test_a_start_that_is_told_to_send_nothing_has_no_edges(self):
        nodes = b''.join(struct.pack('<hhIII', kind, 0, 0, 1, 0) for kind in (325, 325, 425))
        edges = struct.pack('<4h', 0, 2, 0, 0) + struct.pack('<4h', 1, 2, 0, 0)
        made = Resource(struct.pack('<4I', 3, 2, 0, 0) + nodes + edges + bytes((0, 1, 0, 0)) + bytes((1, 0, 0, 0)), 0)
        made.pointers = {8: 16, 12: 64, 20: 80, 36: 84}
        self.assertEqual([tuple(e) for e in story.Graph(made, 0).edges], [(1, 2, 0, 0)])


class Events(unittest.TestCase):
    ANY, ONCE, PLACE = 203, 211, 100
    G = Script([story.CALL_NODE, ANY, PLACE, ONCE, story.SCENE_NODE, ANY, story.DEBUG_NODE],
               [(1, 0, 4, story.PLAY_INPUT), (2, 1, 0, 0), (3, 2, 1, 0), (4, 0, 0, 0), (5, 0, 0, 1), (6, 1, 0, 1), (0, 3, 0, 0)])

    def test_farthest_first_and_only_what_carries_no_data(self):
        self.assertEqual(story.events(self.G, story.back(self.G, 0)), [(3, 1, 2), (1, 4, 0)])

    def test_a_loop_ends(self):
        g = Script([story.CALL_NODE, self.ANY, self.ANY], [(1, 0, 0, story.PLAY_INPUT), (2, 1, 0, 0), (1, 2, 0, 0)])
        self.assertEqual(story.events(g, story.back(g, 0)), [(2, 0, 1), (1, 0, 0)])

    def test_what_waits_for_somebody_comes_last(self):
        g = Script([story.CALL_NODE, self.ANY, story.WAITS[0], self.ANY], [(1, 0, 0, story.PLAY_INPUT), (2, 1, 0, 0), (3, 2, 0, 0)])
        self.assertEqual(story.events(g, story.back(g, 0)), [(3, 0, 2), (1, 0, 0), (2, 0, 1)])

    def test_the_output_that_also_changes_looks(self):
        look = 110
        g = Script([story.CALL_NODE, self.ANY, self.PLACE, self.ANY, look, 91],
                   [(1, 0, 0, story.PLAY_INPUT), (2, 1, 0, 0), (3, 1, 0, 0), (5, 2, 0, 0), (5, 3, 22, 0), (5, 4, 22, 6)])
        chain = story.back(g, 0)
        self.assertEqual(story.events(g, chain)[0], (5, 0, 2))
        self.assertEqual(story.events(g, chain, {4})[0], (5, 22, 3))

    def test_words(self):
        self.assertEqual(story.words({-1, 30, 31}), '80000001 00000001 00000000 00000000')


if __name__ == '__main__':
    unittest.main()
