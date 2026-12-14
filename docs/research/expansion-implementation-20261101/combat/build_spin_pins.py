"""Generate original-image guards for the scoped native screen compositor."""
from pathlib import Path
import json,struct,hashlib,re,capstone
root=Path(__file__).resolve().parents[4]
source=Path(r'E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-\KINGDOM HEARTS II FINAL MIX.exe')
b=source.read_bytes();digest=hashlib.sha256(b).hexdigest()
assert digest=='9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed'
pe=struct.unpack_from('<I',b,60)[0];op=pe+24;sections=[]
for i in range(struct.unpack_from('<H',b,pe+6)[0]):
 s=op+struct.unpack_from('<H',b,pe+20)[0]+40*i
 vs,va,rs,ro=struct.unpack_from('<IIII',b,s+8);sections.append((va,max(vs,rs),ro))
def off(r):
 for va,size,ro in sections:
  if va<=r<va+size:return ro+r-va
 raise ValueError(hex(r))
captures={}
for p in (root/'artifacts/rea-implementation-20261101/scripts/functions').glob('*.json'):
 d=json.loads(p.read_text(encoding='utf-8-sig')).get('normalized_result',{})
 if d.get('procedure',{}).get('address') and d.get('assembly'):
  captures[int(d['procedure']['address'],16)-0x140000000]=(p,d)
addresses=[0x154f50,0x15f030,0x15f0d0,0x15f170,0x15f250,0x1606d0,0x160a40,0x160cc0,0x160cd0,0x16d2b0,0x16d600,0x16db30,0x16db70,0x16db90,0x16dba0,0x16dbb0,0x16dbf0,0x16cc60,0x3b6f20]
decoder=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_64)
output=['// Original SHA256: '+digest,'struct Pin { uintptr_t rva; const BYTE* bytes; size_t size; };'];pins=[];manifest=[]
for r in addresses:
 p,d=captures[r];locations=[int(re.match('0x([0-9a-fA-F]+):',line).group(1),16)-0x140000000 for line in d['assembly']]
 assert min(locations)==r
 last=max(locations);ins=next(decoder.disasm(b[off(last):off(last)+15],last));size=last+ins.size-r;assert size<32768
 raw=b[off(r):off(r)+size];output.append(f'static const BYTE pin_{r:X}[]={{')
 output+=['    '+','.join(f'0x{x:02x}' for x in raw[i:i+24])+',' for i in range(0,size,24)]+['};']
 pins.append(f'    {{0x{r:X},pin_{r:X},sizeof(pin_{r:X})}},')
 manifest.append({'rva':hex(r),'bytes':size,'sha256':hashlib.sha256(raw).hexdigest(),'evidence':str(p.relative_to(root))})
assert b[off(0x16d3f0):off(0x16d3f0)+3]==bytes.fromhex('488d05')
vtable=0x16d3f7+struct.unpack_from('<i',b,off(0x16d3f3))[0]
output+=['static const Pin kPins[]={']+pins+['};',f'constexpr uintptr_t QuadVtable=0x{vtable:X};']
(root/'src/KH2Trainer.Bridge/ScreenSpinPins.inl').write_text('\n'.join(output)+'\n')
(Path(__file__).parent/'screen-spin-pin-manifest.json').write_text(json.dumps({'source':str(source),'sha256':digest,'vtable':hex(vtable),'pins':manifest},indent=2))
print('Screen compositor:',len(pins),'guarded bodies;',sum(x['bytes'] for x in manifest),'bytes; vtable',hex(vtable))
