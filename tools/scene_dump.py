"""Reads the game's cutscene streams from its archives. The game files are only read.

scene_dump.py <game folder>                 checks every scene that has actors and lists them
scene_dump.py <game folder> <scene name>    decodes one scene, for example bad_scavenger
    --out DIR   write <name>.json (actors, bone ids, first channels, rest rotations) and <name>.f32 there: all
                channels of every frame as floats. scene_pack.py turns the two back into a stream.
    --frames    with no name: also decode every frame, of one language version of each scene

Any size or channel number that does not add up stops the program with an error.
"""
import argparse, array, concurrent.futures, json, os, struct, sys

from tr_files import Archives, Bad, need

MUL_HEADER = 0x2000
OWN_SIZE = 1  # bone flag: the parent's scale does not reach it
NOT_RELATIVE = 2  # bone flag: the place is not relative to the parent


def cine_stream(mul):
    """The cutscene part of a stream file: its type 1 segments, joined."""
    parts, at = [], MUL_HEADER
    while at + 16 <= len(mul):
        kind, size = struct.unpack_from('<2I', mul, at)
        at += 16
        need(at + size <= len(mul), 'segment of %d bytes at %#x leaves the file' % (size, at))
        if kind == 1:
            parts.append(mul[at:at + size])
        at += (size + 15) & ~15
    return b''.join(parts)


class Reader:
    def __init__(self, data):
        self.data, self.at = data, 0

    def take(self, form):
        size = struct.calcsize('<' + form)
        need(self.at + size <= len(self.data), 'header is cut short')
        values = struct.unpack_from('<' + form, self.data, self.at)
        self.at += size
        return values if len(values) > 1 else values[0]


def read_header(data):
    r = Reader(data)
    tag, version, size = r.take('4sII')
    need(tag == b'ENIC', 'no scene tag')
    frames = r.take('I')
    name = r.take('64s').split(b'\0')[0].decode('latin1')
    unit, anchors = r.take('iI')
    need(anchors < 100, 'anchor count %d' % anchors)
    channels = []  # (first, count)
    scene = {'name': name, 'version': version, 'frames': frames, 'unit': unit, 'anchors': [], 'actors': []}
    for _ in range(anchors):
        area, marker, first = r.take('iiI')
        scene['anchors'].append({'area': area, 'marker': marker})
        channels.append((first, 9))
    for _ in range(r.take('I')):
        actor, section, bones, first = r.take('iiIi')
        need(bones < 2000, 'bone count %d' % bones)
        rest = [r.take('16f') for _ in range(bones)]
        channels.append((first, bones * 14 + 3))
        lights, light_first = r.take('Ii')
        need(lights < 100, 'light count %d' % lights)
        for _ in range(lights):
            r.take('6i')
        if lights:
            channels.append((light_first, lights * 10))
        custom, custom_first = r.take('Ii')
        need(custom < 10000, 'custom channel count %d' % custom)
        if custom:
            channels.append((custom_first, custom))
        scene['actors'].append({'local_id': actor, 'section': section, 'bones': bones, 'first': first, 'rest': rest})
    for _ in range(r.take('I')):
        channels.append((r.take('i'), 16))
    _, triggers = r.take('iI')
    need(triggers < 10000, 'trigger count %d' % triggers)
    for _ in range(triggers):
        r.take('i')
        channels.append((r.take('i'), 1))
    r.take('i')
    if r.at < size:
        for actor in scene['actors']:
            actor['end'] = r.take('6f')
            actor['end_unit'] = r.take('i')
    at = 0
    for first, count in sorted(channels):
        need(first == at, 'channel %d expected, the header says %d' % (at, first))
        at += count
    scene['channels'] = at
    scene['header_end'] = r.at
    need(abs((r.at - 12) - size) < 32, 'header is %d bytes, %d were read' % (size, r.at))
    return scene


def subtitles(scene, data):
    """The subtitle bytes of each frame. They end every packet, so the channels are walked first."""
    for _, text in walk(scene, data):
        yield text


def packets(scene, data):
    """Yields the channel values of each frame. The list is reused."""
    for values, _ in walk(scene, data):
        yield values


def walk(scene, data):
    """Yields the channel values and the subtitle of each frame."""
    at, count = scene['header_end'], scene['channels']
    values, held = [0.0] * count, set()
    due = {0: list(range(count))}
    index = 0
    while at + 8 <= len(data):
        size, frame = struct.unpack_from('<Ii', data, at)
        if frame == -1:
            break
        need(frame == index, 'frame %d expected, found %d at %#x' % (index, frame, at))
        end, pos = at + 4 + size, at + 8
        need(end <= len(data), 'frame %d is cut short' % frame)
        fresh = set(due.pop(index, ()))
        for channel in sorted(fresh | held):
            if channel in fresh:
                run = struct.unpack_from('<I', data, pos)[0]
                pos += 4
                need(run & 0xFFFFFFF, 'empty run in frame %d, channel %d' % (frame, channel))
                due.setdefault(index + (run & 0xFFFFFFF), []).append(channel)
                (held.add if run >> 28 else held.discard)(channel)
            values[channel] = value = struct.unpack_from('<f', data, pos)[0]
            need(value - value == 0, 'frame %d, channel %d: value %r' % (frame, channel, value))
            pos += 4
        length = struct.unpack_from('<I', data, pos)[0]
        text, pos = data[pos + 4:pos + 4 + length], pos + 4 + length
        need(pos <= end and end - pos < 16, 'frame %d: %d bytes left over' % (frame, end - pos))
        at = end
        yield values, text
        index += 1
    need(index == scene['frames'], '%d frames found, the header says %d' % (index, scene['frames']))


def chain(scene, data):
    """The quick check: packet sizes and frame numbers follow each other to the end."""
    at, index = scene['header_end'], 0
    while at + 8 <= len(data):
        size, frame = struct.unpack_from('<Ii', data, at)
        if frame == -1:
            break
        need(frame == index, 'frame %d expected, found %d at %#x' % (index, frame, at))
        at, index = at + 4 + size, index + 1
    need(index == scene['frames'], '%d frames found, the header says %d' % (index, scene['frames']))


def bone(scene, values, actor, index):
    """10 floats of a bone in one frame: scale xyz, rotation xyz, place xyz relative to the parent, flags."""
    at = scene['actors'][actor]['first'] + 14 * index + 3
    return values[at:at + 10]


def read_entry(entry):
    pattern, _, size, packed = entry
    with open(pattern % (packed & 0xF), 'rb') as f:
        f.seek(packed & 0xFFFFF800)
        return f.read(size)


def is_scene(entry):
    with open(entry[0] % (entry[3] & 0xF), 'rb') as f:
        f.seek((entry[3] & 0xFFFFF800) + MUL_HEADER + 16)
        return f.read(4) == b'ENIC'


def check(job):
    """All language versions of one scene: the first is decoded in full, the others get the quick check."""
    key, files, frames = job
    results = []
    for entry in files:
        where = '%s offset %d' % (os.path.basename(entry[0]), entry[3])
        try:
            data = cine_stream(read_entry(entry))
            scene = read_header(data)
            if scene['actors']:
                chain(scene, data)
                if frames and not results:
                    for _ in packets(scene, data):
                        pass
                results.append((key, scene['name'], scene['frames'], [a['bones'] for a in scene['actors']], ''))
        except Bad as e:
            results.append((key, where, 0, [], str(e)))
    return results


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('game')
    p.add_argument('scene', nargs='?')
    p.add_argument('--out')
    p.add_argument('--frames', action='store_true')
    a = p.parse_args()
    archives = Archives(a.game)
    if a.scene:
        data = cine_stream(archives.read(archives.find('pc-w\\cinstream\\%s.mul' % a.scene)[0]))
        scene, out = read_header(data), array.array('f')
        for values in packets(scene, data):
            out.extend(values)
        unique, bones = archives.scene_ids(a.scene)
        print('%s: %d frames, %d channels' % (a.scene, scene['frames'], scene['channels']))
        for actor, ids in zip(scene['actors'], bones):
            need(len(ids) == actor['bones'], '%d bone ids for %d bones' % (len(ids), actor['bones']))
            actor['id'] = unique[actor['local_id']] if actor['local_id'] >= 0 else actor['local_id']
            actor['bone_ids'] = ids
            print('  actor %d, %d bones' % (actor['id'], actor['bones']))
        if a.out:
            os.makedirs(a.out, exist_ok=True)
            with open(os.path.join(a.out, a.scene + '.json'), 'w') as f:
                json.dump(scene, f)
            with open(os.path.join(a.out, a.scene + '.f32'), 'wb') as f:
                out.tofile(f)
        return 0
    scenes = {}
    for key, found in archives.files.items():
        for entry in found:
            if entry[2] > MUL_HEADER + 20 and is_scene(entry):
                scenes.setdefault(key, []).append(entry)
    jobs = sorted(((k, v, a.frames) for k, v in scenes.items()), key=lambda j: -j[1][0][2])
    with concurrent.futures.ProcessPoolExecutor(min(12, os.cpu_count() or 1)) as pool:
        results = [r for found in pool.map(check, jobs, chunksize=1) for r in found]
    seen, bad = set(), 0
    for key, name, frames, bones, error in results:
        bad += bool(error)
        if error or key not in seen:
            seen.add(key)
            print('%08x level %-34s %5d frames, bones %s %s' % (key, name, frames, bones, 'BAD: ' + error if error else ''))
    print('%d scene files with actors, %d distinct scenes, %d bad' % (len(results), len(seen), bad))
    return 1 if bad else 0


if __name__ == '__main__':
    try:
        sys.exit(main())
    except Bad as e:
        sys.exit('error: %s' % e)
