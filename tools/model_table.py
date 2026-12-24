"""Writes src/core/model_table.inc: where the joints of every human model lie. The game files are only read.

model_table.py <game folder>            writes the file
model_table.py <game folder> --check    compares it with the game's files instead; exit 1 when they differ

Per human object: its number and its default model's skeleton. Per joint: bone id, the parent's bone id, and the place
relative to the parent. The parent is -1 where scene_fit.py compares no place: at the root and directly below it.
"""
import argparse, os, sys

import scene_fit
from tr_files import Archives, Bad, need

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'src', 'core', 'model_table.inc')
HUMAN = {17, 30, 31, 32, 113, 138}  # head, spine, a finger of each hand; the wolves have the first four too


def skeleton(bones, ids):
    out = []
    for i, bone in sorted(ids.items()):
        parent = bones[i][1]
        out.append((bone, ids.get(parent, -1) if parent >= 1 else -1, *(round(v, 3) + 0.0 for v in bones[i][0])))
    return tuple(out)


def table(game):
    skeletons, objects = {}, []
    for number, _, bones, ids in sorted(scene_fit.models(game, Archives(game).object_names())):
        if HUMAN <= set(ids.values()):
            objects.append((number, skeletons.setdefault(skeleton(bones, ids), len(skeletons))))
    need(objects, 'no human models found')
    out = ['// Written by tools/model_table.py from the game\'s files. Places are in game units, relative to the parent.',
           '// clang-format off', 'inline constexpr ModelJoint kModelJoints[] = {  // bone, parent bone, place']
    ranges, first = [], 0
    for joints in skeletons:
        out += ['{%d,%d,{%sf,%sf,%sf}},' % joint for joint in joints]
        ranges.append((first, len(joints)))
        first += len(joints)
    out += ['};', 'inline constexpr ModelSkeleton kModelSkeletons[] = {  // first joint, count']
    out += ['{%d,%d},' % r for r in ranges]
    out += ['};', 'inline constexpr ModelObject kModelObjects[] = {  // object number, skeleton; ascending']
    out += ['{%d,%d},' % o for o in objects]
    out += ['};', '// clang-format on', '']
    return '\n'.join(out), len(objects), len(skeletons), first


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('game')
    p.add_argument('--check', action='store_true')
    a = p.parse_args()
    text, *counts = table(a.game)
    print('%d objects, %d skeletons, %d joints' % tuple(counts))
    if a.check:
        with open(OUT, encoding='ascii') as f:
            need(f.read() == text, 'model_table.inc differs from the game files')
        return 0
    with open(OUT, 'w', encoding='ascii', newline='\n') as f:
        f.write(text)
    return 0


if __name__ == '__main__':
    try:
        sys.exit(main())
    except Bad as e:
        sys.exit('error: %s' % e)
