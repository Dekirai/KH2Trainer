"""Check retail evidence and optionally reproduce the short trainer lookup table."""
import argparse
import hashlib
import json
import struct
from pathlib import Path


ROOT = Path(__file__).resolve().parent
EXE_HASH = "9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed"
NATIVE = (
    (0x3A4571, 59, "90b9db6b17a96db43ad111a84d28a05735e57720c1473eca8127ba883cf68566"),
    (0x3F0040, 4, "cbc18d5e3d66ae414162c4a417b073a375f2804b50567d073ef1c62e50d8d523"),
    (0x3A3BD0, 35, "f977b5f7c01026d4511260990c60a6522561b89f2fe7fab96ceeb9a66728286f"),
    (0x3FC806, 162, "42f3d51ca6575892c86a7ee91c5eb6dda9b5602853d30cfc396b58bf1064888e"),
    (0x3FCE10, 150, "a91305db14af95986c08e505364e4a1b98607145198ebc012a227e59e5219241"),
)
# Spawn-model and journal-title pairs. Xemnas is explicitly named by the mission.
TARGETS = {
    21: ("BB11_MS102", (("B_BB100", 12028), ("B_BB130", 12026))),
    22: ("BB05_MS104B", (("B_BB110", 12030),)),
    24: ("MU08_MS204", (("B_MU120", 12042),)),
    68: ("AL03_MS103", (("B_AL100_FIRE", 12022), ("B_AL100_ICE", 12024))),
    71: ("BB05_MS104A", (("B_BB120", 12032),)),
    74: ("HE07_MS103", (("B_HE020", 11650),)),
    93: ("MU09_MS108", (("B_MU100", 11706),)),
    153: ("BB15_MS203", (("B_EX130", 13903),)),
    227: ("HE18_MS108", (("B_HE100", 11652),)),
    270: ("EH24_MS110", ()),
    300: ("CA18_MS202", (("B_CA050", 12036),)),
}


def require(ok, message):
    if not ok:
        raise ValueError(message)


def check_native(exe):
    blob = exe.read_bytes()
    require(hashlib.sha256(blob).hexdigest() == EXE_HASH, "Steam executable differs")
    pe = struct.unpack_from("<I", blob, 0x3C)[0]
    ns = struct.unpack_from("<H", blob, pe + 6)[0]
    base = pe + 24 + struct.unpack_from("<H", blob, pe + 20)[0]
    sections = [struct.unpack_from("<III", blob, base + i*40 + 12) for i in range(ns)]
    for rva, size, sha in NATIVE:
        start = next(raw + rva - va for va, length, raw in sections if va <= rva <= va+length-size)
        require(hashlib.sha256(blob[start:start+size]).hexdigest() == sha, f"Native span {rva:X}")


def check_catalog(doc):
    rows = doc["allUsDescriptors"]
    require(len(rows) == len({row["name"] for row in rows}) == 303, "US mission inventory differs")
    require(set(doc["regionCounts"]) == {"us", "gr", "fr", "it", "sp"}, "Missing language")
    for region in doc["regionCounts"].values():
        require(region == {"descriptors": 303, "permit": 11}, "Regional descriptor counts differ")
    for region in doc["additionalAreaRegions"].values():
        require((region["areas"], region["scripts"], region["programs"], region["loads"]) ==
                (doc["areaCount"], doc["areaScriptCount"], doc["areaProgramCount"], doc["areaMissionCommands"])
                and not region["differences"], "Regional mission programs differ")
    require(not doc["failedScripts"], "Incomplete US area script scan")
    by_id = {row["missionId"]: row for row in doc["permitted"]}
    allowed = {r["name"] for r in rows if r["descriptor"]["flags"] & 0x200}
    require(allowed == {name for name, _ in TARGETS.values()} and set(by_id) == set(TARGETS), "Permitted missions differ")
    # A name next to a numeric ID is useful only if no other mission file shares that ID.
    for r in rows:
        mid = r["descriptor"]["missionId"]
        if mid in TARGETS:
            require(r["name"] == TARGETS[mid][0], f"Mission ID {mid} ambiguous")
    result = []
    for mid, (archive, models) in TARGETS.items():
        row = by_id[mid]
        require(row["name"] == archive and row["flags"] & 0x200 and row["programs"], archive)
        require(len(row["languages"]) == 5, archive + " languages")
        require(len({x["objectiveMessage"] for x in row["languages"].values()}) == 1, archive + " objective ID")
        by_language = {"en": [], "de": []}
        for program in row["programs"]:
            require(program["roomEn"] and program["roomDe"], archive + " room")
            for locale in ("en", "de"):
                names = []
                if models:
                    for model, msg in models:
                        choices = {title[locale] for a in program["actors"] if a["model"] == model
                                   for title in a["journal"] if title["model"] in (model, model + "_GM") and title["message"] == msg}
                        require(len(choices) == 1 and None not in choices, f"{archive} {locale} {model} {msg}")
                        names.append(choices.pop())
                else:
                    require(mid == 270 and "Xemnas" in row["objective" + locale.title()], "Xemnas objective missing")
                    names.append("Xemnas")
                by_language[locale].append(" & ".join(names))
        require(all(len(set(n)) == 1 for n in by_language.values()), archive + " inconsistent program names")
        p = row["programs"][0]
        result.append(dict(id=mid, archive=archive, en=by_language["en"][0], de=by_language["de"][0],
                           roomEn=p["roomEn"], roomDe=p["roomDe"], objectiveMessage=row["objectiveMessage"],
                           area=p["area"], programs=[v["program"] for v in row["programs"]]))
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--evidence", type=Path, default=ROOT / "mickey-rescue-missions.json")
    parser.add_argument("--exe", type=Path, required=True)
    parser.add_argument("--emit-short", type=Path)
    args = parser.parse_args()
    check_native(args.exe)
    doc = json.loads(args.evidence.read_text(encoding="utf-8-sig"))
    short = check_catalog(doc)
    if args.emit_short:
        args.emit_short.write_text(json.dumps(short, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(f"Matched {len(NATIVE)} native spans, 5 languages, {len(short)} missions and "
          f"{sum(len(x['programs']) for x in short)} rescue-permitting area programs per language.")


if __name__ == "__main__":
    main()
