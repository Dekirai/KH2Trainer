"""Generate selected original row and native-layout pins. Never modifies game assets."""
from pathlib import Path
import json,hashlib,struct
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[3]
rows=json.loads((ROOT/'artifacts/rea-mechanics-20261102/scripts/atkp-bindings.json').read_text())
lines=['// Generated from original-bound research; see mechanics-implementation-20261102/scripts/pins.json.','#pragma once','namespace mechanics_attack_pins {','struct Row {unsigned index;BYTE bytes[48];};','constexpr Row Rows[]={']
records=[]
for key in [674,629,630,628]:
 g=next(x for x in rows['groups']if x['keyWord']==key)
 for r in g['rows']:
  b=bytes.fromhex(r['rawHex']);lines.append('{'+str(r['row'])+',{' + ','.join(f'0x{x:02X}'for x in b)+'}},');records.append(r)
lines+=['};','struct Pin{uintptr_t rva;const BYTE* bytes;SIZE_T size;};']
d=Path(r'E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-\KINGDOM HEARTS II FINAL MIX.exe').read_bytes()
assert hashlib.sha256(d).hexdigest()=='9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed'
pe=struct.unpack_from('<I',d,0x3c)[0];ss=pe+24+struct.unpack_from('<H',d,pe+20)[0]
sections=[struct.unpack_from('<III',d,ss+40*i+12)for i in range(struct.unpack_from('<H',d,pe+6)[0])]
def read(a,n):
 for va,sz,off in sections:
  if va<=a and a+n<=va+sz:return d[off+a-va:off+a-va+n]
 raise AssertionError(hex(a))
inv=[json.loads(x)for x in (ROOT/'docs/research/coverage/function_status.jsonl').read_text().splitlines()];pins=[]
for rva in [0x3EAFB0,0x3EAFC0,0x3EB010,0x3EB230,0x3E6010]:
 f=next(x for x in inv if x.get('domain')=='native'and int(x['address'],16)==0x140000000+rva)
 size=f['size'];size=int(size,16)if isinstance(size,str)else size;b=read(rva,size);pins.append(dict(rva=rva,size=size,bytes=b.hex()))
 lines.append(f'constexpr BYTE Code{rva:X}[]={{'+','.join(f'0x{x:02X}'for x in b)+'};')
lines.append('constexpr Pin Pins[]={'+','.join('{0x%X,Code%X,sizeof(Code%X)}'%(p['rva'],p['rva'],p['rva'])for p in pins)+'};')
lines.append('}')
(ROOT/'src/KH2Trainer.Bridge/MechanicsAttackPins.inl').write_text('\n'.join(lines)+'\n')
(HERE/'pins.json').write_text(json.dumps(dict(success=True,originalSha256=hashlib.sha256(d).hexdigest(),rows=records,pins=pins,tableSource='artifacts/rea-mechanics-20261102/scripts/atkp-bindings.json'),indent=2)+'\n')
print(json.dumps(dict(success=True,rows=len(records),nativePins=len(pins),nativeBytes=sum(x['size']for x in pins))))
