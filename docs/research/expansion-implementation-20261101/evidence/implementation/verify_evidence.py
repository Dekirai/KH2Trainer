"""Read-only instruction-head verification for this implementation's REA captures."""
from pathlib import Path
import struct,json,hashlib
import capstone
B=Path(__file__).resolve().parent
original=Path(r'E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-\KINGDOM HEARTS II FINAL MIX.exe')
b=original.read_bytes();sha=hashlib.sha256(b).hexdigest()
assert sha=='9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed'
derived=B.parent/'rea-expansion-20261101/input/kh2-native-view.exe';d=derived.read_bytes()
assert b[:0x260]==d[:0x260] and b[0x268:]==d[0x268:] and d[0x260:0x268]==bytes(8)
pe=struct.unpack_from('<I',b,0x3c)[0];n=struct.unpack_from('<H',b,pe+6)[0];opt=pe+24;osz=struct.unpack_from('<H',b,pe+20)[0]
base=struct.unpack_from('<Q',b,opt+24)[0];sections=[]
for i in range(n):
    p=opt+osz+40*i;vs,va,rs,off=struct.unpack_from('<IIII',b,p+8);sections.append((base+va,rs,off))
def read(va,count):
    for start,size,off in sections:
        if start<=va and va+count<=start+size:return b[off+va-start:off+va-start+count]
    raise ValueError(hex(va))
cs=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_64)
seen=set();records=[];unavailable=[]
for path in sorted(B.glob('*/functions/*.json')):
    e=json.loads(path.read_text(encoding='utf-8-sig'));nr=e.get('normalized_result',{});proc=nr.get('procedure',{})
    if not proc.get('address'):unavailable.append(str(path.relative_to(B)));continue
    address=int(proc['address'],16)
    if address in seen:continue
    seen.add(address)
    observations=e.get('raw_result',{}).get('observations',[])
    pages=[o['result'] for o in observations if o['tool']=='disasm']
    lines=[line for page in pages for line in page.get('asm',{}).get('lines',[])]
    instructions=[];directives=[];holes=[];end=None
    for line in lines:
        va=int(line['addr'],16);text=line['instruction']
        if text.split(' ')[0].lower() in {'align','db','dw','dd','dq','dt','byte','word','dword','qword'}:
            directives.append({'address':hex(va),'text':text});continue
        ins=next(cs.disasm(read(va,15),va,count=1),None)
        assert ins is not None,(path,hex(va))
        if end is not None and end!=va:holes.append({'previousEnd':hex(end),'nextHead':hex(va)})
        end=va+ins.size;instructions.append({'address':hex(va),'bytes':ins.bytes.hex(),'mnemonic':ins.mnemonic,'operands':ins.op_str})
    assert instructions,(path,'no instructions')
    done=bool(pages) and pages[-1].get('cursor',{}).get('done') is True
    records.append(dict(address=hex(address),source=str(path.relative_to(B)),evidenceId=e['evidence_id'],instructionHeads=len(instructions),providerDisassemblyDone=done,nonInstructionDirectives=directives,gaps=holes,instructions=instructions))
result=dict(originalPath=str(original),originalSha256=sha,derivedSha256=hashlib.sha256(d).hexdigest(),onlyDifference='eight-byte COM directory at file offset0x260',originalUnchanged=True,uniqueProcedures=len(records),instructionHeads=sum(r['instructionHeads'] for r in records),unavailable=unavailable,capstoneVersion=capstone.__version__,scope='Original instruction heads independently decoded. Gaps/data directives retained; no claim of complete semantic understanding, transitive closure or full binary coverage.',functions=records)
(B/'original-instruction-verification.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
print(json.dumps({k:v for k,v in result.items() if k!='functions'},indent=2))
