"""Verify the IDA evidence with the Steam executable and original KH2 data archives."""
from pathlib import Path
import argparse
import hashlib
import json
import struct
import subprocess
import sys

HERE = Path(__file__).resolve().parent
SHARED = HERE.parent / "enemy-material-sources-20261208" / "native"


def check(ok, name):
    if not ok:
        raise ValueError(name)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("--native", type=Path, default=SHARED)
    parser.add_argument("--pwsh", default="pwsh")
    args = parser.parse_args()
    sys.dont_write_bytecode = True
    sys.path.insert(0, str(args.native))
    from original_pe import OriginalPE
    pe = OriginalPE(args.game / "KINGDOM HEARTS II FINAL MIX.exe")
    anchors = json.loads((HERE / "ida-spans.json").read_text(encoding="utf-8"))
    check(anchors["originalSha256"] == hashlib.sha256(pe.data).hexdigest(), "Steam build")
    sizes = {int(row["rva"], 16): row["size"] for row in anchors["spans"]}
    check(len(sizes) == 35 and sum(sizes.values()) == 10728, "IDA coverage")
    for row in anchors["spans"]:
        raw = pe.read(int(row["rva"], 16), row["size"])
        check(hashlib.sha256(raw).hexdigest() == row["sha256"], row["rva"])

    def expect(rva, code):
        raw = bytes.fromhex(code)
        check(pe.read(rva, len(raw)) == raw, hex(rva))

    def integer(rva):
        return struct.unpack("<i", pe.read(rva, 4))[0]

    def call(rva, destination):
        expect(rva, "e8")
        check(rva + 5 + integer(rva+1) == destination, f"call at {rva:#x}")

    expect(0x3D7470, "48 8b 81 c0 05 00 00 48 05 d0 01 00 00 c3")
    expect(0x4016CB, "c7 41 30 03 03 01 01")
    case = pe.read(0x401AC8 + 401 - 391, 1)[0]
    check(integer(0x401A5C + 4*case) == 0x401893, "Experience Boost case")
    expect(0x401893, "fe 43 33")
    for site in (0x40151A, 0x401548, 0x3C12E0):
        call(site, 0x401730)
    call(0x401A37, 0x3E39A0)
    expect(0x3ED15E, "8b 48 0c c1 e9 14 f6 c1 01")
    expect(0x3A7AEA, "81 8e c8 06 00 00 80 00 00 00")
    for rva in (0x41569C, 0x4159B9, 0x405056):
        call(rva, 0x3A7A40)
    for rva in (0x410737, 0x411097):
        expect(rva, "89 83 38 0d 00 00")
    expect(0x41131B, "89 87 38 0d 00 00")
    expect(0x410B48, "8b 8b 38 0d 00 00")
    call(0x410EEF, 0x411300)
    expect(0x431EFF, "e9")
    check(0x431F04 + integer(0x431F00) == 0x411300, "Script call 2:97 tail target")
    for rva in (0x4273C9, 0x427C9B):
        call(rva, 0x4109B0)
        expect(rva-13, "48 8b 15")
        check(rva-6+integer(rva-10) == 0x2A105D0, "Special source is current player")
    check(struct.unpack("<2i", pe.read(0x5D5728, 8)) == (36, 37), "Enemy selectors")
    for rva in (0x4109CC, 0x410B8A):
        call(rva, 0x3ED110)
    for rva in (0x410A54, 0x410C0B):
        call(rva, 0x3BA720)
    expect(0x410A98, "41 0f b6 47 33 0f af d8")
    expect(0x410C4F, "41 0f b6 47 33 0f af f8")
    for rva in (0x410AA2, 0x410C59):
        call(rva, 0x3ECF30)
    expect(0x3ECF54, "b8 7f 96 98 00 03 d1")
    rows = json.loads(subprocess.check_output([args.pwsh, "-NoProfile", "-File", str(HERE / "read-bonus.ps1"),
                                             "-Game", str(args.game.resolve())]))
    check(rows["primaryCharacterIds"] == [1, 14, 6000] and rows["rescueCharacter"] == 4, "MEMT")
    check(rows["hpFraction"] == .5 and rows["boostSwordShieldStaff"] == [9, 17, 7], "Original parameters")
    print("Verified 35 IDA ranges, 10728 bytes, both EXP award paths, the 401 counter, 404 gate, two equipment sources and the rescue mismatch.")


if __name__ == "__main__":
    main()
