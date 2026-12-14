"""Recheck original Steam RVAs, localized retail tables, and generated planner data."""

import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import runpy
import struct


HERE = Path(__file__).resolve().parent
EXE_NAME = "KINGDOM HEARTS II FINAL MIX.exe"
EXPECTED_EXE = "9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed"
SECTIONS = {
    "reci": (976, "15df61435d6748e9bc4f350f4fb1aa6c014a4c0670e4a71c084ba2edc620556a"),
    "leve": (128, "5ba3ffcca71689f17559c511b77526065a412bcc93917f629b2d3c82aba484b7"),
    "cond": (672, "b3915b3b33be8643d6da3de49a4142a5acfac7f7ddd132eeb2895c6e3dc48cbe"),
    "exp": (32, "b2ea0b539bb3955dc4fc74ed3732e70128111af083b4aed438a43f984cf378b8"),
}


def read_json(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))


def require(condition, label):
    if not condition:
        raise ValueError(label)


def pe_reader(exe):
    pe, = struct.unpack_from("<I", exe, 0x3c)
    require(exe[pe:pe+4] == b"PE\0\0", "Malformed PE header")
    count, = struct.unpack_from("<H", exe, pe+6)
    header_len, = struct.unpack_from("<H", exe, pe+20)
    start = pe+24+header_len
    sections = [struct.unpack_from("<IIII", exe, start+40*i+8) for i in range(count)]
    def read_rva(rva, size):
        for _, base, raw_size, offset in sections:
            if base <= rva and rva+size <= base+raw_size:
                pos = offset+rva-base
                return exe[pos:pos+size]
        raise ValueError(f"Unmapped RVA {rva:#x}")
    return read_rva


def verify(exe_file, originals, publication):
    exe = exe_file.read_bytes()
    require(hashlib.sha256(exe).hexdigest()==EXPECTED_EXE, "Unexpected Steam executable")
    read_rva = pe_reader(exe)
    spans = read_json(HERE/"ida-spans.json")
    require(len(spans)==24 and len({s["rva"] for s in spans})==24, "Incomplete IDA reference list")
    for span in spans:
        data = read_rva(int(span["rva"],0), span["size"])
        require(hashlib.sha256(data).hexdigest()==span["sha256"], f"IDA mismatch at {span['rva']}")
    specials = struct.unpack("<12H", read_rva(0x5b8588,24))
    require(specials==tuple(range(357,361))+tuple(range(353,357))+tuple(range(349,353)), "Auxiliary material mapping")
    require(read_rva(0x5b85cc,4)==bytes((6,7,8,9)), "Rank-to-perk bits")
    raw = read_json(originals)
    require(len(raw["sources"])==10 and len(set(s["name"] for s in raw["sources"]))==10, "Retail source coverage")
    require({s["region"] for s in raw["tables"]}=={"us","gr","fr","it","sp","fm","uk"}, "Retail locale coverage")
    for region in raw["tables"]:
        actual = {s["tag"]:(s["size"],s["sha256"]) for s in region["sections"]}
        require(actual==SECTIONS, f"Original LP table mismatch in {region['region']}")
    rows = raw["recipes"]
    require([r["ordinal"] for r in rows]==list(range(30)) and len({r["id"] for r in rows})==30, "Recipe slot mapping")
    require(Counter(r["methodCode"] for r in rows)=={0:16,1:6,2:6,3:2}, "Registration categories")
    require(sum(bool(r["upgrade"]) for r in rows)==29, "Upgraded products")
    materials = {m["id"]:m for m in raw["materials"]}
    require(len(materials)==60 and len(raw["materials"])==60, "Material index coverage")
    require(all(m["type"]==16 and m["en"] and m["de"] for m in materials.values()), "Original bilingual materials")
    require(all(3<=len(r["ingredients"])<=6 and all(i["item"]["id"] in materials and i["amount"]>0 for i in r["ingredients"]) for r in rows), "Declared ingredient membership or count")
    require({r["item"]["id"] for r in raw["specialMaterials"]}==set(specials), "Bilingual material tiers")
    require([(r["exp"], r["enable"]) for r in raw["levels"]]==[(0,-1),(40,3),(100,4),(180,5),(280,6),(480,7),(830,8),(1330,2),(1980,9)], "Moogle-level unlocks")
    awards = raw["collectionRewards"]
    require(len(awards)==54, "Collection conditions")
    require([(r["count"],r["rewardId"]) for r in awards if r["type"]=="ShopUpgrade" and r["rewardId"] in (0,1)]==[(5,0),(20,1)], "Free Development awards")
    ultima = rows[29]
    require(ultima["id"]==479 and ultima["upgrade"] is None and ultima["rank"]==3, "Ultima variant information")
    amount = next(i["amount"] for i in ultima["ingredients"] if i["item"]["id"]==361)
    require([(amount+d-1)//d for d in (1,2,4)]==[13,7,4], "Ultima original and discounted Orichalcum+")
    normalized = runpy.run_path(str(HERE/"make-recipe-data.py"))["build"](raw)
    require(normalized==read_json(publication), "Packaged planner data differ from retail tables")
    return {"success":True,"verifiedExeSha256":EXPECTED_EXE,"idaSpans":len(spans),"retailArchives":len(raw["sources"]),
            "locales":len(raw["tables"]),"recipes":len(rows),"improved":29,"materials":len(materials),"levels":9,
            "collectionConditions":len(awards),"matchingPublishedData":True}


if __name__=="__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, default=Path(r"E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-")/EXE_NAME)
    parser.add_argument("--originals", type=Path, default=HERE/"recipe-originals.json")
    parser.add_argument("--planner", type=Path, default=HERE.parents[3]/"src/KH2Trainer/Data/synthesis-recipes.json")
    args = parser.parse_args()
    print(json.dumps(verify(args.exe, args.originals, args.planner), indent=2))
