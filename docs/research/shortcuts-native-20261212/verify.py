"""Verify the four field shortcuts against the supported Steam PE and original item data."""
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
check(len(observed) == 62, "shortcut spans")
magic = records(here.parent / "magic-native-20261212/observed-spans.json")
buffer = 0x152380 + 7 + struct.unpack_from("<i", magic[0x152380], 3)[0]
check(buffer == 0x9a98b0 and buffer + 0x36f8 == 0x9acfa8, "shortcut offset")
check(pe.read(0x35c6f3, 8) == bytes.fromhex("6689bc58f8360000"), "store one WORD at +0x36f8 + 2*i")
for site, dest in [(0x3f229a, 0x9acfa8), (0x3f22a1, 0x9acfb0)]:
    check(site + 7 + struct.unpack("<i", pe.read(site + 3, 4))[0] == dest, "four WORD loop bounds")
for site in (0x2ed0fe, 0x2ed14f):
    check(struct.unpack("<I", pe.read(site, 4))[0] == 0x10fc0, "full save copy length")
limits = struct.unpack("<4H", observed[0x5c9678])
check(limits == (698, 701, 704, 683), "Limit Form positions")
check(struct.unpack("<4Q", observed[0x5c4ee0]) == tuple(1 << i for i in range(24, 28)), "position masks")
core = [0x35c6a0, 0x359b70, 0x3c41c0, 0x3f2290, 0x3f27d0, 0x3d74c0, 0x3f29e0,
        0x3f2470, 0x3b11e0, 0x3b21d0, 0x3b0f20, 0x402130, 0x3f22e0, 0x3b1f30, 0x3b27e0,
        0x3b11d0, 0x5c4ee0, 0x5c9678, 0x3b2660, 0x3d88e0, 0x34c770, 0x34bc80, 0x34b9d0,
        0x1572b0, 0x3ad540, 0x3a0a30, 0x3abbb0, 0x3d5c50, 0x3c3270, 0x39a8a0, 0x3c5bd0,
        0x14ead0, 0x106ae0, 0x156dc0, 0x19ba60, 0x1515c0, 0x3a57f0, 0x3f29c0]
guards = {r: observed[r] for r in core}
calls = {0x35c6da: 0x3c41c0, 0x35c6e6: 0x304e30, 0x35c6ee: 0x152380, 0x359c92: 0x3c41c0,
         0x359c9e: 0x304e30, 0x359ca6: 0x152380, 0x3c41c4: 0x3e39a0, 0x3f22ab: 0x3b68b0,
         0x3f22bb: 0x3c5900, 0x3f2863: 0x3b68b0, 0x3f2873: 0x3c5900, 0x3b68f1: 0x3c5900,
         0x3f2f11: 0x3b11d0, 0x3f2f3b: 0x3b68b0, 0x3f2f6b: 0x3d74c0, 0x3f2fbc: 0x3b0f20,
         0x3b0fc2: 0x402130, 0x40215e: 0x401d60, 0x3f24ce: 0x3b27e0, 0x3f24df: 0x3b1f30,
         0x3f2526: 0x3b11e0, 0x3b1312: 0x3b21d0, 0x3b13c8: 0x3b21d0, 0x35c7ea: 0x34c770,
         0x35c7f6: 0x34b9d0, 0x35c812: 0x34caa0, 0x35c832: 0x34be10, 0x34c7a6: 0x34bc80,
         0x34c87d: 0x3c4720, 0x34b9e2: 0x152380, 0x2ed0f4: 0x152380, 0x2ed145: 0x152380,
         0x2e8bad: 0x2ed110, 0x2e59b1: 0x2ed0e0,
         0x1572d2: 0x1515c0, 0x1572db: 0x156dc0, 0x1572e9: 0x19ba60, 0x1572ff: 0x3ad540,
         0x157309: 0x3a0a30, 0x157319: 0x2e4950, 0x157325: 0x2e4c20, 0x3ad581: 0x14ead0,
         0x3ad58a: 0x3abbb0, 0x3ad5a0: 0x106ae0, 0x3abbc8: 0x3d5c50, 0x3abbf7: 0x3eff70,
         0x3abc1d: 0x3a57f0, 0x3abc26: 0x39a8a0, 0x3abc58: 0x3c5bd0}
for site, dest in calls.items():
    op, relative = struct.unpack("<Bi", pe.read(site, 5))
    check(op == 0xe8 and site + 5 + relative == dest, f"Unexpected caller {site:x}")

original = subprocess.check_output([args.pwsh, "-NoProfile", "-NonInteractive", "-File",
                                    str(here.parent / "magic-native-20261212/read-magic.ps1"), "-Game", str(args.game.resolve())])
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
items = []
for i in range(535):
    row = 8+i*24
    if item[row+2] != 0:
        continue
    key, slot, command = u16(item, row), u16(item, row+18), u16(item, row+16)
    check(slot == i and key == i+1 and not (item[row+3] & 1), "countable item slots")
    items.append(command)
    p = 8+48*commands.index(command)
    check((u16(cmd, p+2), u16(cmd, p+4)) == (3, key), "item command")
check(items == [23, 20, 21, 22, 242, 243, 244], "consumables")
spells = {u16(magc, 8+56*i+38) for i in range(36)}
check(len(spells) == 18, "spell tiers")
for i in spells:
    check(u16(cmd, 8+48*commands.index(i)+2) == 2, "spell command")
for i, cost in zip(limits, [60, 75, 65, 80]):
    p = 8+48*commands.index(i)
    check((u16(cmd, p+2), u16(cmd, p+4), cmd[p+28]) == (707, i, cost), "Limit Form command")
all_ids = set(items) | spells | set(limits) | {0}
check(len(all_ids) == 30 and max(all_ids) < 1024, "packed command range")
for i in all_ids:
    p = 8+48*commands.index(i)
    check(i != 81 and cmd[p+7] != 1, "no command substitution")
    check(cmd[p+6] == (11 if 242 <= i <= 244 else 4 if i in items or i in (52, 125, 126) else 255),
          "submenu may replace check result only on group consumables")
header = ["// Generated by docs/research/shortcuts-native-20261212/verify.py.",
          "constexpr WORD Items[]{" + ",".join(map(str, items)) + "};",
          "constexpr WORD Limits[]{" + ",".join(map(str, limits)) + "};",
          "constexpr treasure_progress::Pin Decisions[]{"]
fixture = ["// Isolated test data rebuilt by shortcuts-native-20261212/verify.py."]


def array(name, data):
    fixture.append(f"constexpr BYTE {name}[]{{")
    for start in range(0, len(data), 28):
        fixture.append("    " + ",".join(map(str, data[start:start+28])) + ",")
    fixture.append("};")


copies = []
for rva, raw in sorted(guards.items()):
    header.append(f"    {{0x{rva:x},{len(raw)},0x{fnv(raw):016x}ULL}},")
    array(f"ShortcutCode{rva:x}", raw)
    copies.append(f"    memcpy(base+0x{rva:x},ShortcutCode{rva:x},sizeof ShortcutCode{rva:x});")
header.append("};")
fixture.extend(["inline void PutShortcutDecisions(BYTE* base) {", *copies, "}"])
generated = {"src/KH2Trainer.Bridge/ShortcutRows.inl": header,
             "tests/KH2Trainer.Bridge.Tests/ShortcutFixture.inl": fixture}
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
print(f"Verified {len(observed)} shortcut spans, {len(guards)} native pins, {len(calls)} call targets and {len(all_ids)} retail commands.")
