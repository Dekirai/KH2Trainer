"""Regenerate narrowly bounded original-byte pins; never runs game code."""
from pathlib import Path
import json, hashlib
ROOT=Path(r'C:\Users\shinz\source\repos\KH2Trainer')
source=ROOT/'artifacts/rea-mechanics-20261102/combat/verify_consumers.py'
exec(source.read_text().split('specs=[')[0])
specs=[('rea-mechanics-20261102',n) for n in ['3CEA4E','3CEB97','3CED30','3D2FE0','3EB2D0','411183','3D2212','419D90']]
specs += [('rea-expansion-20261101',n) for n in ['3cae60','3ca700','3cad00','3cab00']]
specs += [('rea-followup-20261102',n) for n in ['3D4960','410EFA','3CE980']]
pins={};records=[]
for folder,name in specs:
 p=ROOT/'artifacts'/folder/'functions'/('0x140'+name+'.json')
 j=json.loads(p.read_text(encoding='utf-8-sig'));r=j['normalized_result']
 assert j['subject']['digest']['sha256']==view_digest
 addresses=[int(x.split(':')[0],16) for x in r['assembly']]
 start=min(addresses);end=addresses[-1]+decode(addresses[-1]).size
 if start==0x1403D2FE0:end=0x1403D3500 # verified 14-DWORD switch tail
 if start==0x1403CED30:end=0x1403CED92 # verified original class jump/index tables
 if start==0x1403CE980:end=0x1403CE9DE # four DWORD targets at9BC, 18 byte indices at9CC
 raw=read(start,end-start);pins[start]=raw
 records.append({'capture':p.relative_to(ROOT).as_posix(),'captureSha256':hashlib.sha256(p.read_bytes()).hexdigest(),
                 'start':hex(start),'bytes':len(raw),'sha256':hashlib.sha256(raw).hexdigest(),
                 'scope':'Contiguous original bytes from reported listing head to stated end, including bounded switch data where noted; not a claim of complete semantic coverage.'})
pins[0x140419D80]=read(0x140419D80,11)
for site,disp in [(0x14041103f,200),(0x1403D2212,208)]:
 ins=decode(site);assert ins.mnemonic=='call' and ins.operands[0].mem.disp==disp and ins.size==7
out=['// Generated from original retail SHA256 '+digest, '// See mechanics-implementation-20261102/combat/pin-evidence.json.',
     'struct Pin { uintptr_t rva; const BYTE* bytes; size_t size; };']
for address,raw in sorted(pins.items()):
 out.append('static const BYTE pin_%X[]={'%(address-BASE))
 for i in range(0,len(raw),24):out.append('    '+','.join('0x%02x'%b for b in raw[i:i+24])+',')
 out.append('};')
out.append('static const Pin kPins[]={')
for address,raw in sorted(pins.items()):
 rva=address-BASE;out.append('    {0x%X,pin_%X,sizeof(pin_%X)},'%(rva,rva,rva))
out.append('};')
(ROOT/'src/KH2Trainer.Bridge/MechanicsCombatPins.inl').write_text('\n'.join(out)+'\n')
here=ROOT/'docs/research/mechanics-implementation-20261102/combat'
(here/'pin-evidence.json').write_text(json.dumps({'success':True,'originalSha256':digest,'nativeViewSha256':view_digest,
 'pins':records,'additionalThunk':{'address':'0x140419D80','bytes':11,'sha256':hashlib.sha256(pins[0x140419D80]).hexdigest()},
 'nativeReturnAddresses':['0x140411046','0x1403D2219'],'totalPinnedBytes':sum(map(len,pins.values()))},indent=2)+'\n')
print('Generated',len(pins),'pins;',sum(map(len,pins.values())),'original bytes.')
