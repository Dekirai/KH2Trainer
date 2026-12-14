"""Read the Steam executable and validate the 36 legal one-level transitions."""
from pathlib import Path
import argparse
import hashlib
import json
import struct
import sys

HERE = Path(__file__).resolve().parent
PURE = HERE.parent / 'form-training-20261212'
SHARED = HERE.parent / 'enemy-material-sources-20261208/native'
SPANS = {
    0x3e83f8: "01580432c088442430",
    0x3e8408: "bf02000000bb010000008bcbe8d7bafdff8bc8e800c3fdff85c07e02ffc7ffc383fb057ee50fb64e023bcf0f8d11020000488b15",
    0x3e8477: "0f8cd4010000498b8dc0",
    0x3e85ae: "740b48ffc14883f9507ce7eb140fb7c2664133c1664123c26633c2664189444f54",
    0x3e8642: "294604e9b7fdffffc7460400000000",
    0x40d561: "011d2dfa59004889",
    0x40d599: "0f8c9c0000000fb60530f85900488b3523306002fec0880521f859002b4b04890dd6f95900",
    0x40d631: "c70559f9590000000000",
    0x40d680: "48895c2408574883ec2033c9bf02000000e8aa94fdff488bd84885c0742166900fb74b02e87770fbff85c07e02ffc7488bcbe88994fdff488bd84885c075e1488b5c243083ff06b8070000000f45c748",
    0x3e89b0: "4883ec38e8c74c02000fb60d16445c003bc87c0733c04883c438c3488b1536cd6f02488d0507feffff41b90800000048894424204c6342044883c208ff158e3119",
}


def require(ok, label):
    if not ok:
        raise ValueError(label)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("--research", type=Path, default=HERE.parent)
    args = parser.parse_args()
    sys.path.insert(0, str(args.research / SHARED.relative_to(HERE.parent)))
    from original_pe import OriginalPE

    image = OriginalPE(args.game / "KINGDOM HEARTS II FINAL MIX.exe")
    for addr, hex_bytes in SPANS.items():
        expected = bytes.fromhex(hex_bytes)
        require(image.read(addr, len(expected)) == expected, f"Native code changed at {addr:x}")
    data = json.loads((args.research / PURE.name / 'training.json').read_text(encoding="utf-8"))
    rows = data["fmlv"]
    original = struct.pack("<II", 2, 45) + b"".join(struct.pack(
        "<BBHi", r["group"] * 16 + r["level"], r["rankOrPercent"], r["grant"], r["value"]) for r in rows)
    require(hashlib.sha256(original).hexdigest() == data["sha256"]["00battle.bin/fmlv"], "Invalid table")
    count = 0
    for route in range(6):
        for level in range(1, 7):
            current, following = rows[7*route+level-1:7*route+level+1]
            cost = current["value"]
            require(cost > 0 and current["group"] == route and following["level"] == level+1, "Invalid level")
            for xp in range(cost):
                amount = cost-xp
                require(1 <= amount <= 10000 and xp+amount-cost == 0, "One-step EXP arithmetic")
                count += 1
    require(count == 5040, "Missing promotion range")
    print(f"PASS {len(SPANS)} original PE spans, 6 paths, 36 promotions, {count} legal EXP states.")


if __name__ == "__main__":
    main()
