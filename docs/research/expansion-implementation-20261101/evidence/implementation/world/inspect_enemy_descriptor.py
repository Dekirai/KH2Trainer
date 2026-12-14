from pathlib import Path
import hashlib,json,struct
path=Path(r'E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-\KINGDOM HEARTS II FINAL MIX.exe')
data=path.read_bytes();digest=hashlib.sha256(data).hexdigest()
assert digest=='9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed'
pe=struct.unpack_from('<I',data,0x3c)[0];sections=pe+24+struct.unpack_from('<H',data,pe+20)[0]
def read(rva,n):
    for i in range(struct.unpack_from('<H',data,pe+6)[0]):
        at=sections+40*i;va,size,offset=struct.unpack_from('<III',data,at+12)
        if va<=rva and rva+n<=va+size:return data[offset+rva-va:offset+rva-va+n]
    raise ValueError(hex(rva))
descriptor=0x7528e8;vtable,=struct.unpack('<Q',read(descriptor,8));raw=read(vtable-0x140000000,160)
result=dict(originalSha256=digest,descriptor=hex(descriptor),vtable=hex(vtable),vtableBytes=raw.hex(),
    slots=[dict(offset=8*i,target=hex(value)) for i,value in enumerate(struct.unpack('<20Q',raw))])
Path(__file__).with_name('enemy-descriptor.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result,indent=2))
