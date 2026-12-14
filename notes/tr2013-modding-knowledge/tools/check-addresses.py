"""Check that the first bytes recorded in addresses.csv match a TombRaider.exe.

Usage: python check-addresses.py <TombRaider.exe> [addresses.csv]
Exit code 0 when every row matches.
"""
import csv
import pathlib
import struct
import sys


def sections(image):
    pe = struct.unpack_from('<I', image, 0x3C)[0]
    count = struct.unpack_from('<H', image, pe + 6)[0]
    table = pe + 24 + struct.unpack_from('<H', image, pe + 20)[0]
    for i in range(count):
        vsize, rva, rsize, raw = struct.unpack_from('<4I', image, table + 40 * i + 8)
        yield rva, min(vsize, rsize), raw


def read(image, table, rva, length):
    for start, size, raw in table:
        if start <= rva and rva + length <= start + size:
            return image[raw + rva - start:raw + rva - start + length]
    return b''


def main(argv):
    if len(argv) not in (2, 3):
        print(__doc__)
        return 2
    image = pathlib.Path(argv[1]).read_bytes()
    listing = pathlib.Path(argv[2]) if len(argv) == 3 else pathlib.Path(__file__).parent.parent / 'addresses.csv'
    table = list(sections(image))
    total = bad = 0
    with listing.open(encoding='utf-8', newline='') as f:
        for row in csv.DictReader(f):
            total += 1
            expected = bytes.fromhex(row['bytes'])
            actual = read(image, table, int(row['rva'], 16), len(expected))
            if len(expected) < 16 or actual != expected:
                bad += 1
                print(f"{row['rva']} {row['name']}: expected {row['bytes']} got {actual.hex()}")
    print(f'{total - bad}/{total} rows match')
    return 1 if bad or not total else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
