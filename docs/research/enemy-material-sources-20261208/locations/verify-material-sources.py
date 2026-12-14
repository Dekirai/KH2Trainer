"""Verify retail binary layouts and representative links independently of the OpenKh decoder."""
from pathlib import Path
import hashlib
import base64
import json
import struct
import sys
base = Path(__file__).resolve().parent
game = Path(sys.argv[1])
if len(sys.argv) > 2:
    base = Path(sys.argv[2])
raw_proofs = json.load(sys.stdin)
def read(name): return json.loads((base / name).read_text(encoding="utf-8-sig"))
p, raw = read("material-sources.json"), read("encounter-evidence.json")
sha = lambda b: hashlib.sha256(b).hexdigest()
hashes = {r["asset"]: r["sha256"] for r in raw["sources"]}
for r in raw["rooms"]:
    for lang, suffix in (("us","En"),("gr","De")):
        hashes[f"ard/{lang}/{r['key']}.ard"] = r["sha" + suffix]
def original(path):
    b = base64.b64decode(raw_proofs[path], validate=True)
    assert sha(b) == hashes[path], path
    return b
def member(path, name, kind):
    b = original(path)
    assert b[:4] == b"BAR\1"
    count, = struct.unpack_from("<I", b, 4)
    hits = []
    for i in range(count):
        ty, index, tag, off, size = struct.unpack_from("<HH4sII", b, 16+16*i)
        if ty == kind and tag.rstrip(b"\0").decode() == name:
            assert index == 0 and off+size <= len(b)
            hits.append(b[off:off+size])
    assert len(hits) == 1, (path, name, kind)
    return hits[0]
def verify_btl(path, pid, spawn, enemy):
    b = member(path, "btl", 13)
    i, found = 0, False
    while i + 4 <= len(b):
        ident, size = struct.unpack_from("<HH", b, i)
        if ident == 0xffff: break
        assert size >= 4 and i+size <= len(b)
        if ident == pid:
            pos = i+4
            while pos < i+size:
                op, words = struct.unpack_from("<HH", b, pos)
                end = pos+4+4*words
                assert end <= i+size
                if op == 0 and words == 1 and b[pos+4:end] == spawn.encode(): found = True
                pos = end
        i += size
    assert found, (path, pid, spawn)
    entities = member(path, spawn, 12)
    groups, = struct.unpack_from("<I", entities, 4)
    pos, ids = 8, set()
    for _ in range(groups):
        count, events, paths, returns, signals = struct.unpack_from("<5H", entities, pos+4)
        assert paths == returns == signals == 0  # property of these two specific anchors
        pos+=44
        ids.update(struct.unpack_from("<I",entities,pos+64*i)[0] for i in range(count))
        pos+=64*(count+events)
    assert pos==len(entities)
    assert enemy in ids, (path, pid, spawn, enemy, ids)
for region in ("us","gr"):
    verify_btl(f"ard/{region}/bb06.ard", 1, "b_00", 302)
    verify_btl(f"ard/{region}/bb06.ard", 2, "b_01", 301)

known_mat = {m["id"] for m in p["materials"]}
trsr = member("03system.bin", "trsr", 2)
version, n = struct.unpack_from("<HH", trsr)
assert (version, n, len(trsr)) == (3,430,5164)
expected = set()
byworld = {r["world"]:r["key"][:2] for r in p["rooms"]}
for i in range(n):
    ident,item,kind,world,room,slot,flag,bit = struct.unpack_from("<HHBBBBHH",trsr,4+12*i)
    if kind == 0 and item in known_mat:
        expected.add((ident,item,f"{byworld[world]}{room:02d}",slot,bit))
assert len(expected)==160 and expected=={(c["id"],c["item"],c["roomKey"],c["roomSlot"],c["openedBit"]) for c in p["chests"]}
assert len({r[1] for r in expected}) == 36

przt=member("00battle.bin","przt",2)
version,n=struct.unpack_from("<II",przt)
assert (version,n,len(przt)) == (2,184,4424)
pr={}
for i in range(n):
    off=8+24*i
    row,=struct.unpack_from("<H",przt,off)
    goods=[struct.unpack_from("<HH",przt,off+12+slot*4) for slot in range(3)]
    if any(item for item,pct in goods): pr[row]=[(item,pct) for item,pct in goods if item]
assert pr=={r["row"]:[(g["id"],g["percent"]) for g in r["items"]] for r in p["prizes"]}
assert pr[1]==[(280,8),(349,4)] and 123 not in pr

obj=original("00objentry.bin"); v,n=struct.unpack_from("<II",obj)
assert (v,n)==(3,1900)
obj_models={struct.unpack_from("<I",obj,8+96*i)[0]:obj[16+96*i:48+96*i].split(b"\0")[0].decode("ascii") for i in range(n)}
actor={e["objectId"]:e for e in p["enemies"]}
assert all(obj_models[k]==a["model"] for k,a in actor.items())
assert (actor[301]["en"], actor[301]["de"],len(actor[301]["roomKeys"])) == ("Soldier","Klappersoldat",33)
assert (actor[302]["en"], actor[302]["de"],len(actor[302]["roomKeys"])) == ("Shadow","Schattenlurch",42)
assert actor[1838]["model"]=="M_EX010_NM" and actor[1838]["en"] is None and len(actor[1838]["roomKeys"])==3
assert len([a for a in actor.values() if a["en"] and a["roomKeys"]])==91
assert len([r for r in raw["rooms"] if r["links"]])==166
exe_hash=sha((game/"KINGDOM HEARTS II FINAL MIX.exe").read_bytes())
assert exe_hash=="9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed"
print("Verified exact native build, 290 object/model IDs, 4 localized battle-program and spawn-entity witnesses, all 160 chests, all 184 PRZT records and isolated costume IDs.")
