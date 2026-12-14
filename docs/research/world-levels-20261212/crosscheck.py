"""Verify original bytes against the data consumed by the trainer, without starting KH2."""
import hashlib, json, re, struct
from pathlib import Path

here = Path(__file__).resolve().parent
trainer = here.parents[2]
load = lambda file: json.loads(file.read_bytes())
proof = load(here / 'encounters.json')
data = load(trainer / 'src/KH2Trainer.Core/Data/WorldLevels.json')
fixture = (trainer / 'tests/KH2Trainer.Bridge.Tests/WorldLevelFixture.inl').read_text()
parts = re.findall(r'const BYTE bytes\[\]=\{([\d,\s]+)\};', fixture)
btlv, lvpm, *code = [bytes(int(s) for s in re.findall(r'\d+', body)) for body in parts]
assert len(code) == 7 and len(btlv) == 648 and len(lvpm) == 1188
assert hashlib.sha256(btlv).hexdigest() == proof['btlv']
assert hashlib.sha256(lvpm).hexdigest() == proof['lvpm']
assert struct.unpack_from('<II',btlv) == (1,20)
assert [struct.unpack_from('<H',lvpm,offset)[0] for offset in range(10,len(lvpm),12)] == data['BaseXp']
assert data['BaseXp'][48] == 381 and set(data['BaseXp'][49:]) == {400}
native_rows = list(struct.iter_unpack('<II19B5x',btlv[8:]))
assert [dict(Bit=bit,Trigger=trigger,Values=values) for bit,trigger,*values in native_rows] == data['Rows']
assert sum(1 << r[0] for r in native_rows) == 0x1ffdff
assert len(proof['rooms']) == 112 and proof['regions'] == 578
for place in data['Places']:
    assert any(r['room']==place['Key'] and r['world']==place['World'] and
        r['first']['class'] in ('ZAKO','L_ZAKO') for r in proof['rooms'])
worlds = [x['World'] for x in data['Places']]
assert worlds == [2,4,5,6,7,8,10,12,13,14,16,17,18]

# All mathematical subsets, regardless of story reachability. Native byte additions
# versus wide managed sums. Every original column fits a byte even with all flags set.
invalid = bytearray(1<<20)
for w in range(19):
    sums = [0]
    native = bytes([0])
    for row,raw in zip(data['Rows'],native_rows):
        delta = raw[w+2]
        native += native.translate(bytes((x+delta)&255 for x in range(256)))
        sums += [x+row['Values'][w] for x in sums]
    assert len(sums)==1<<20 and max(sums)<=207 and bytes(sums)==native
    if w in worlds:
        for index, value in enumerate(sums):
            if value > 99: invalid[index] = 1
print("Matched",19*(1<<20),"byte sums and all 99 LVPM rows.")
print(sum(invalid),"of",1<<20,"mathematical flag combinations exceed the regular combat level table.")
