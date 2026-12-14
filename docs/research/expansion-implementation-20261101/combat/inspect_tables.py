from pathlib import Path
import struct,json,hashlib
base=Path(r"E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-\Modding\openkh\data\kh2")
records=[]
for name in ("00battle.bin","03system.bin"):
 p=base/name
 if not p.exists():continue
 b=p.read_bytes()
 print(name,len(b),hashlib.sha256(b).hexdigest())
 count=struct.unpack_from("<I",b,4)[0]
 for i in range(count):
  typ,ind,tag,off,size=struct.unpack_from("<HH4sII",b,16+i*16)
  st=tag.rstrip(b"\0").decode("ascii",errors="replace")
  print(st,typ,off,size)
  if st in ("sumn","limt","cmd"):
   d=b[off:off+size]
   rec={"file":str(p),"sha256":hashlib.sha256(b).hexdigest(),"tag":st,"type":typ,"offset":off,"size":size,"hex":d.hex()}
   records.append(rec)
   n=struct.unpack_from("<I",d,4)[0]
   stride=(len(d)-8)//n if n else 0
   print("records",n,"stride",stride)
   if st!="cmd":
    for j in range(min(n,60)):print(j,d[8+j*stride:8+(j+1)*stride].hex())
out=Path(__file__).resolve().parent/"resource-tables.json"
out.write_text(json.dumps(records,indent=2))

