"""Verify the magic and MP planner against the supported Steam PE and original item data."""
from pathlib import Path
import argparse
import base64
import hashlib
import json
import struct
import subprocess
import sys

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parent / "enemy-material-sources-20261208/native"))
from original_pe import OriginalPE

parser = argparse.ArgumentParser()
parser.add_argument("game", type=Path)
parser.add_argument("--pwsh", default="pwsh")
parser.add_argument("--source", type=Path, default=here.parents[2])
parser.add_argument("--candidate", type=Path, help="Write generated files to a new tree, leaving the source unchanged.")
args = parser.parse_args()
pe = OriginalPE(args.game / "KINGDOM HEARTS II FINAL MIX.exe")


def check(ok, why):
    if not ok:
        raise ValueError(why)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def fnv(data):
    h = 14695981039346656037
    for b in data:
        h = ((h ^ b) * 1099511628211) & 0xffffffffffffffff
    return h


def records(path):
    result = {}
    for entry in json.loads(path.read_text(encoding="utf-8-sig")):
        rva = int(entry["rva"], 16)
        raw = pe.read(rva, entry["size"])
        check(rva not in result and sha(raw) == entry["sha256"], f"PE / IDA mismatch at {rva:x}")
        result[rva] = raw
    return result


observed = records(here / "observed-spans.json")
check(len(observed) == 67, "magic spans")
buffer = 0x152380 + 7 + struct.unpack_from("<i", observed[0x152380], 3)[0]
check(buffer == 0x9a98b0 and buffer + 0x3744 == 0x9acff4, "preference in save buffer")
for site in (0x2ed0fe, 0x2ed14f):
    check(struct.unpack("<I", pe.read(site, 4))[0] == 0x10fc0, "full save copy length")
core = [0x3c5dc0, 0x3c5900, 0x3c5940, 0x3c5c50, 0x3c5cc0, 0x3c5f10,
        0x3c4720, 0x3b68b0, 0x3c1d10, 0x401d60, 0x3a3ac0, 0x3597e0, 0x35c5e0,
        0x3c0de0, 0x3c20a0, 0x3c20c0, 0x3c20e0]
guards = {r: observed[r] for r in core}
guards[0x3e39a0] = records(here.parent / "ability-planner-20261212/spans.json")[0x3e39a0]
calls = {0x35983f: 0x3c5940, 0x35986a: 0x3c5cc0, 0x359871: 0x3c5c50, 0x359878: 0x3c5940,
         0x35c628: 0x3c5cc0, 0x35c62f: 0x3c5c50, 0x35c636: 0x3c5940, 0x3c5c82: 0x3b68b0,
         0x3c5e46: 0x3c4720, 0x3b68f1: 0x3c5900, 0x3c5977: 0x3b68b0, 0x401e0a: 0x3c1d10,
         0x401e2f: 0x3c5940, 0x401e41: 0x3a3ac0, 0x2ed0f4: 0x152380,
         0x2ed145: 0x152380, 0x2e8bad: 0x2ed110, 0x2e59b1: 0x2ed0e0}
for site, dest in calls.items():
    op, relative = struct.unpack("<Bi", pe.read(site, 5))
    check(op == 0xe8 and site + 5 + relative == dest, f"Unexpected caller {site:x}")

original = subprocess.check_output([args.pwsh, "-NoProfile", "-NonInteractive", "-File",
                                    str(here / "read-magic.ps1"), "-Game", str(args.game.resolve())])
assets = json.loads(original.decode("utf-8-sig"))
item, cmd, magc = [base64.b64decode(assets[k], validate=True) for k in ("item", "cmd", "magc")]
check(sha(item) == "b5b53266702f2f7439155dffed3c31cbabd9f1e13e60212656b316b10241c4a2", "retail item")
check(sha(cmd) == "5f8fcccc3162f974ddfa9154a5f3354ca34cf46abaa60e6488c2565a5d8bc6e8", "retail cmd")
check(sha(magc) == "7b952eae1f236727c003aaab9b621b6c18a2613483c769249850fed92732f9dc", "retail magc")
check(struct.unpack_from("<II", item) == (6, 535) and len(item) == 15272, "item header")
check(struct.unpack_from("<II", cmd) == (2, 751) and len(cmd) == 8+751*48, "cmd header")
check(struct.unpack_from("<II", magc) == (1, 36) and len(magc) == 8+36*56, "magc header")


def u16(data, at):
    return struct.unpack_from("<H", data, at)[0]


commands = [u16(cmd, 8+i*48) for i in range(751)]
check(commands == sorted(set(commands)), "ordered command keys")
magic_items = [i for i in range(535) if item[8+i*24+2] == 18]
check(len(magic_items) == 6, "magic item count")
families = []
for family, index in enumerate(magic_items):
    p = 8+index*24
    key, slot, base = u16(item, p), u16(item, p+18), u16(item, p+16)
    check(item[p+3] == 0 and u16(item, p+4) == family, f"item family {family}")
    check(key == [21, 22, 23, 24, 87, 88][family] and slot == [20, 21, 22, 23, 79, 80][family], "stock mapping")
    costs = [12, 15, 18, 255, 30, 10]
    keys, indices = [], []
    for rank in (1, 2, 3):
        at = 8+(family*6+2*(rank-1))*56
        command = u16(magc, at+38)
        for world, offset in [(0, at), (10, at+56)]:
            check(magc[offset:offset+3] == bytes([family, rank, world]) and
                  struct.unpack_from("<HH", magc, offset+36) == (key, command), "spell row")
        row = commands.index(command)
        position = 8+row*48
        check(struct.unpack_from("<HH", cmd, position+2) == (2, family) and
              cmd[position+28] == costs[family] and u16(cmd, position+46) == 2, "command row")
        keys.append(command)
        indices.append(row)
    check(base == keys[0], "base spell command")
    families.append((key, slot, index, costs[family], keys, indices))

header = ["// Generated by docs/research/magic-native-20261212/verify.py.",
          f"constexpr unsigned MagicBytes={len(magc)}, CommandBytes={len(cmd)};",
          f"constexpr uint64_t MagicHash=0x{fnv(magc):016x}ULL, CommandHash=0x{fnv(cmd):016x}ULL;",
          "struct Family { unsigned item, stock, itemIndex, cost, command[3], commandIndex[3]; };",
          "constexpr Family Families[]{"]
for key, slot, index, cost, ids, positions in families:
    header.append("    {%d,%d,%d,%d,{%s},{%s}}," % (key, slot, index, cost,
                  ",".join(map(str, ids)), ",".join(map(str, positions))))
header.extend(["};", "constexpr treasure_progress::Pin Decisions[]{"])
fixture = ["// Isolated test data rebuilt by magic-native-20261212/verify.py."]


def array(name, data):
    fixture.append(f"constexpr BYTE {name}[]{{")
    for start in range(0, len(data), 28):
        fixture.append("    " + ",".join(map(str, data[start:start+28])) + ",")
    fixture.append("};")


array("RetailMagic", magc)
array("RetailCommands", cmd)
copies = []
for rva, raw in sorted(guards.items()):
    header.append(f"    {{0x{rva:x},{len(raw)},0x{fnv(raw):016x}ULL}},")
    array(f"MagicCode{rva:x}", raw)
    copies.append(f"    memcpy(base+0x{rva:x},MagicCode{rva:x},sizeof MagicCode{rva:x});")
header.append("};")
fixture.extend(["inline void PutMagicDecisions(BYTE* base) {", *copies, "}"])
generated = {"src/KH2Trainer.Bridge/MagicRows.inl": header,
             "tests/KH2Trainer.Bridge.Tests/MagicFixture.inl": fixture}
if args.candidate:
    args.candidate.mkdir(exist_ok=False, parents=True)
for path, lines in generated.items():
    text = "\n".join(lines) + "\n"
    if args.candidate:
        p = args.candidate / path
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_bytes(text.encode("utf-8"))
    else:
        check((args.source / path).read_text(encoding="utf-8-sig") == text, f"Generated file mismatch: {path}")
print(f"Verified {len(observed)} magic spans, {len(guards)} native pins, {len(calls)} call targets, 6 spell items, 36 magic rows and 751 commands.")
