"""Join original battle placements, Jiminy names and material chests by their native identities."""
import json
import re
import sys
from collections import defaultdict
from pathlib import Path

root = Path(__file__).resolve().parent
source = Path(sys.argv[1]) if len(sys.argv) > 1 else root
out = Path(sys.argv[2]) if len(sys.argv) > 2 else source / "material-sources.json"

def load(name):
    return json.loads((source / name).read_text(encoding="utf-8-sig"))

def clean(text):
    if isinstance(text, str):
        text = re.sub(r"\{:width [0-9]+\}", "", text)
    assert isinstance(text, str) and text.strip() and not re.search(r"[{}\x00-\x1f]", text), text
    return text

def unique(rows, key):
    result = {r[key]: r for r in rows}
    assert len(result) == len(rows), key
    return result

area, treasure, recipe = load("encounter-evidence.json"), load("chest-evidence.json"), load("recipe-evidence.json")
assert len(area["rooms"]) == 289 and len(area["enemies"]) == 290 and len(area["prizes"]) == 184
assert len(treasure["chests"]) == 317 and len(recipe["materials"]) == 60
items = unique(area["itemLabels"], "id")
materials = unique(recipe["materials"], "id")
rooms = unique(area["rooms"], "key")
actors = unique(area["enemies"], "objectId")
sites = defaultdict(set)
used = set()
for key, room in rooms.items():
    assert room["btlSemanticEn"] == room["btlSemanticDe"] and not room["alternateLinks"], key
    for link in room["links"]:
        assert link["op"] in ("Spawn", "RandomSpawn", "CasualSpawn", "SpawnAlt"), key
        assert link["set"] and link["programCommands"] and link["objects"], key
        for oid in link["objects"]:
            assert oid in actors
            sites[oid].add(key)
            used.add(key)

enemies = []
for oid, actor in sorted(actors.items()):
    # Jiminy can have multiple story/journal rows carrying the same localized title.
    variants = {(n["en"], n["de"]) for n in actor["journal"]}
    en, de = (None, None)
    if len(variants) == 1:
        en, de = next(iter(variants))
        clean(en)
        clean(de)
    enemies.append(dict(objectId=oid, model=actor["model"], en=en, de=de, roomKeys=sorted(sites[oid])))

def names(row):
    return dict(id=row["id"], en=clean(row["en"]), de=clean(row["de"]))

material_labels = []
for i, m in sorted(materials.items()):
    assert names(m) == names(items[i]), i
    material_labels.append(names(m))
chests = []
world_codes = {r["world"]: r["code"] for r in treasure["worlds"]}
for c in sorted(treasure["chests"], key=lambda r: r["id"]):
    if c["item"] not in materials:
        continue
    key = f"{world_codes[c['world']]}{c['room']:02d}"
    room, item = rooms[key], items[c["item"]]
    for lang, field in (("us", "en"), ("gr", "de")):
        assert c["name"][lang]["room"] == room[field] and c["name"][lang]["item"] == item[field]
    used.add(key)
    chests.append(dict(id=c["id"], openedBit=c["openedBit"], item=c["item"], roomKey=key, roomSlot=c["roomChestIndex"]))
assert len(chests) == len(unique(chests, "openedBit")) == 160
world_ids = sorted({rooms[key]["world"] for key in used})
base_world = {w["code"]: w for w in area["worlds"] if w["code"] != "jm"}
worlds = []
for wid in world_ids:
    code = next(key[:2] for key in sorted(used) if rooms[key]["world"] == wid)
    w = base_world[code]
    entry = dict(world=wid, en=clean(w["en"]), de=clean(w["de"]))
    if w["altEn"] and w["altEn"] != w["en"]:
        entry.update(alternateEn=clean(w["altEn"]), alternateDe=clean(w["altDe"]))
    worlds.append(entry)
room_list = [dict(key=key, world=rooms[key]["world"], room=rooms[key]["room"], en=clean(rooms[key]["en"]), de=clean(rooms[key]["de"])) for key in sorted(used)]
prizes = []
for row in sorted(area["prizes"], key=lambda p: p["row"]):
    if not row["items"]:
        continue
    result = []
    for slot in row["items"]:
        assert 0 < slot["pct"] <= 100 and slot["id"], row
        result.append(dict(**names(items[slot["id"]]), percent=slot["pct"]))
    prizes.append(dict(row=row["row"], items=result))
packed = dict(schema=1, worlds=worlds, rooms=room_list, materials=material_labels, chests=chests, enemies=enemies, prizes=prizes)
out.write_text(json.dumps(packed, ensure_ascii=False, separators=(",", ":"))+"\n", encoding="utf-8")
print("Packed", {k: len(v) for k,v in packed.items() if isinstance(v, list)})
