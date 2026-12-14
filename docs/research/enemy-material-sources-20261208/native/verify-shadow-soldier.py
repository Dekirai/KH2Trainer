"""Cross-check original image and the source of the two regular enemy reward rows."""
from pathlib import Path
import struct
import json
import hashlib
import re
import argparse
from original_pe import OriginalPE

args=argparse.ArgumentParser(description=__doc__)
args.add_argument("--game", type=Path, required=True)
args.add_argument("--bdx", type=Path, required=True)
args.add_argument("--tables", type=Path, required=True)
args.add_argument("--output", type=Path, required=True)
args=args.parse_args()
here=Path(__file__).resolve().parent
pe=OriginalPE(args.game/"KINGDOM HEARTS II FINAL MIX.exe")
def load(p): return json.loads(p.read_text(encoding="utf-8-sig"))
def code(p): return [s for l in p.read_text(encoding="utf-8-sig").splitlines() if (s:=l.split(";")[0].strip())]
def expect(lines,s):
    seq=[x.strip() for x in s.split("|")]
    candidates=[i for i in range(len(lines)-len(seq)+1) if lines[i:i+len(seq)]==seq]
    assert len(candidates)==1,(seq,candidates)
    return candidates[0]
sites=load(args.bdx/"originals/models.json")["models"]
out=[]
for actor,name,row,initializer,getter,dead,fallthrough in [
    (301,"M_EX010",1,4413,1946,1939,1965),(302,"M_EX020",2,4838,1608,1601,1627)]:
    group=[m for m in sites if re.fullmatch("obj/"+name+r"(?:_\w+)?\.mdlx",m["path"])]
    for model in group:
        h=model["scripts"][0]["sha256"]
        raw=(args.bdx/"originals"/(h+".bdx")).read_bytes()
        assert hashlib.sha256(raw).hexdigest()==h
        ls=code(args.bdx/"decoded"/(h+".bdscript"))
        assert ls.count("syscall 1, 92")==1 
        expect(ls, "push.d.sp 0|push "+str(32+row)+"|push "+str(row)+"|push.s 300|push.s "+str(400+row*100)+"|push.s 8|push 4|push.s 0.7|push.s 0.35|jal 4, L"+str(initializer))
        pos=expect(ls, f"L{initializer}:|pop.sp 4|pop.sp 8|pop.sp 12|pop.sp 16|pop.sp 20|pop.sp 24|pop.sp 28|pop.sp 32|pop.sp 0")
        expect(ls[pos:], "push.d.sp 0|push.d.sp 32|push 0|syscall 2, 9|push.d.sp 0|push 28|add|push.d.sp 28|memcpy 0")
        expect(ls, f"L{dead}:|pop.sp 0|push.d.sp 0|jal 4, L{getter}|ret")
        expect(ls, f"L{getter}:|pop.sp 0|push.d.sp.d 28|push 0|sub|sgez|beqz L{fallthrough}|push.d.sp 0|push.d.sp.d 28|syscall 1, 92")
        label=next(ls[i-1][3:-1] for i,line in enumerate(ls) if line.startswith("db 'dead',") and ls[i-1].startswith("TXT"))
        expect(ls, f"push.bd L{label}|push 196908|push L{dead}|"+"|".join(["push 0"]*8)+"|syscall 1, 6")
        out.append(dict(path=model["path"],objectIds=[a["id"] for a in model["actors"]],bdx=h,przt=row,sheet=32+row))
pr=load(args.bdx/"prizes-retail.json")["rows"]
assert [[(i["id"],i["pct"]) for i in next(r["items"] for r in pr if r["row"]==k)] for k in (1,2)]==[[(280,8),(349,4)],[(280,4)]]
en=(args.tables/"enmp.bin").read_bytes()
assert struct.unpack_from("<II",en)==(2,229) and (len(en)-8)//229==92
assert all(struct.unpack_from("<H",en,8+92*i+88)[0]==0 for i in range(229))
callers={}
for rva,target in [(0x410ccb,0x3b6170),(0x42c97d,0x3b6170),(0x3b622b,0x3dc170),(0x3dc1be,0x3ecc70)]:
    # Hex-Rays can attribute a call to its preceding setup instruction. The raw instruction is within this bounded window.
    raw=pe.read(rva,25)
    hits=[j for j in range(len(raw)-4) if raw[j] in (0xE8,0xE9) and rva+j+5+struct.unpack_from("<i",raw,j+1)[0]==target]
    assert len(hits)==1,(hex(rva),hex(target),raw.hex())
    a=hits[0];callers[hex(rva+a)]={"target":hex(target),"bytes":raw[a:a+5].hex()}
trapRva=7689072+16*92
assert struct.unpack("<Q",pe.read(trapRva,8))[0]==0x14042C960
result={"imageSha256":hashlib.sha256(pe.data).hexdigest(),"enmpRowsWithPrize":0,
        "enmpRows":229,"prztTrapDescriptorRva":hex(trapRva),"rawControlTransfers":callers,"models":out}
assert result==load(here/"shadow-soldier-verified.json"), "Derived native evidence differs from the reference"
args.output.write_text(json.dumps(result,indent=2)+"\n",encoding="utf-8")
print("Confirmed",len(out),"object models and",len(callers),"native transfers.")

