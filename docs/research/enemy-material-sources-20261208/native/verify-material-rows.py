"""Derive the exact 430 retail row guards and 160 packed material positions."""
import argparse
import hashlib
import json
import struct
from pathlib import Path

parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument("--trainer-source",type=Path,required=True)
parser.add_argument("--locations",type=Path,required=True)
parser.add_argument("--tables",type=Path,required=True)
args=parser.parse_args()
trainer=args.trainer_source
data=(args.tables/"trsr.bin").read_bytes()
version, count = struct.unpack_from("<HH", data)
assert (version, count, len(data)) == (3, 430, 5164)
rows = list(struct.iter_unpack("<HHBBBBHH", data[4:]))
chests = json.loads((args.locations / "chest-evidence.json").read_text(encoding="utf-8-sig"))["chests"]
materials = set(json.loads((trainer / "src/KH2Trainer/Data/synthesis-recipes.json").read_text(encoding="utf-8-sig"))["Materials"])
physical = [tuple(c[k] for k in ("id","item")) + (0,) + tuple(c[k] for k in ("world","room","roomChestIndex","eventFlag","openedBit")) for c in chests]
assert len(materials) == 60 and rows[:317] == physical and all(r[2] == 1 for r in rows[317:])
bits = sorted(r[7] for r in physical if r[1] in materials)
assert len(bits) == len(set(bits)) == 160
order = {bit: i for i, bit in enumerate(bits)}
def record(r):
    return "{%d,%d,%d,%d,%d,%d,0x%04x,%d}" % r
code = ["// Retail 03system.bin/trsr. Reproduce with generate-material-rows.py.",
        "// Each tuple contains its original treasure entry and ascending physical material bit position.",
        "constexpr MaterialEntry RetailMaterialRows[] = {"]
for row in rows:
    ordinal = order[row[7]] if row[2] == 0 and row[1] in materials else 255
    code.append("    {" + record(row) + "," + str(ordinal) + "},")
code.append("};")
events = ["// Independent retail event fixtures and sorted source material IDs.",
          "constexpr treasure::Entry RetailEventRows[] = {"] + ["    " + record(row) + "," for row in rows[317:]] + [
          "};", "constexpr unsigned RetailMaterialIds[] = {" + ",".join(map(str, sorted(materials))) + "};"]
def files():
    return [(trainer / "src/KH2Trainer.Bridge/MaterialChestRows.inl",code),
            (trainer / "tests/KH2Trainer.Bridge.Tests/MaterialChestFixture.inl",events)]
for path, lines in files():
    content = "\n".join(lines) + "\n"
    assert path.read_text(encoding="utf-8") == content, path
print("retail trsr", hashlib.sha256(data).hexdigest(), "physical 317, material 160, events 113")
