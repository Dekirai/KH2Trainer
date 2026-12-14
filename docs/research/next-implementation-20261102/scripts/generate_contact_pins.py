"""Generate only new contact-window pins from the original PE, never game writes."""
from pathlib import Path
import json,hashlib,struct
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[3]
data=Path(r'E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-\KINGDOM HEARTS II FINAL MIX.exe').read_bytes()
assert hashlib.sha256(data).hexdigest()=='9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed'
pe=struct.unpack_from('<I',data,0x3c)[0];s=pe+24+struct.unpack_from('<H',data,pe+20)[0]
sections=[struct.unpack_from('<III',data,s+40*i+12)for i in range(struct.unpack_from('<H',data,pe+6)[0])]
def read(rva,n):
    for va,size,offset in sections:
        if va<=rva and rva+n<=va+size:return data[offset+rva-va:offset+rva-va+n]
    raise AssertionError(hex(rva))
inventory=[json.loads(x)for x in (ROOT/'docs/research/coverage/function_status.jsonl').read_text().splitlines()]
addresses=[0x3CF600,0x3CF0F0,0x3CF400,0x3CF3A0,0x3CF490,0x3CF770,0x3CF7D0,0x3CF230,0x3CF4B0,0x3CF7F0,0x3CFB10,0x3D23C0,0x3D2060,0x3D2440,0x3D2E50,0x3BF4F0,0x3BAA80,0x3D4880,0x3EB230]
lines=['// Original-bound native contact-window dependencies; see next-implementation-20261102/scripts/contact-pins.json.','#pragma once','namespace contact_window_pins {','struct Pin{uintptr_t rva;const BYTE* bytes;SIZE_T size;};'];pins=[]
for rva in addresses:
    f=next(x for x in inventory if x.get('domain')=='native'and int(x['address'],16)==0x140000000+rva)
    n=f['size'];n=int(n,16)if isinstance(n,str)else n;b=read(rva,n)
    pins.append(dict(rva=rva,size=n,bytes=b.hex()))
    lines.append(f'constexpr BYTE Code{rva:X}[]={{'+','.join(f'0x{x:02X}'for x in b)+'};')
lines.append('constexpr Pin Pins[]={'+','.join('{0x%X,Code%X,sizeof(Code%X)}'%(p['rva'],p['rva'],p['rva'])for p in pins)+'};\n}')
(ROOT/'src/KH2Trainer.Bridge/ContactWindowPins.inl').write_text('\n'.join(lines)+'\n')
(HERE/'contact-pins.json').write_text(json.dumps(dict(success=True,originalSha256=hashlib.sha256(data).hexdigest(),pins=pins),indent=2)+'\n')
print(json.dumps(dict(success=True,pins=len(pins),bytes=sum(x['size']for x in pins))))
