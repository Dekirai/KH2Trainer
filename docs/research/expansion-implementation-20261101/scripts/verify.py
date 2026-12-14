"""Check retail code bytes only; no game or stored script execution."""
from pathlib import Path
import hashlib,json,re,struct
here=Path(__file__).resolve().parent
root=here.parents[3]
original=Path(r'E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-\KINGDOM HEARTS II FINAL MIX.exe')
data=original.read_bytes();sha=hashlib.sha256(data).hexdigest()
assert sha=='9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed'
pe=struct.unpack_from('<I',data,60)[0];optional=struct.unpack_from('<H',data,pe+20)[0]
sections=[]
for i in range(struct.unpack_from('<H',data,pe+6)[0]):
 p=pe+24+optional+40*i;vs,va,rawsize,offset=struct.unpack_from('<IIII',data,p+8);sections.append((va,rawsize,offset))
def read(rva,size):
 for va,length,offset in sections:
  if va<=rva and rva+size<=va+length:return data[offset+rva-va:offset+rva-va+size]
 raise ValueError(hex(rva))
source=root/'src/KH2Trainer.Bridge/ScriptExpansionPins.inl'
text=source.read_text(encoding='utf-8')
arrays={name:bytes(int(b,16) for b in re.findall(r'0x([0-9a-fA-F]{2})\b',body))
        for name,body in re.findall(r'constexpr BYTE (\w+)\[\]=\{(.*?)\};',text,re.S)}
manifest=json.loads((root/'artifacts/rea-implementation-20261101/scripts/pins-manifest.json').read_text())
functions=[]
for row in manifest['functions']:
 rva=int(row['rva'],16);body=read(rva,row['size']);name=f'pin_{rva:X}'
 assert arrays[name]==body and hashlib.sha256(body).hexdigest()==row['sha256'],row['rva']
 evidence=json.loads((root/row['evidence']).read_text(encoding='utf-8-sig'))
 assert evidence['subject']['digest']['sha256']=='9db0eb1344f04711b48940e098d92f46c00890df4c8a02f3080f0f26ec9be3dc'
 functions.append(dict(row,evidence_id=evidence['evidence_id']))
fade_vtable=int(manifest['fadeVtable'],16)
for i,virtual in enumerate(manifest['virtuals']):
 address=int(virtual,16)
 assert struct.unpack('<Q',read(fade_vtable+8*i,8))[0]==address
 assert arrays[f'FadeVirtual{i}']==read(address-0x140000000,24)
assert struct.unpack('<Q',read(0x5ABA20,8))[0]==0x140136340
assert struct.unpack('<Q',read(0x7528E8,8))[0]==0x1405D2D68
assert struct.unpack('<Q',read(0x5D2D90,8))[0]==0x140419B20
# The observed callback return proceeds to the ordinary motion/physics calls.
assert read(0x3BFEFE,7)==bytes.fromhex('488d8b58010000')
for call,target in [(0x3BFF05,0x3C73C0),(0x3BFF0D,0x3B89A0)]:
 code=read(call,5);assert code[0]==0xE8 and call+5+struct.unpack_from('<i',code,1)[0]==target
sources={}
for name in ['src/KH2Trainer.Bridge/ScriptExpansionFeatures.inl','src/KH2Trainer.Bridge/ScriptExpansionImpulse.inl',
             'src/KH2Trainer.Bridge/ScriptExpansionPins.inl','tests/KH2Trainer.Bridge.Tests/ScriptExpansionTests.cpp']:
 body=(root/name).read_bytes();sources[name]=dict(bytes=len(body),sha256=hashlib.sha256(body).hexdigest())
result=dict(status='pass',scope='Original-retail static byte/provenance verification only; no native execution',
 original=dict(path=str(original),sha256=sha),functionCount=len(functions),functionBytes=sum(f['size'] for f in functions),
 functions=functions,fadeVtable=manifest['fadeVtable'],fadeVirtuals=manifest['virtuals'],
 playbackVtable='0x5aba20',playbackDestructor='0x136340',impulseDescriptor='0x7528e8',impulseCallbackSlot='0x5d2d90',
 impulseCallback='0x419b20',impulseObservedCallerReturn='0x3bfefe',sources=sources,
 fixtureResult=dict(suite='ScriptExpansionTests',checks=454,failures=0,
 note='Recorded isolated MSVC test run in this task; synthetic native callbacks, not a live-game result'),
 limits=['Complete function bytes do not prove complete semantic closure of every indirect call.',
         'No visual/audio/game-FPS result is claimed.',
         'Spawn implementation remains a separate coordinated work package.'])
(here/'pin-provenance.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
print(json.dumps({k:result[k] for k in ['status','functionCount','functionBytes','fixtureResult']},indent=2))
