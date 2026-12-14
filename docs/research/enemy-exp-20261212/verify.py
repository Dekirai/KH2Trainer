"""Reproduce the EXP inputs, executable spans and compiled reference values from Steam files."""
from pathlib import Path
import collections, json, struct, hashlib, subprocess, sys, argparse
here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'enemy-material-sources-20261208/native'))
from original_pe import OriginalPE
parser=argparse.ArgumentParser()
parser.add_argument("game", type=Path)
parser.add_argument("--pwsh", default="pwsh")
parser.add_argument("--source", type=Path, default=here.parents[2])
parser.add_argument("--candidate", type=Path, help="Create a new comparison directory instead of verifying.")
args=parser.parse_args()
def check(ok,why):
    if not ok: raise ValueError(why)
game=args.game.resolve()
pe=OriginalPE(game/'KINGDOM HEARTS II FINAL MIX.exe')
# The readout checks these exact routines on the loaded image before publishing.
spans={0x4109b0:320,0x410af0:494,0x3ed110:123,0x3e2e60:43,0x3a3c40:33,0x3d7470:14,0x3ee8c0:8,0x3b5b20:21,
       0x3ba720:46,0x3bfb70:65,0x3ecf30:472,0x3dfeb0:677,0x3e0f10:114}
def fnv(data):
    h=14695981039346656037
    for b in data:h=((h^b)*1099511628211)&0xffffffffffffffff
    return h
data=subprocess.check_output([args.pwsh,"-NoProfile","-NonInteractive","-File",str(here/"read-enemy-xp.ps1"),"-Game",str(game)])
retail=json.loads(data.decode('utf-8-sig'))
check(retail['enmp']=='E56847720AA99A981ACA6F8317BFD4C02ADFEAD653CCD74DA3B7DED302461818' and
      retail['lvpm']=='8B24EB04221674CE3401E8649B78DF4AE34C1310EBA63DB9FA7F0C14FA937A37' and
      retail['objectSha']=='BDFF8D46BDB71512792C3BDF352B8C7E1CA8C9AA1AB3C481F0F50F7259AD93A5' and
      retail['sstm']=='BFB11CFC31892930849256F04B5DF16EF0114F8D898A177B94C543B3906A4276','Steam table mismatch')
rows=retail['enemies']
names=retail['names']
base=retail['defaultXp']
check(len(names)==len({r['Id'] for r in names})==90 and all(v['En'] and v['De'] for v in names),'ambiguous enemy names')
check(len(rows)==229 and all(not (r['bonus'] or r['loot']) for r in rows),'unexpected ENMP fields')
check(len(base)==99 and base[48]==381 and set(base[49:])=={400},'LVPM shape')
check(retail['lowHpThreshold']==0.5 and retail['noExperience']==404,'experience modifiers')
counts=collections.Counter(r['coefficient'] for r in rows)
check(counts=={0:151,15:9,50:10,100:15,150:18,200:22,250:1,300:2,1000:1},'rate distribution')
n=0
for row in rows:
    for lv in base:
        for critical in (False,True):
            x=lv*row['coefficient']
            standard=(x+99)//100
            # The signed decompiler multiply uses only positive inputs on the retail table.
            observed=((x+99)*1374389535)>>37
            if critical and standard:
                standard=max(1,(standard*3)//4)
                observed=max(1,observed*75//100)
            check(standard==observed,'rounding')
            n+=1
check(n==45342,'missing cases')
header=['// Generated from original Steam tables and executable by enemy-exp-20261212/verify.py.',
        'constexpr WORD BaseExp[]{'+','.join(map(str,base))+'};',
        'constexpr unsigned RateRows[]{']
packed=[(r['id']<<16)|r['coefficient'] for r in rows]
for i in range(0,len(packed),8):header.append('    '+','.join('0x%08x'%v for v in packed[i:i+8])+',')
header+=['};','constexpr treasure_progress::Pin Decisions[]{']
fixture=['// Original routine bytes used by synthetic tests of the read-only publisher.','constexpr BYTE EnemyExpBytes[]{']
pins=[]
for rva,size in spans.items():
    raw=pe.read(rva,size)
    pins.append(dict(rva=hex(rva),size=size,sha256=hashlib.sha256(raw).hexdigest()))
    header.append('    {0x%x,%d,0x%016xULL},'%(rva,size,fnv(raw)))
    for i in range(0,size,24):fixture.append('    '+','.join('0x%02x'%x for x in raw[i:i+24])+',')
header+=['};','static_assert(_countof(BaseExp)==99 && _countof(RateRows)==229);']
fixture+=['};']
files={'src/KH2Trainer.Bridge/EnemyExperienceRows.inl':'\n'.join(header),
       'tests/KH2Trainer.Bridge.Tests/EnemyExperienceFixture.inl':'\n'.join(fixture),
       'src/KH2Trainer.Core/Data/EnemyExperience.json':json.dumps(dict(BaseExp=base,Names=names,Rates=packed),ensure_ascii=False,indent=2),
       'docs/research/enemy-exp-20261212/spans.json':json.dumps(pins,indent=2)}
if args.candidate: args.candidate.mkdir(exist_ok=False,parents=True)
for path,text in files.items():
    if args.candidate:
        p=args.candidate/path
        p.parent.mkdir(parents=True,exist_ok=True)
        p.write_text(text+'\n',encoding='utf-8',newline='\n')
    else:
        p=args.source/path
        check(p.read_text(encoding='utf-8-sig').strip()==text.strip(),f'Mismatch: {path}')
print(f'Verified {n} EXP cases, {len(spans)} code spans, {len(names)} enemy names, {len(rows)} ENMP and {len(base)} LVPM rows.')
