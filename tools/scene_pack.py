"""The reverse of scene_dump.py: turns the channel values of a scene back into a stream file. Writes only the output file.

scene_pack.py <game folder> <scene name> --from DIR --out FILE.mul
    DIR holds <name>.f32 as written by scene_dump.py --out, edited or not. Header, sound and subtitles come from the
    game's own file, so the number of frames and channels must stay the same.
scene_pack.py <game folder> [scene name ...] --check
    decodes and encodes the scenes (default: a few of different size) and compares the result with the original file

Nothing puts the file into an archive.
"""
import argparse, array, bisect, os, struct, sys

import scene_dump
from tr_files import Archives, Bad, need

SHORTEST_CONSTANT = 3  # shorter repeats are stored value by value, as in the game's files
SAMPLES = ['bad_scavenger', 'firstblood2', 'archer_intro', 'molotov_house']


def runs(column):
    """[(first frame, length, varying)] of one channel; column holds the bit patterns of its values."""
    frames, out, at = len(column), [], 0
    constant = []  # (start, length) of long enough repeats
    start = 0
    for i in range(1, frames + 1):
        if i == frames or column[i] != column[start]:
            if i - start >= SHORTEST_CONSTANT:
                constant.append((start, i - start))
            start = i
    for start, length in constant:
        if start > at:
            out.append((at, start - at, 1))
        out.append((start, length, 0))
        at = start + length
    if at < frames:
        out.append((at, frames - at, 1))
    return out


def encode(scene, data, values):
    """The scene's packets, one bytes object per frame, for the floats in values."""
    count, frames = scene['channels'], scene['frames']
    need(len(values) == count * frames, '%d values, %d expected' % (len(values), count * frames))
    bits = memoryview(values).cast('B').cast('I')
    begins = [{} for _ in range(frames)]
    varying = [[] for _ in range(frames)]
    for channel in range(count):
        for start, length, varies in runs(bits[channel::count].tolist()):
            begins[start][channel] = varies << 28 | length
            if varies:
                for frame in range(start + 1, start + length):
                    varying[frame].append(channel)
    subtitles, out = list(scene_dump.subtitles(scene, data)), []
    offset = scene['header_end']
    for frame in range(frames):
        body = bytearray(struct.pack('<i', frame))
        row = bits[frame * count:(frame + 1) * count]
        for channel in sorted([*begins[frame], *varying[frame]]):
            if channel in begins[frame]:
                body += struct.pack('<I', begins[frame][channel])
            body += struct.pack('<I', row[channel])
        body += struct.pack('<I', len(subtitles[frame])) + subtitles[frame]
        body += b'\0' * (-(offset + 4 + len(body)) % 16)
        out.append(struct.pack('<I', len(body)) + body)
        offset += len(out[-1])
    return out


def rebuild(mul, scene, new):
    """The stream file with new scene packets; every other segment stays."""
    old = scene_dump.cine_stream(mul)
    ends, at = [], scene['header_end']  # where each packet ends in the old stream
    for _ in range(scene['frames']):
        at += 4 + struct.unpack_from('<I', old, at)[0]
        ends.append(at)
    out, at, stream, frame = bytearray(mul[:scene_dump.MUL_HEADER]), scene_dump.MUL_HEADER, 0, 0
    while at + 16 <= len(mul):
        head, size = mul[at:at + 16], struct.unpack_from('<I', mul, at + 4)[0]
        body, at = mul[at + 16:at + 16 + size], at + 16 + ((size + 15) & ~15)
        if head[:4] == b'\1\0\0\0':
            first = scene['header_end'] if stream == 0 else 0
            stream += size
            last = bisect.bisect_right(ends, stream)
            need(stream == ends[last - 1] or last == len(ends), 'a packet is split over two segments')
            tail = body[len(body) - (stream - ends[-1]):] if last == len(ends) and stream > ends[-1] else b''
            body = body[:first] + b''.join(new[frame:last]) + tail
            frame = last
            head = head[:4] + struct.pack('<I', len(body)) + head[8:]
        out += head + body + b'\0' * (-len(body) % 16)
    need(frame == scene['frames'], 'frames are missing')
    return bytes(out)


def load(archives, name):
    mul = archives.read(archives.find('pc-w\\cinstream\\%s.mul' % name)[0])
    data = scene_dump.cine_stream(mul)
    return mul, data, scene_dump.read_header(data)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('game')
    p.add_argument('scene', nargs='*')
    p.add_argument('--from', dest='source')
    p.add_argument('--out')
    p.add_argument('--check', action='store_true')
    a = p.parse_args()
    archives, bad = Archives(a.game), 0
    if a.check:
        for name in a.scene or SAMPLES:
            mul, data, scene = load(archives, name)
            values = array.array('f')
            for row in scene_dump.packets(scene, data):
                values.extend(row)
            made = rebuild(mul, scene, encode(scene, data, values))
            again = array.array('f')
            made_data = scene_dump.cine_stream(made)
            for row in scene_dump.packets(scene_dump.read_header(made_data), made_data):
                again.extend(row)
            same = values.tobytes() == again.tobytes()
            bad += not same
            print('%s: values %s, file %s (%d bytes, %d in the game)' % (
                name, 'equal' if same else 'DIFFERENT', 'identical' if made == mul else 'differs', len(made), len(mul)))
        return 1 if bad else 0
    need(len(a.scene) == 1 and a.source and a.out, 'one scene, --from and --out are needed')
    mul, data, scene = load(archives, a.scene[0])
    values = array.array('f')
    with open(os.path.join(a.source, a.scene[0] + '.f32'), 'rb') as f:
        values.frombytes(f.read())
    with open(a.out, 'xb') as f:
        f.write(rebuild(mul, scene, encode(scene, data, values)))
    return 0


if __name__ == '__main__':
    try:
        sys.exit(main())
    except Bad as e:
        sys.exit('error: %s' % e)
