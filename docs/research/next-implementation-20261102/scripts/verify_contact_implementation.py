"""Read-only original/source/log verification; writes only this round's receipt."""
from pathlib import Path
import hashlib,json,re,struct
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[3]
sha=lambda b:hashlib.sha256(b).hexdigest()
original=Path(r'E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-\KINGDOM HEARTS II FINAL MIX.exe').read_bytes()
assert sha(original)=='9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed'
pe=struct.unpack_from('<I',original,0x3c)[0];start=pe+24+struct.unpack_from('<H',original,pe+20)[0]
sections=[struct.unpack_from('<III',original,start+40*i+12)for i in range(struct.unpack_from('<H',original,pe+6)[0])]
def read(rva,n):
    for va,size,offset in sections:
        if va<=rva and rva+n<=va+size:return original[offset+rva-va:offset+rva-va+n]
    raise AssertionError(hex(rva))
pinfile=ROOT/'src/KH2Trainer.Bridge/ContactWindowPins.inl';text=pinfile.read_text()
metadata=json.loads((HERE/'contact-pins.json').read_text());pins=[]
for p in metadata['pins']:
    body=bytes.fromhex(p['bytes']);assert len(body)==p['size']and body==read(p['rva'],p['size'])
    match=re.search(r'constexpr BYTE Code%X\[\]=\{([^}]+)\};'%p['rva'],text);assert match
    source=bytes(int(x,16)for x in match[1].split(','));assert source==body
    pins.append(dict(rva=hex(p['rva']),size=p['size'],sha256=sha(body)))
assert len(pins)==19 and sum(p['size']for p in pins)==2562
call=read(0x3D23FC,5);assert call[0]==0xe8 and 0x3D2401+struct.unpack('<i',call[1:])[0]==0x3CF600
research=ROOT/'artifacts/rea-next-20261102/combat/verification.json';old=json.loads(research.read_text());assert old['success']
logs=[]
for name,count in [('ContactWindowTests',410),('ContactWindowRouterTests',256)]:
    path=ROOT/f'artifacts/rea-next-implementation-20261102/scripts/test-logs/native-{name}.txt'
    raw=path.read_bytes();s=raw.decode('utf-8-sig');m=re.search(name+r': (\d+) checks, (\d+) failures',s)
    assert m and int(m[1])==count and int(m[2])==0 and 'warning C'not in s and 'error C'not in s
    logs.append(dict(path=path.relative_to(ROOT).as_posix(),sha256=sha(raw),checks=count,failures=0))
sources=[]
for name in ['src/KH2Trainer.Bridge/ContactWindowRouter.h','src/KH2Trainer.Bridge/ContactWindowFeatures.inl',
             'src/KH2Trainer.Bridge/ContactWindowPins.inl','tests/KH2Trainer.Bridge.Tests/ContactWindowRouterTests.cpp',
             'tests/KH2Trainer.Bridge.Tests/ContactWindowTests.cpp']:
    sources.append(dict(path=name,sha256=sha((ROOT/name).read_bytes())))
out=dict(success=True,originalSha256=sha(original),pins=pins,pinBytes=2562,
    sourceCall=dict(rva='0x3D23FC',callee='0x3CF600',returnRva='0x3D2401',bytes=call.hex()),
    priorResearch=dict(path=research.relative_to(ROOT).as_posix(),sha256=sha(research.read_bytes()),dossiers=old['dossiers'],originalHeads=old['originalInstructionHeads'],modelChecks=old['modelChecks']),
    sources=sources,tests=logs,checks=sum(x['checks']for x in logs),productionCompile='TrainerBridge.cpp /W4, included in ContactWindowTests runner log',
    realWindowsExceptionFixture=True,concurrentRealCalls=80000,nativeGameExecuted=False,
    limits=['Pins are exact legacy-inventory byte extents, not a proof of all transitive function bodies.',
            'The Windows fixture runs private test code, never the KH2 executable or an injected game process.',
            'Equal-value foreign writes/ABA at the exact same byte/protection cannot be attributed to a writer.',
            'Once successfully published, the resident route also cannot distinguish a later foreign breakpoint at the same address from an already-raised owned breakpoint.',
            'Active per-contact bounded validation has not been frame-time benchmarked in KH2.'])
(HERE/'verification.json').write_text(json.dumps(out,indent=2)+'\n')
print(json.dumps({k:out[k]for k in ('success','pinBytes','checks','concurrentRealCalls','nativeGameExecuted')}))
