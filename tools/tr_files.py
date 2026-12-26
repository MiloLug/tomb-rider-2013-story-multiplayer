"""Reads Tomb Raider (2013) archives, resource collections (.drm), object models and scene id tables. Read-only.

tr_files.py <game folder> list <file name>            where a file is stored, for example pc-w\\scavenger_vlad.drm
tr_files.py <game folder> extract <file name> <out>   copies one file out
tr_files.py <game folder> drm <file name>             the resources a .drm refers to
tr_files.py <game folder> model <object name>         the bones of an object's model: id, parent, place
tr_files.py <game folder> scene <scene name>          real actor ids and bone ids of a scene

The formats are described in notes/tr2013-modding-knowledge/scene-format.md.
"""
import glob, os, struct, sys, zlib

SECTOR = 0xFFFFF800
SCENE_IDS, DATA, MESH = 0, 7, 12  # resource types
OBJECT_MODELS = 0xE0  # of an object's data: count, list
MODEL_MESH = 0x6C     # of a model's data


class Bad(Exception):
    pass


class Missing(Bad):
    pass


def need(ok, text):
    if not ok:
        raise Bad(text)


def name_hash(path):
    crc = 0xFFFFFFFF
    for byte in path.lower().encode():
        crc ^= byte << 24
        for _ in range(8):
            crc = ((crc << 1) ^ 0x4C11DB7 if crc & 0x80000000 else crc << 1) & 0xFFFFFFFF
    return crc ^ 0xFFFFFFFF


def pack_blocks(data, block=0x40000, squeeze=True):
    """The reverse of unpack_blocks. Compressed bytes can differ from the game's own; the content does not."""
    parts = [data[i:i + block] for i in range(0, len(data), block)]
    done = [zlib.compress(p, 9) if squeeze else p for p in parts]
    out = bytearray(struct.pack('<4sIII', b'CDRM', 0, len(parts), 0))
    for part, body in zip(parts, done):
        out += struct.pack('<2I', len(part) << 8 | (2 if squeeze else 1), len(body))
    for body in done:
        out += b'\0' * (-len(out) % 16) + body
    return bytes(out)


def unpack_blocks(data):
    need(data[:4] == b'CDRM', 'no CDRM tag')
    count = struct.unpack_from('<I', data, 8)[0]
    at, out = (16 + 8 * count + 15) & ~15, bytearray()
    for i in range(count):
        head, packed = struct.unpack_from('<2I', data, 16 + 8 * i)
        kind, size, body = head & 0xFF, head >> 8, data[at:at + packed]
        need(kind in (1, 2), 'block kind %d is not supported' % kind)
        body = body[:size] if kind == 1 else zlib.decompress(body)
        need(len(body) == size, 'block of %d bytes, %d expected' % (len(body), size))
        out += body
        at = (at + packed + 15) & ~15
    return bytes(out)


class Resource:
    """One resource: its bytes after the relocation table, and that table's pointers inside the resource."""
    def __init__(self, raw, relocation_size):
        self.data, self.pointers = raw[relocation_size:], {}
        if relocation_size >= 20:
            count = struct.unpack_from('<I', raw, 0)[0]
            need(20 + 8 * count <= relocation_size, 'relocation table of another layout')
            for i in range(count):
                at, target = struct.unpack_from('<2I', raw, 20 + 8 * i)
                self.pointers[at] = target

    def read(self, form, at):
        need(0 <= at <= len(self.data) - struct.calcsize('<' + form), 'read past the end of a resource')
        return struct.unpack_from('<' + form, self.data, at)


def read_model(r):
    """(bones, ids) of a model's mesh resource, as Archives.model describes them."""
    # Cloth lists of any length lie before the bones, so the bone list is found by its shape: a count, a pointer to the
    # next 16-byte boundary, and the bone id map (count, capacity, pointer to its pairs) right after the last bone.
    found = []
    for at, first in r.pointers.items():
        if at >= 4 and first == (at + 4 + 15) & ~15:
            count = r.read('I', at - 4)[0]
            table = first + 64 * count
            if count and r.pointers.get(table + 8) == table + 12:
                found.append((count, first, table))
    need(len(found) == 1, '%d bone lists in a model' % len(found))
    count, first, table = found[0]
    bones = [(r.read('3f', at + 0x20), r.read('i', at + 0x38)[0]) for at in range(first, table, 64)]
    pairs = [r.read('2H', table + 12 + 4 * i) for i in range(r.read('I', table)[0])]
    return bones, {index: bone for bone, index in pairs}


# The later one wins in the game. Not listed: jcontent, which only a Japanese system loads, and patch3, whose object list
# numbers objects differently from the levels.
MOUNTED = ['bigfile', 'title', 'patch', 'patch2']


def age(pattern):
    name = os.path.basename(pattern).split('.')[0].split('_')[0]
    return MOUNTED.index(name) if name in MOUNTED else -1


class Archives:
    def __init__(self, game):
        self.files, self.by_id = {}, {}
        for path in sorted(glob.glob(os.path.join(game, '**', '*.000.tiger'), recursive=True)):
            with open(path, 'rb') as f:
                head = f.read(52)
                need(head[:4] == b'TAFS', path + ': not an archive')
                count, archive = struct.unpack_from('<2I', head, 12)
                table = f.read(16 * count)
            pattern = path[:-len('000.tiger')] + '%03d.tiger'
            self.by_id.setdefault(archive, []).append(pattern)
            for key, locale, size, packed in struct.iter_unpack('<4I', table):
                self.files.setdefault(key, []).append((pattern, locale, size, packed))
        need(self.files, 'no archives in ' + game)

    def find(self, name):
        """Every version of a file, the one the game loads first."""
        found = self.files.get(name_hash(name))
        if not found:
            raise Missing('no file named ' + name)
        return sorted(found, key=lambda entry: -age(entry[0]))

    def read(self, entry):
        pattern, _, size, packed = entry
        return self._bytes(pattern, packed, size)

    def _bytes(self, pattern, packed, size):
        with open(pattern % (packed & 0xF), 'rb') as f:
            f.seek(packed & SECTOR)
            data = f.read(size)
        need(len(data) == size, 'file is cut short')
        return data

    def drm(self, name):
        """[(size, type, flags, id, spec, packed offset, packed size)] of a resource collection."""
        data = self.read(self.find(name)[0])
        version, skip1, skip2, _, _, _, count, _ = struct.unpack_from('<8I', data, 0)
        need(version == 22, 'version %d' % version)
        first = 32
        places = first + 20 * count + skip1 + skip2
        out = []
        for i in range(count):
            size, kind, flags, number, spec = struct.unpack_from('<5I', data, first + 20 * i)
            _, packed, packed_size, _ = struct.unpack_from('<4I', data, places + 16 * i)
            out.append((size, kind & 0xFF, flags, number, spec, packed, packed_size))
        return out

    def main(self, name):
        """(main resource, resources by (type, id)) of a collection"""
        entries = self.drm(name)
        number = struct.unpack_from('<I', self.read(self.find(name)[0]), 28)[0]
        need(number < len(entries), name + ': no main resource')
        return self.resource(entries[number]), {(e[1], e[3]): e for e in entries}

    def resource(self, entry):
        _, _, flags, _, _, packed, size = entry
        # The base archive wins over its language versions, which carry the same id.
        pattern = min(self.by_id[packed >> 4 & 0x7F], key=len)
        return Resource(unpack_blocks(self._bytes(pattern, packed, size)), flags >> 8)

    def object_names(self):
        """{object number: name}"""
        lines = self.read(self.find('pc-w\\objectlist.txt')[0]).decode('latin1').split()
        return {int(number): name for number, name in (line.split(',') for line in lines if ',' in line)}

    def model(self, name):
        """[(resource id, bones, ids)] of an object, its default model first.

        bones as (place relative to the parent, parent), ids as {bone index: bone id}.
        """
        main, entries = self.main('pc-w\\%s.drm' % name)
        r = self.resource(entries[DATA, main.read('I', 0)[0]])
        listed, count = r.pointers.get(OBJECT_MODELS + 4), r.read('I', OBJECT_MODELS)[0]
        out = []
        for i in range(count if listed is not None else 0):
            model = self.resource(entries[DATA, r.read('I', listed + 4 * i)[0] & 0xFFFFFF])
            entry = entries.get((MESH, model.read('I', MODEL_MESH)[0] & 0xFFFFFF))
            if entry:  # particle objects have models without a mesh
                try:
                    out.append((entry[3], *read_model(self.resource(entry))))
                except Bad as e:
                    raise Bad('%s: %s' % (name, e))
        return out

    def scene_ids(self, name):
        """(unique ids by local id, [bone ids of each actor])"""
        found = [e for e in self.drm('pc-w\\cinstream\\%s.drm' % name) if e[1] == SCENE_IDS]
        need(len(found) == 1, '%s: %d lists of ids' % (name, len(found)))
        r = self.resource(found[0])
        words = r.read('%di' % (len(r.data) // 4), 0)
        count = (words[1] >> 2) - 1
        unique, at = words[2:2 + count], 2 + count
        need(count >= 0 and at < len(words), '%s: no actor list' % name)
        actors, at = words[at], at + 1
        bones = []
        for _ in range(actors):
            need(at < len(words) and 0 <= words[at] < len(words) - at, '%s: the bone lists end early' % name)
            size = words[at]
            bones.append([struct.unpack('<2h', struct.pack('<i', w))[0] for w in words[at + 1:at + 1 + size]])
            at += 1 + size
        return unique, bones


def main():
    if len(sys.argv) < 4 or sys.argv[2] not in ('list', 'extract', 'drm', 'model', 'scene'):
        sys.exit(__doc__)
    a, what, name = Archives(sys.argv[1]), sys.argv[2], sys.argv[3]
    if what == 'list':
        for pattern, locale, size, packed in a.find(name):
            print('%s  offset %#x  %d bytes  locale %08x' % (pattern % (packed & 0xF), packed & SECTOR, size, locale))
    elif what == 'extract':
        need(len(sys.argv) == 5, 'where to?')
        with open(sys.argv[4], 'xb') as f:
            f.write(a.read(a.find(name)[0]))
    elif what == 'drm':
        for size, kind, flags, number, spec, packed, packed_size in a.drm(name):
            print('id %#7x  type %2d  flags %#8x  %8d bytes  packed at %#x, %d bytes' % (number, kind, flags, size, packed, packed_size))
    elif what == 'model':
        for number, bones, ids in a.model(name):
            print('model %#x, %d bones' % (number, len(bones)))
            for i, (place, parent) in enumerate(bones):
                print('  %3d  id %4s  parent %3d  %8.2f %8.2f %8.2f' % (i, ids.get(i, '-'), parent, *place))
    else:
        unique, bones = a.scene_ids(name)
        print('ids by number inside the scene file:', *unique)
        for i, b in enumerate(bones):
            print('actor %d: %d bones, ids' % (i, len(b)), *b)


if __name__ == '__main__':
    try:
        main()
    except Bad as e:
        sys.exit('error: %s' % e)
