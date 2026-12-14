"""Independent Steam PE anchors and the input arbitration used by shortcut round tests."""
from itertools import combinations, product
from pathlib import Path
import struct
import sys

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parent / "enemy-material-sources-20261208/native"))
from original_pe import OriginalPE

pe = OriginalPE(Path(sys.argv[1]) / "KINGDOM HEARTS II FINAL MIX.exe")


def expect(condition, message):
    if not condition:
        raise ValueError(message)


def code(rva, encoded):
    raw = bytes.fromhex(encoded)
    expect(pe.read(rva, len(raw)) == raw, f"Unexpected instruction at {rva:x}")


def target(rva, length):
    end = rva + length
    return end + struct.unpack("<i", pe.read(end - 4, 4))[0]


callbacks = struct.unpack("<3Q", pe.read(0x5C4C78, 24))
expect(callbacks == (0x1403F29E0, 0x1403F2470, 0x1403F22E0), "FIELD_COMMAND callbacks")
code(0x3F24BB, "48 8b 83 e8 0a 00 00 8b 08 48 0f ba e1 17")
code(0x3F24D7, "ba 05 00 00 00")
for call, destination in [(0x3F24CE, 0x3B27E0), (0x3F24DF, 0x3B1F30), (0x3F2526, 0x3B11E0),
                          (0x3B1312, 0x3B21D0)]:
    code(call, "e8")
    expect(target(call, 5) == destination, f"call at {call:x}")
code(0x3B1F7F, "48 c1 e0 07 48 83 c0 28")
code(0x3B1B70, "c7 41 74 00 00 00 00 c7 41 78 ff ff ff ff c3")
code(0x3B12B3, "4c 8b 4d 08 48 8d 4b 1a 4c 8d 15")
table = target(0x3B12BB, 7)
masks = struct.unpack("<4Q", pe.read(table, 32))
expect(table == 0x5C4EE0 and masks == tuple(1 << (24+i) for i in range(4)), "button masks")
code(0x3B12C2, "0f b6 01 4d 85 4c c2 f8 75 21 ff c7 48 83 c1 0c")
code(0x3B12ED, "89 7b 74 85 ff 78 e2 48 63 c7 48 8d 14 40 0f b7 44 93 16")
code(0x3B21E3, "49 63 40 74 48 8d 14 40 41 80 7c 90 19 04 72 32")
code(0x3B2228, "ff 50 20")


def dispatch(tags, states, edge):
    # First matching row wins even when the status rejects that row.
    for index, tag in enumerate(tags):
        if masks[tag-1] & edge:
            return index if states[index] < 4 else None
    return None


checks = 0
for statuses in product(range(7), repeat=4):
    tags = [1, 2, 3, 4]
    blocked = [5 if x < 4 else x for x in statuses]
    for edges in range(16):
        edge = edges << 24
        expect(dispatch(tags, blocked, edge) is None, "lock admitted a command")
        checks += 1
        for a, b in combinations(range(4), 2):
            if statuses[a] >= 4 or statuses[b] >= 4:
                continue
            tags[a], tags[b] = tags[b], tags[a]
            order = [b if i == a else a if i == b else i for i in range(4)]
            first = next((i for i in range(4) if (1 << order[i]) & edges), None)
            expected = first if first is not None and statuses[first] < 4 else None
            expect(dispatch(tags, statuses, edge) == expected, "pair or simultaneous input")
            tags[a], tags[b] = tags[b], tags[a]
            checks += 1
print(f"Verified FIELD_COMMAND input, four masks, row offsets and {checks} input cases.")
