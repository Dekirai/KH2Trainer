"""Verify IDA's hashes against the original PE. Optionally check retail gameplay tables."""
import argparse
import hashlib
import json
import struct
from pathlib import Path


def digest(data):
    return hashlib.sha256(data).hexdigest()


def verify_code(path):
    manifest = json.loads(Path(__file__).with_name('ida-spans.json').read_text(encoding='utf-8'))
    data = path.read_bytes()
    if digest(data) != manifest['originalSha256']:
        raise ValueError('Executable SHA-256 differs')
    pe = struct.unpack_from('<I', data, 60)[0]
    count = struct.unpack_from('<H', data, pe + 6)[0]
    directory = pe + 24 + struct.unpack_from('<H', data, pe + 20)[0]
    sections = [struct.unpack_from('<III', data, directory + 40*i + 12) for i in range(count)]
    total = 0
    for span in manifest['spans']:
        rva, size = int(span['rva'], 16), span['length']
        section = next(((start, raw) for start, length, raw in sections
                        if start <= rva <= start + length - size), None)
        if section is None:
            raise ValueError(f'No file-backed section for {rva:#x}')
        start, raw = section
        offset = raw + rva - start
        if digest(data[offset:offset+size]) != span['sha256']:
            raise ValueError(f'IDA and the original differ at RVA {rva:#x}')
        total += size
    print(f"Matched {len(manifest['spans'])} IDA spans totalling {total} bytes in the original executable.")


def section(data, tag):
    if data[:4] != b'BAR\x01':
        raise ValueError('Expected a KH2 BAR archive')
    entries = [struct.unpack_from('<I4sII', data, 16 + 16*i)
               for i in range(struct.unpack_from('<I', data, 4)[0])]
    matches = [(offset, length) for _, name, offset, length in entries if name == tag]
    if len(matches) != 1:
        raise ValueError(f'Expected exactly one {tag!r} entry')
    offset, length = matches[0]
    if offset + length > len(data):
        raise ValueError(f'{tag!r} outside archive')
    return data[offset:offset+length]


def verify_tables(root):
    system = (root / '03system.bin').read_bytes()
    battle = (root / '00battle.bin').read_bytes()
    if digest(system) != 'fd4b8469ae33b337304198382c19e5562dabd11b72546a548070baef2daf4204' or digest(battle) != '1968de0b23e8883a133982c755ac2a6c97fa9514a92f287f537d1eb0d8d3b200':
        raise ValueError('Local gameplay tables differ from the original fixtures')
    table = section(section(system, b'pref'), b'sstm')
    decay, floor = struct.unpack_from('<ff', table, 8 + 216)
    anti_cost, final_cost = (struct.unpack_from('<i', table, 8 + offset)[0] for offset in (144, 164))
    levels = section(battle, b'fmlv')
    version, count = struct.unpack_from('<II', levels)
    if version != 2 or len(levels) != 8 + 8*count:
        raise ValueError('Unexpected form-level layout')
    tiers = [(minimum, chance) for form_level, chance, _, minimum in struct.iter_unpack('<BBHi', levels[8:])
             if form_level >> 4 == 6]
    if tiers != [(10, 25), (5, 10), (0, 0)] or (anti_cost, final_cost) != (6, 10):
        raise ValueError('Unexpected Anti Points table')
    chances = [round(100*max(decay**n, floor), 3) for n in range(6)]
    if chances != [100, 80, 64, 51.2, 50, 50]:
        raise ValueError('Unexpected rescue parameters')
    print(f'Original rescue thresholds for 0–5 uses (%): {chances}')
    print(f'Original Anti Points tiers (minimum, base %): {tiers}; deductions: Antiform {anti_cost}, Final Form {final_cost}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('exe', type=Path)
    parser.add_argument('--assets', type=Path, help='Extracted original KH2 folder containing 03system.bin and 00battle.bin')
    args = parser.parse_args()
    verify_code(args.exe)
    if args.assets is not None:
        verify_tables(args.assets)

