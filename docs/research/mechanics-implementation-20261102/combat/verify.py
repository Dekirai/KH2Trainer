"""Read-only original/capture/source verification; writes only this report JSON."""
from pathlib import Path
import json, hashlib, re, struct
ROOT=Path(r'C:\Users\shinz\source\repos\KH2Trainer')
old=ROOT/'artifacts/rea-mechanics-20261102/combat/verify_consumers.py'
exec(old.read_text().split('specs=[')[0])
here=ROOT/'docs/research/mechanics-implementation-20261102/combat'
header=ROOT/'src/KH2Trainer.Bridge/MechanicsCombatPins.inl'
text=header.read_text()
pins=[]
for name,body in re.findall(r'static const BYTE pin_([0-9A-F]+)\[\]=\{(.*?)\};',text,re.S):
 raw=bytes(int(x,16) for x in re.findall(r'0x([0-9a-f]{2})',body))
 rva=int(name,16);assert raw==read(BASE+rva,len(raw))
 assert '{0x%X,pin_%X,sizeof(pin_%X)}'%(rva,rva,rva) in text
 pins.append({'rva':hex(rva),'bytes':len(raw),'sha256':hashlib.sha256(raw).hexdigest()})
assert len(pins)==16 and sum(p['bytes'] for p in pins)==4743
capture_report=json.loads((here/'pin-evidence.json').read_text())
for p in capture_report['pins']:
 assert hashlib.sha256((ROOT/p['capture']).read_bytes()).hexdigest()==p['captureSha256']
 assert hashlib.sha256(read(int(p['start'],16),p['bytes'])).hexdigest()==p['sha256']
assert struct.unpack('<Q',read(BASE+0x7528E8,8))[0]==BASE+0x5D2D68
assert struct.unpack('<Q',read(BASE+0x5D2D68+200,8))[0]==BASE+0x419D80
assert struct.unpack('<Q',read(BASE+0x5D2D68+208,8))[0]==BASE+0x419D90
edges=[]
for address,slot in [(BASE+0x41103f,200),(BASE+0x3D2212,208)]:
 d=decode(address);assert d.mnemonic=='call' and d.operands[0].type==X86_OP_MEM and d.operands[0].mem.disp==slot
 edges.append({'call':hex(address),'slot':slot,'return':hex(address+d.size),'bytes':d.bytes.hex()})
assert read(BASE+0x411046,6).hex()=='488bd7488bcb'
assert decode(BASE+0x41104c).operands[0].imm==BASE+0x3D2FD0
assert decode(BASE+0x419D86).operands[0].imm==BASE+0x3D2FE0
assert decode(BASE+0x419D9C).operands[0].imm==BASE+0x411060
classes=[]
for jump,index,returns in [(0x3CE9BC,0x3CE9CC,{0x3CE9A7:1,0x3CE9AD:3,0x3CE9B3:4,0x3CE9B9:None}),
                          (0x3CED70,0x3CED80,{0x3CED5B:1,0x3CED61:3,0x3CED67:4,0x3CED6D:None})]:
 targets=struct.unpack('<4I',read(BASE+jump,16));indices=read(BASE+index,18)
 result=[]
 for code in range(256):
  value=code
  if 1<=code<=18:
   native=returns[targets[indices[code-1]]]
   if native is not None:value=native
  expected=1 if code in [1,12] else 3 if code in [3,6,8,10,13,16,18] else 4 if code in [4,7,9,11,15,17] else code
  assert value==expected;result.append(value)
 classes.append(result)
assert classes[0]==classes[1]
log=ROOT/'artifacts/mechanics-combat-native/native-MechanicsCombatTests.txt'
logs=log.read_text(encoding='utf-8-sig');m=re.search(r'MechanicsCombatTests: (\d+) checks, (\d+) failures',logs)
assert m and int(m[1])==381 and int(m[2])==0 and not re.search(r'warning C\d+|error C\d+',logs)
files=['src/KH2Trainer.Bridge/MechanicsCombatFeatures.inl','src/KH2Trainer.Bridge/MechanicsCombatPins.inl',
 'src/KH2Trainer.Bridge/MechanicsAttackTableSupport.inl','tests/KH2Trainer.Bridge.Tests/MechanicsCombatTests.cpp']
result={'success':True,'originalSha256':digest,'nativeViewSha256':view_digest,
 'originalAndViewDifferenceRestrictedToClrDirectory':True,'pinCount':len(pins),'pinnedOriginalBytes':sum(p['bytes'] for p in pins),
 'pins':pins,'descriptorRva':'0x7528E8','vtableRva':'0x5D2D68','nativeEdges':edges,
 'hitLifetimeWitness':'41103F calls Enemy+200; the same Hit pointer in RDI is passed at411046/41104C to3D2FD0 after return. The wrapper accepts only this return boundary.',
 'classModelCases':512,'fixtureChecks':int(m[1]),'fixtureFailures':0,'productionCompile':'Passed /W4 without warnings in the same native suite run.',
 'sourceFiles':[{'path':p,'sha256':hashlib.sha256((ROOT/p).read_bytes()).hexdigest()} for p in files],
 'fixtureLog':str(log.relative_to(ROOT)),'fixtureLogSha256':hashlib.sha256(log.read_bytes()).hexdigest(),
 'limits':['No live KH2/Twitch test.','Pins cover stated original-byte spans, not transitive function semantics.',
 'REA procedure.body.available=false; complete whole-binary coverage is not claimed.',
 'Contact admission only repeats a newly observed currently registered action with an empty native queue.',
 'Only currently locked living ordinary Enemy actors; skips unchanged or unrecognized native movement.']}
(here/'verification.json').write_text(json.dumps(result,indent=2)+'\n')
print('Combat original verification:16 pins /4743 bytes /512 class cases; native fixture381/0; success.')
