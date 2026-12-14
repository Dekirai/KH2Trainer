"""Index only this static sub-study. Does not update product or global coverage."""
import hashlib
import json
import struct
from pathlib import Path

HERE = Path(__file__).resolve().parent
BASE = HERE.parent
ROOT = HERE.parents[2]
addresses = ['156f10','3f7880','3cae60','3ca700','42c6f0','42c770','42b130','42b1d0',
             '14de30','15f250','3cab00','3cad00','3df930','3b9c60','13fd20','142080','1a8e60','14e380',
             '41e830','1dd170']
functions=[]
for a in addresses:
    path=BASE/'functions'/f'0x140{a}.json'
    raw=path.read_bytes();d=json.loads(raw)
    functions.append(dict(address=f'0x140{a}',path=str(path),sha256=hashlib.sha256(raw).hexdigest(),
                          evidenceId=d['evidence_id'],
                          limitations=d['normalized_result']['limitations']))
catalog=json.loads((ROOT/'src/KH2Trainer.Core/Data/BdxNativeCalls.json').read_text(encoding='utf-8'))['descriptors']
ctx=json.loads((HERE/'action-seed-script-context.json').read_text())
original=Path(r'E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-\KINGDOM HEARTS II FINAL MIX.exe')
raw=original.read_bytes(); sha=hashlib.sha256(raw).hexdigest()
assert sha=='9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed'
pe=struct.unpack_from('<I',raw,60)[0]; count=struct.unpack_from('<H',raw,pe+6)[0]; opt=struct.unpack_from('<H',raw,pe+20)[0]
sections=[]
for i in range(count):
    p=pe+24+opt+i*40
    vs,va,rs,off=struct.unpack_from('<IIII',raw,p+8)
    sections.append((va,rs,off))
constants=[]
for rva,size in ((0x623df0,16),(0x623b78,4)):
    va,rs,off=next(s for s in sections if s[0]<=rva<s[0]+s[1])
    b=raw[off+rva-va:off+rva-va+size]
    constants.append(dict(rva=hex(rva),bytes=b.hex(),floats=struct.unpack('<'+'f'*(size//4),b)))
result=dict(date='2026-11-01',originalPath=str(original),originalSha256=sha,
            derivedProvenance='../input/provenance.json',staticOnly=True,
            nativeProcedureCount=len(functions),functions=functions,originalConstants=constants,
            catalogAtRead=dict(descriptors=len(catalog),named=sum(bool(x['name'])for x in catalog)),
            selectedScriptScope=dict(uniqueScripts=ctx['uniqueScripts'],calls=ctx['callCounts'],limits=ctx['limits']),
            reportSha256=hashlib.sha256((HERE/'report.txt').read_bytes()).hexdigest(),
            conclusion='Three freshly deepened mod mechanisms; native sound reward is an existing-evidence product gap; directional impulse remains an explicitly qualified candidate.')
(HERE/'evidence-index.json').write_text(json.dumps(result,indent=2),encoding='utf-8')
print(json.dumps({k:result[k] for k in ('nativeProcedureCount','catalogAtRead','originalConstants','conclusion')},indent=2))
