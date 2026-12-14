"""Reproduce the 13 level curves and character titles directly from the Steam installation."""
from pathlib import Path
import argparse,base64,hashlib,json,struct,subprocess,sys
here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'enemy-material-sources-20261208/native'))
from original_pe import OriginalPE
parser=argparse.ArgumentParser()
parser.add_argument('game',type=Path)
parser.add_argument('--pwsh',default='pwsh')
parser.add_argument('--candidate',type=Path)
parser.add_argument('--source',type=Path,default=here.parents[2])
args=parser.parse_args()
def check(value,why):
    if not value: raise ValueError(why)
def fnv(data):
    h=14695981039346656037
    for b in data:h=((h^b)*1099511628211)&0xffffffffffffffff
    return h
pe=OriginalPE(args.game/'KINGDOM HEARTS II FINAL MIX.exe')
data=subprocess.check_output([args.pwsh,'-NoProfile','-NonInteractive','-File',str(here/'read-levels.ps1'),'-Game',str(args.game)])
raw=json.loads(data.decode('utf-8-sig'))
b=base64.b64decode(raw['Table'])
check(hashlib.sha256(b).hexdigest()=='ee42675f068e1c3d7d20a2deaee3e947f1dce0272dece848c62bcd212e1f582d','lvup')
names=raw['Names']
check([x['Msg'] for x in names]==[x&32767 for x in struct.unpack('<15H',pe.read(0x5C8F62,30))],'name resolution')
check([x['En'] for x in names]==['Sora','Donald','Goofy','Mickey','Auron','Mulan','Aladdin','Jack','Beast','Jack','Simba','Tron','Riku','Roxas','Ping'],'English title IDs')
# Both have "Jack" in the English sys table. Use full names in the selector.
names[7].update(En='Jack Sparrow',De='Jack Sparrow')
names[9].update(En='Jack Skellington',De='Jack Skellington')
tables=[];groups={};cases=0
for id in range(1,14):
    start=4*struct.unpack_from('<I',b,8+id*4)[0]
    check(start==64+(id-1)*1588 and struct.unpack_from('<I',b,start)[0]==99,'block')
    rows=list(struct.iter_unpack('<I4B4H',b[start+4:start+1588]))
    exp=tuple(r[0] for r in rows)
    check(groups.setdefault(exp,min(id,4))==min(id,4),'groups')
    check(exp[-1]==exp[-2]==[2875578,2868214,2843153,2818098][min(3,id-1)],'cap')
    check(id==1 or all(not any(r[5:]) for r in rows),'non-player ability')
    lines=[]
    for i,r in enumerate(rows):
        total=rows[i-1][0] if i else 0
        lines.append(dict(Exp=total,Strength=r[1],Magic=r[2],Defense=r[3],Ap=r[4]))
        if i:
            check(lines[-2]['Exp']<total and r[1:5]!=rows[i-1][1:5],'non-growing step')
            check(all(x>=y for x,y in zip(r[1:5],rows[i-1][1:5])),'negative step')
            cases+=1
    tables.append(lines)
check(len(groups)==4 and cases==1274,'incomplete')
spans={0x3ecf30:472,0x3ed7d0:521,0x3e60c0:36,0x3a14e0:42,0x3e2e60:43,0x3e2e20:26,
       0x3e3830:129,0x3e37a0:17,0x3eda00:42,0x3c1e2d:98,0x3a3c40:33,0x3ed110:123}
pins=[];sample=bytearray()
header=['// Generated from verified Steam level data by party-levels-20261212/verify.py.',
        'constexpr unsigned OriginalTable[]{']
words=struct.unpack('<5177I',b)
for i in range(0,len(words),8):header.append('    '+','.join(map(str,words[i:i+8]))+',')
header+=['};','static_assert(sizeof(OriginalTable)==20708);','constexpr treasure_progress::Pin Decisions[]{']
for rva,size in spans.items():
    code=pe.read(rva,size)
    pins.append(dict(rva=hex(rva),size=size,sha256=hashlib.sha256(code).hexdigest()))
    header.append('    {0x%x,%d,0x%016xULL},'%(rva,size,fnv(code)))
    sample+=code
header+=['};']
fixture=['// Synthetic fixture for the code checks.','constexpr BYTE LevelCode[]{']
for i in range(0,len(sample),24):fixture.append('    '+','.join(str(v) for v in sample[i:i+24])+',')
fixture+=['};']
files={'src/KH2Trainer.Core/Data/PartyLevels.json':json.dumps(dict(Names=names,Tables=tables),ensure_ascii=False,separators=(',',':')),
       'src/KH2Trainer.Bridge/PartyLevelRows.inl':'\n'.join(header),
       'tests/KH2Trainer.Bridge.Tests/PartyLevelFixture.inl':'\n'.join(fixture),
       'docs/research/party-levels-20261212/spans.json':json.dumps(pins,indent=2)}
if args.candidate: args.candidate.mkdir(exist_ok=False,parents=True)
for path,text in files.items():
    if args.candidate:
        p=args.candidate/path
        p.parent.mkdir(parents=True,exist_ok=True)
        p.write_text(text+'\n',encoding='utf-8',newline='\n')
    else:
        check((args.source/path).read_text(encoding='utf-8-sig').strip()==text.strip(),f'Mismatch: {path}')
print(f'Verified {len(names)} names, {len(tables)} records, {len(groups)} EXP curves, {cases} transitions and {len(pins)} code spans.')
