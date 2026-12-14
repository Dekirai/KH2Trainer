"""Check the rank-dependent glide model against static code and the entire Steam table."""
import sys, hashlib, json, struct, argparse
from pathlib import Path
here = Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'enemy-material-sources-20261208/native'))
from original_pe import OriginalPE
parser=argparse.ArgumentParser()
parser.add_argument("game", type=Path)
parser.add_argument("--source", type=Path, default=here.parents[2])
parser.add_argument("--candidate", type=Path)
args=parser.parse_args()
pe=OriginalPE(args.game/'KINGDOM HEARTS II FINAL MIX.exe')
def check(ok,why):
    if not ok: raise ValueError(why)
spans={0x4235b0:149,0x423650:322,0x4237a0:148,0x423840:220,0x423920:321,0x423b90:36,0x140f50:39,0x3b56e0:138,0x3b5b40:35,0x3b87e0:226,0x3da520:26,0x423a70:254,0x3a81f0:1022,0x3a9ae0:233}
refs=[dict(rva=hex(rva),size=n,sha256=hashlib.sha256(pe.read(rva,n)).hexdigest()) for rva,n in spans.items()]
def at(rva,expected):
    data=bytes.fromhex(expected)
    check(pe.read(rva,len(data))==data,'instruction '+hex(rva))
def call(rva,target):
    op,rel=struct.unpack('<Bi',pe.read(rva,5))
    check(op==0xe8 and rva+5+rel==target,'call '+hex(rva))
# Thresholds are strict. A step at exactly the normal starting height
# branches out, while equality at the stop threshold does not exit.
at(0x3a9b7d,'0f2f47 34 7639')
at(0x4235f8,'f30f1048 38 f30f5fc7 0f2fc8 7634')
at(0x4237da,'f30f5c40 28 0f2fc7 762b')
at(0x423812,'f30f5940 24 f30f1048 2c 0f2fc8 7703')
at(0x423964,'f30f1070 30')
at(0x42398e,'f30f5cfe f30f59c6')
at(0x42399e,'f30f5978 20 f30f58f8')
at(0x623a80,'0000803f')
call(0x423982,0x140f50)
call(0x4239ec,0x4237a0)
call(0x3a9b50,0x3e92d0)
file=args.source/'src/KH2Trainer.Core/Data/MovementLevels.json'
table=json.loads(file.read_text(encoding="utf-8-sig"))
check(len(table)==5 and all(len(row)==17 for row in table),'FMAB dimensions')
raw=struct.pack('<6I',5,24,92,160,228,296)+b''.join(struct.pack('<17f',*row) for row in table)
check(hashlib.sha256(raw).hexdigest()=='271f672628317001f5900926caeee54512d81f5fe161084d85491f8aafcd343e','FMAB mismatch')
check([row[8:15] for row in table]==[
 [16,.015,0,3,.91,60,10],[20,.015,30,2.5,.93,60,10],[24,.015,30,2,.95,60,10],
 [32,.01,30,1,.97,60,10],[64,0,30,0,.98,20,10]],'Glide coefficients')
def f(value):
    return struct.unpack('<f',struct.pack('<f',value))[0]
def sample(rank,height,speed):
    target,slope,floor,cap,carry,start,stop=map(f,table[rank-1][8:15])
    descent=min(f(max(f(height-floor),0)*slope),cap)
    next_speed=f(f(f(1-carry)*target)+f(speed*carry))
    return dict(rank=rank,height=height,speed=speed,aboveStart=height>start,belowStop=height<stop,
                nextSpeed=next_speed,descent=descent)
items=[sample(rank,h,s) for rank in range(1,6) for h in (9,10,20,21,30,60,61,100,400) for s in (0,12,80)]
report=dict(spans=refs,samples=items)
if args.candidate:
    args.candidate.mkdir(exist_ok=False,parents=True)
    (args.candidate/"control.json").write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
else:
    check(json.loads((here/'control.json').read_text(encoding='utf-8-sig'))==report,'Changed glide code or data')
print(f'PASS {len(refs)} IDA spans, {len(items)} Glide cases and 85 FMAB values.')
