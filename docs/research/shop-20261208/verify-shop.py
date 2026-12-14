"""Reproduce the merchant catalogue, inspect its route joins, and verify IDA-RVAs against the PE."""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import runpy


HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[2]
BASE=runpy.run_path(str(HERE.parent/"journal-20261208/synthesis/verify-recipe.py"))
load=BASE["read_json"]
require=BASE["require"]


def verify(exe_file,originals,german=None):
    exe=exe_file.read_bytes()
    require(hashlib.sha256(exe).hexdigest()==BASE["EXPECTED_EXE"],"Unexpected Steam EXE")
    read=BASE["pe_reader"](exe)
    spans=load(HERE/"ida-spans.json")
    require(len(spans)==16,"Missing IDA observations")
    for s in spans:
        require(hashlib.sha256(read(int(s["rva"],0),s["size"])).hexdigest()==s["sha256"],s["rva"])
    data=load(originals)
    require(data==load(ROOT/"src/KH2Trainer.Core/Data/MerchantStores.json"),"Embedded merchant catalogue differs")
    if german:
        localized=load(german)
        for shop in localized["Shops"]:
            for place in shop["Places"]:
                ref=next(p for s in data["Shops"] if s["Id"]==shop["Id"] for p in s["Places"] if p["Room"]==place["Room"])
                require(len(place["AreaSha256"])==64,"Missing German area hash")
                place["AreaSha256"]=ref["AreaSha256"]
        require(localized==data,"Regional room, object, native command or program differs")
    shops=data["Shops"]; items=data["Items"]; conditions=data["Conditions"]
    require(len(shops)==21 and {s["Id"] for s in shops}==set(range(21)),"Shop cardinality")
    require({s["Visit"] for s in shops}==set(range(41,57))|set(range(63,67))|{72},"Shop visit flags")
    require(len(items)==59 and len({i["Id"] for i in items})==59 and sum(i["Sell"]==0 for i in items)==24,"Product or sale coverage")
    require(len(conditions)==24 and {c["Flag"] for c in conditions}==set(range(73,97)),"Material flags")
    groups=[g for s in shops for g in s["Groups"]]
    require(len(groups)==333 and sum(len(g["Items"]) for g in groups)==404,"Product edges")
    require(Counter(g["Flag"] for g in groups)=={-1:21,**dict.fromkeys(range(73,97),13)},"Quantity of conditional groups")
    pairs=[p for s in shops for p in s["Places"]]
    sites=[site for p in pairs for site in p["Sites"]]
    require(len(pairs)==28 and len(sites)==30 and len({p["Room"] for p in pairs})==21,"Verified shop locations")
    require(all(p["Shop"]==s["Id"] and p["En"] and p["De"] and len(p["AreaSha256"])==64 for s in shops for p in s["Places"]),"Localized retail rooms")
    require(all(site["Programs"] and site["Command"]>0 for site in sites) and len({site["Command"] for site in sites})==21,"Spawn-program coverage")
    require(all("{:" not in v and v for record in [*items,*shops,*conditions,*pairs] for v in (record["En"],record["De"])),"Residual KH2 message controls")
    return {"verified":True,"idaSpans":len(spans),"stores":len(shops),"uniqueItems":len(items),"inventoryGroups":len(groups),
            "productEntries":404,"visitFlags":21,"materialUnlocks":24,"shopRoomPairs":len(pairs),"placementRecords":len(sites),
            "spawnProgramReferences":sum(len(s["Programs"]) for s in sites),"sourceEqualsPublished":True,"germanPlacementCrosscheck":bool(german)}


if __name__=="__main__":
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--exe",type=Path,default=Path(r"E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-")/BASE["EXE_NAME"])
    cli.add_argument("--originals",type=Path,required=True,help="Fresh read-shop.ps1 output")
    cli.add_argument("--german",type=Path,help="Independent read-shop.ps1 -AreaLocale gr output")
    args=cli.parse_args()
    print(json.dumps(verify(args.exe,args.originals,args.german),indent=2))
