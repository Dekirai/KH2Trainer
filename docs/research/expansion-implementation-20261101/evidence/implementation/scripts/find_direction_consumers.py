from pathlib import Path
import struct,hashlib,json,sys
from capstone import Cs,CS_ARCH_X86,CS_MODE_64,CS_AC_READ
from capstone.x86 import X86_OP_MEM
path=Path(r'E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-\KINGDOM HEARTS II FINAL MIX.exe')
data=path.read_bytes();sha=hashlib.sha256(data).hexdigest()
assert sha=='9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed'
pe=struct.unpack_from('<I',data,60)[0]; opt=struct.unpack_from('<H',data,pe+20)[0]
sections=[]
for i in range(struct.unpack_from('<H',data,pe+6)[0]):
 p=pe+24+opt+40*i;name=data[p:p+8].split(b'\0')[0].decode();vs,va,rs,fo=struct.unpack_from('<IIII',data,p+8)
 sections.append((name,va,rs,fo))
def read(rva,n):
 for name,va,rs,fo in sections:
  if va<=rva and rva+n<=va+rs:return data[fo+rva-va:fo+rva-va+n]
 raise ValueError(hex(rva))
_,pdata,size,_=next(s for s in sections if s[0]=='.pdata')
unwind=read(pdata,size);md=Cs(CS_ARCH_X86,CS_MODE_64);md.detail=True
rows=[]
oneshot='--one-shot' in sys.argv
offsets=[2632,2648] if oneshot else [28]
for i in range(0,size-11,12):
 start,end,_=struct.unpack_from('<III',unwind,i)
 if not 0x3A0000<=start<0x430000 or end<start:continue
 insns=list(md.disasm(read(start,end-start),0x140000000+start))
 hits=[]
 for k,ins in enumerate(insns):
  if any(o.type==X86_OP_MEM and o.mem.disp in offsets and (oneshot or o.access&CS_AC_READ) for o in ins.operands):
   hits.append(dict(address=hex(ins.address),instruction=ins.mnemonic+' '+ins.op_str,context=[hex(x.address)+' '+x.mnemonic+' '+x.op_str for x in insns[max(0,k-5):k+6]]))
 if hits:rows.append(dict(function=hex(0x140000000+start),end=hex(0x140000000+end),hits=hits))
result=dict(source=str(path),sha256=sha,method=f'Original .pdata function spans; Capstone x64 memory-operand displacements{offsets}. Candidate context only, not proven Actor identity.',functions=rows)
Path(__file__).with_name('oneshot-motion-candidates.json' if oneshot else 'direction-consumer-candidates.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
for row in rows:print(row['function'],*[h['address']+' '+h['instruction'] for h in row['hits']],sep=' | ')
