"""Verify the Steam form-training tables and labels using original, file-backed data only."""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import struct
import subprocess
import sys

HERE = Path(__file__).resolve().parent
SHARED = HERE.parent / "enemy-material-sources-20261208" / "native"
FIXTURE = HERE / "training.json"
FORM_TABLE, RANK_TABLE = 0x5C5D08, 0x5C9030
ORIGINAL = {
    "00battle.bin": "1968de0b23e8883a133982c755ac2a6c97fa9514a92f287f537d1eb0d8d3b200",
    "03system.bin": "fd4b8469ae33b337304198382c19e5562dabd11b72546a548070baef2daf4204",
    "msg/us/sys.bar": "ea2ebef9d7fe394fafd55de64ac78b2c7894e73010fe866acc4b70b1f8e17c72",
    "msg/gr/sys.bar": "1d0be3816f723a7561d34884aa648fc15ada82cbfa0e2e6177b9a427a9a156a5",
}


def require(condition, label):
    if not condition:
        raise ValueError(label)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def read_pe(game, native):
    # Use the same hash-gated PE reader as the enemy-material study.
    sys.dont_write_bytecode = True
    spec = importlib.util.spec_from_file_location("original_pe", native / "original_pe.py")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    pe = mod.OriginalPE(game / "KINGDOM HEARTS II FINAL MIX.exe")
    forms = list(struct.unpack("<6H", pe.read(FORM_TABLE, 12)))
    growth = [list(row) for row in struct.iter_unpack("<5H", pe.read(RANK_TABLE, 50))]
    require(forms == [0, 26, 27, 563, 31, 29], "Drive item table")
    require(growth == [[0, *range(n, n+4)] for n in (94, 98, 564, 102, 106)], "Growth table")
    return {"sha256": digest(pe.data), "formRva": hex(FORM_TABLE), "forms": forms,
            "growthRva": hex(RANK_TABLE), "growth": growth}


def verify_rows(result):
    for name, expected in ORIGINAL.items():
        require(result["sha256"][name] == expected, f"Original mismatch for {name}")
    pe = result["exe"]
    growth = [v for group in pe["growth"] for v in group if v]
    forms = pe["forms"][1:]
    summons = result["summonItems"]
    require(summons == [383, 159, 25, 160], "Summon unlock IDs")
    require(result["itemCount"] == 535 and result["commandCount"] == 751, "Row counts")
    levels = result["fmlv"]
    require(len(levels) == 45, "fmlv row count")
    reconstructed = bytearray(struct.pack("<II", 2, 45))
    grants = []
    for i, row in enumerate(levels):
        group, index = divmod(i, 7)
        require((row["row"], row["group"], row["level"]) == (i, group, index+1), f"fmlv row {i}")
        rank, grant, value = row["rankOrPercent"], row["grant"], row["value"]
        reconstructed += struct.pack("<BBHi", 16*group + index+1, rank, grant, value)
        if group == 6:
            require((rank, grant, value) == [(25, 0, 10), (10, 0, 5), (0, 0, 0)][index], "Anti tier")
            continue
        require((value > 0) if index < 6 else (value == 0), f"Cost at row {i}")
        require(rank == (index//2+1 if group else 0), f"Growth rank at row {i}")
        require(bool(grant) == bool(group and index % 2), f"Grant at row {i}")
        if grant:
            grants.append(grant)
    require(digest(reconstructed) == result["sha256"]["00battle.bin/fmlv"], "fmlv reconstruction")
    require(grants == [385, 162, 162, 386, 412, 413, 568, 405, 407, 387, 163, 163, 388, 398, 398],
            "Drive grants")
    items = {item["id"]: item for item in result["items"]}
    require(len(items) == len(result["items"]) == 41 and set(items) == set(forms+summons+growth+grants),
            "Missing, duplicate or unrequested item ID")
    for n, (key, slot) in enumerate(zip(summons+forms, [3, 36, 0, 37, 1, 2, 83, 6, 4])):
        it = items[key]
        require((it["row"], it["kind"], it["flags"], it["slot"]) ==
                (148+n, 20 if n < 4 else 21, 1, slot), f"Unlock item {key}")
    for key in growth+grants:
        it = items[key]
        require((it["kind"], it["flags"], it["slot"]) == (19, 0, 0), f"Ability {key}")
    require([(r["id"], r["row"]) for r in result["commands"]] ==
            [(686, 650), (700, 655), (703, 658), (706, 661)], "Command IDs and rows")
    for record in result["items"] + result["commands"]:
        require(record["title"] & 0x8000 and record["en"].strip() and record["de"].strip(),
                f"Missing localized title for {record['id']}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path, help="Steam installation folder")
    parser.add_argument("--pwsh", default="pwsh", help="PowerShell 7.4+ executable")
    parser.add_argument("--openkh", type=Path, help="Alternate OpenKh assembly directory")
    parser.add_argument("--native", type=Path, default=SHARED, help="Folder containing original_pe.py")
    parser.add_argument("--candidate", type=Path, help="Write a new comparison file instead of verifying")
    args = parser.parse_args()
    game = args.game.resolve()
    exe = read_pe(game, args.native)
    keys = exe["forms"][1:] + [v for group in exe["growth"] for v in group if v]
    cmd = [args.pwsh, "-NoProfile", "-NonInteractive", "-File", str(HERE / "read-training.ps1"),
           "-Game", str(game), "-PeItemIds", ",".join(map(str, keys))]
    if args.openkh:
        cmd.extend(["-OpenKh", str(args.openkh.resolve())])
    tables = json.loads(subprocess.check_output(cmd))
    found = {"exe": exe, **tables}
    verify_rows(found)
    if args.candidate:
        # Never overwrite existing files.
        with args.candidate.open("xb") as out:
            out.write((json.dumps(found, ensure_ascii=False, indent=2, sort_keys=True)+"\n").encode("utf-8"))
        print("Wrote comparison file", args.candidate)
        return
    expected = json.loads(FIXTURE.read_text(encoding="utf-8"))
    require(expected == found, "Comparison failed for " + ", ".join(sorted(
        k for k in set(expected) | set(found) if expected.get(k) != found.get(k))))
    print("PASS 45 fmlv rows (7 summon, 35 Drive, 3 Anti), 15 grants (12 distinct), "
          "20 growth IDs, 9 unlock items, 4 commands; all EN/DE titles match.")
    print("training.json SHA-256", digest(FIXTURE.read_bytes()))


if __name__ == "__main__":
    main()
