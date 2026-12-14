"""Join the original resource reports using exact game IDs and the verified BDX award chain."""
from collections import defaultdict
import hashlib, json, struct
from pathlib import Path
import argparse

def read(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))
def join(locations, catalog, recipes, item_bytes, conditional):
    materials = {m["id"]:m for m in locations["materials"]}
    material_order = recipes["Materials"]
    assert set(material_order)==materials.keys() and len(material_order)==60
    enemies = {e["objectId"]:e for e in locations["enemies"]}
    prizes = {r["row"]:r["items"] for r in locations["prizes"]}
    assert len(item_bytes) >= 8 and struct.unpack_from('<I',item_bytes,4)[0] == 535
    item_types={struct.unpack_from('<H',item_bytes,8+n*24)[0]:item_bytes[10+n*24] for n in range(535)}
    assert all(item_types[i]==16 for i in material_order)
    gear={i["id"]:dict(Id=i["id"],En=i["en"],De=i["de"],StockIndex=-1) for row in prizes.values() for i in row if 2<=item_types[i["id"]]<=15}
    rooms = {r["key"]:r for r in locations["rooms"]}
    items = [{"Id":i,"En":materials[i]["en"],"De":materials[i]["de"],"StockIndex":n} for n,i in enumerate(material_order)]
    chests = [{"Id":c["id"],"OpenedBit":c["openedBit"],"Item":c["item"],"RoomKey":c["roomKey"]} for c in sorted(locations["chests"],key=lambda x:x["openedBit"])]
    assert len({c["OpenedBit"] for c in chests})==len(chests)==160
    combined = defaultdict(set)
    modeled = set()
    unnamed = set()
    receipt=[]
    for script in catalog:
        row=script["prizeRow"]
        if not script["items"]:continue
        actual=[(i["id"],i["pct"]) for i in script["items"]]
        expected=[(i["id"],i["percent"]) for i in prizes[row]]
        assert expected==actual, (row,expected,actual)
        drops = defaultdict(list)
        for id,rate in actual:
            if id in materials or id in gear:drops[id].append(rate)
        if not drops:continue
        guards={tuple(d["conditions"]) for d in script["death"]}
        assert len(guards)==1,(script["script"],guards)
        guard,=guards
        if guard==("unit-argument-1-not-1",):
            en="Only in encounters that allow this enemy’s normal drop"
            de="Nur in Kämpfen, die die normale Beute dieses Gegners zulassen"
        elif not guard: en=de=""
        elif guard==("other-branch",): continue
        else: raise ValueError(f'Unreviewed award condition: {guard}')
        for model in script["models"]:
            for actor in model["actors"]:
                oid=actor["id"]
                if oid not in enemies:continue
                enemy=enemies[oid]
                if not enemy["en"] or not enemy["de"]:
                    unnamed.add(oid)
                    continue
                assert model["model"]=="obj/"+enemy["model"]+".mdlx",(model["model"],enemy)
                modeled.add(oid)
                for id,rates in drops.items():
                    key=(id,tuple(rates),enemy["en"],enemy["de"],en,de)
                    combined[key].update(enemy["roomKeys"])
                    receipt.append((script["sha256"],oid,row,id,tuple(rates),tuple(enemy["roomKeys"])))
    for special in conditional:
        row=special["prizeRow"]
        oid=special["objectId"]
        enemy=enemies[oid]
        assert enemy["en"] and enemy["de"] and special["conditionEn"] and special["conditionDe"]
        grouped=defaultdict(list)
        for award in prizes[row]:
            if award["id"] in materials or award["id"] in gear:grouped[award["id"]].append(award["percent"])
        for id,rates in grouped.items():
            key=(id,tuple(rates),enemy["en"],enemy["de"],special["conditionEn"],special["conditionDe"])
            combined[key].update(enemy["roomKeys"])
            modeled.add(oid)
            receipt.append(("conditional",oid,row,id,tuple(rates),tuple(enemy["roomKeys"])))
    result=[]
    for (id,rates,en,de,cond_en,cond_de),keys in sorted(combined.items()):
        result.append(dict(Item=id,Rates=rates,En=en,De=de,ConditionEn=cond_en,ConditionDe=cond_de,Rooms=sorted(keys)))
    room_data=[dict(Key=r["key"],World=r["world"],Room=r["room"],En=r["en"],De=r["de"]) for r in sorted(rooms.values(),key=lambda x:(x["world"],x["room"]))]
    assert any(d["En"]=="Soldier" and d["Item"]==280 and d["Rates"]==(8,) and "mu01" in d["Rooms"] for d in result)
    assert any(d["En"]=="Shadow" and d["Item"]==280 and d["Rates"]==(4,) for d in result)
    eligible={d["Item"] for d in result}
    equipment=[gear[id] for id in sorted(eligible & gear.keys())]
    recipes_out=[]
    for r in recipes["Recipes"]:
        for upgrade,key in [(False,"Product"),(True,"Upgrade")]:
            if r[key] in materials or r[key] in eligible:
                ingredients=[dict(Id=i["Id"],Count=i["Count"]) for i in r["Ingredients"]]
                if upgrade:
                    ingredients.append(dict(Id=357+r["Rank"],Count=1))
                recipes_out.append(dict(Item=r[key],Base=r["Product"],Rank=r["Rank"],Upgraded=upgrade,Ingredients=ingredients))
    stats=dict(verifiedScripts=len(catalog),namedEnemies=len({(d["En"],d["De"]) for d in result}),exactObjects=len(modeled),unnamedObjects=len(unnamed),
               itemEnemyRows=len(result),enemyMaterials=len(eligible & materials.keys()),enemyEquipment=len(equipment),enemyRoomLinks=sum(len(d["Rooms"]) for d in result),chestMaterials=len({c["Item"] for c in chests}))
    return dict(Materials=items,Rooms=room_data,Chests=chests,Drops=result,Equipment=equipment,Recipes=recipes_out),stats,receipt
if __name__=="__main__":
    p=argparse.ArgumentParser()
    for arg in ("locations","catalog","recipes","items","output","audit"):p.add_argument(arg,type=Path)
    p.add_argument('--conditional',type=Path)
    a=p.parse_args()
    resource,stats,receipt=join(read(a.locations),read(a.catalog),read(a.recipes),a.items.read_bytes(),read(a.conditional) if a.conditional else [])
    a.output.write_bytes((json.dumps(resource,ensure_ascii=False,separators=(',',':'))+'\n').encode())
    a.audit.write_text(json.dumps(dict(**stats,sha256=hashlib.sha256(a.output.read_bytes()).hexdigest(),evidence=receipt),indent=2),encoding="utf-8")
    print(stats)
