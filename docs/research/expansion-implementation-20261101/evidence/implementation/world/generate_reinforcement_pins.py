from pathlib import Path
import json, struct, hashlib

root=Path(__file__).resolve().parents[3]
out=Path(__file__).parent
exe=Path(r'E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-\KINGDOM HEARTS II FINAL MIX.exe').read_bytes()
assert hashlib.sha256(exe).hexdigest()=='9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed'
pe=struct.unpack_from('<I',exe,60)[0];section=pe+24+struct.unpack_from('<H',exe,pe+20)[0]
def read(rva,n):
 for i in range(struct.unpack_from('<H',exe,pe+6)[0]):
  p=section+40*i;va,rs,fo=struct.unpack_from('<III',exe,p+12)
  if va<=rva and rva+n<=va+rs:return exe[fo+rva-va:fo+rva-va+n]
 raise ValueError(hex(rva))

# Full recorded function bodies; retirement is separately checked when spawn
# admission has become unavailable. The normal destructor is never called here.
spawn=[0x3DF930,0x3DFEB0,0x152430,0x419E30,0x3DB840,0x411700,0x410940,
 0x3D2DA0,0x3DA940,0x3B3200,0x419AE0,0x4117D0,0x3DACB0,0x3B44D0,
 0x3E1730,0x3E1240,0x3E1840,0x3E1790,0x431A70,0x411350,0x3C0280,
 0x3C0010,0x3C2240,0x3EBF30,0x3EE8A0,0x3EE8C0,0x3E0160,0x3E63D0,
 0x3E6120,0x3E0AB0,0x3E0B50,0x3E0BD0,0x1501D0,0x3A09B0,0x3F95F0,
 0x39CC40,0x39E1E0,0x39DBB0,0x3A1F00,0x3A6420,0x14F740,0x19C2B0,
 0x1063D0,0x106940,0x0FDDC0,0x0FDCB0]
retire=[0x419B40,0x3D36D0,0x3D24B0,0x3D0EB0,0x3B4700,0x3CA530,
 0x3E1A00,0x3C7300,0x419B90,0x3DAC30,0x3B4420,0x419BA0,0x411800,
 0x3B45C0,0x3BF300,0x3A1EE0,0x4AD240,0x4AD270]
sizes={int(x['address'],16)-0x140000000:x['size'] for x in
 (json.loads(l) for l in (root/'docs/research/coverage/function_status.jsonl').read_text(encoding='utf-8-sig').splitlines())}
text=['// Generated from the SHA256-pinned original PE and verified loose assets.',
 '// See world/generate_reinforcement_pins.py and REINFORCEMENT_CONTRACT.txt.',
 'namespace admission_pins {','struct Pin { uintptr_t rva; const BYTE* bytes; SIZE_T size; };']
manifest=[]
def array(name,data):
 text.append(f'constexpr BYTE {name}[]={{')
 for j in range(0,len(data),24):text.append('    '+','.join(f'0x{x:02x}' for x in data[j:j+24])+',')
 text.append('};')
for r in dict.fromkeys(spawn+retire):
 b=read(r,sizes[r]);array(f'code_{r:X}',b)
 manifest.append({'rva':hex(r),'size':len(b),'sha256':hashlib.sha256(b).hexdigest(),'group':'retirement' if r in retire else 'spawn'})
for name,group in [('Spawn',spawn),('Retire',retire)]:
 text.append(f'constexpr Pin {name}[]={{'+','.join(f'{{0x{r:X},code_{r:X},sizeof(code_{r:X})}}' for r in group)+'};')
rows=json.loads((root/'artifacts/rea-implementation-20261101/scripts/spawn-objentry.json').read_text(encoding='utf-8-sig'))
scripts=json.loads((out/'spawn-status-scripts.json').read_text(encoding='utf-8-sig'))
assets=Path(r'E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-\Modding\openkh\data\kh2')
models=[]
for id,name,param,motion,count in [(301,'M_EX010',33,108,26),(303,'M_EX050',35,112,27)]:
 row=next(x for x in rows['rows'] if x['id']==id)
 s=next(x['source'] for x in scripts if x['source']['name']==name.lower())
 asset=(assets/s['asset']).read_bytes();assert hashlib.sha256(asset).hexdigest()==s['assetSha256']
 script=asset[s['offset']:s['offset']+s['length']];assert hashlib.sha256(script).hexdigest()==s['scriptSha256']
 array(f'object_{id}',bytes.fromhex(row['hex']));array(f'script_{id}',script)
 models.append({'id':id,'param':param,'model':name,'scriptSha256':s['scriptSha256'],'size':len(script), 'actionCount':count, 'motionWorkOffset':motion})
text.append('struct Model { unsigned id,param,motionOffset,actions; const char* name; const BYTE* object; const BYTE* script; SIZE_T scriptSize; };')
text.append('constexpr Model Models[]={'+','.join(f'{{{m["id"]},{m["param"]},{m["motionWorkOffset"]},{m["actionCount"]},"{m["model"]}",object_{m["id"]},script_{m["id"]},sizeof(script_{m["id"]})}}' for m in models)+'};')
text.append('}')
(root/'src/KH2Trainer.Bridge/ReinforcementPins.inl').write_text('\n'.join(text)+'\n',encoding='utf-8')
(out/'reinforcement-pins.json').write_text(json.dumps({'native':manifest,'models':models},indent=2)+'\n',encoding='utf-8')
print('Generated',len(manifest),'native bodies,',sum(x['size'] for x in manifest),'bytes; exact original scripts',sum(x['size'] for x in models),'bytes')
