from pathlib import Path
import json, struct, hashlib
root=Path(__file__).resolve().parents[3]
out=Path(__file__).resolve().parent
original=Path(r"E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-\KINGDOM HEARTS II FINAL MIX.exe").read_bytes()
assert hashlib.sha256(original).hexdigest()=="9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed"
pe=struct.unpack_from("<I",original,0x3c)[0]
sections=pe+24+struct.unpack_from("<H",original,pe+20)[0]
def read(rva,n):
 for i in range(struct.unpack_from("<H",original,pe+6)[0]):
  p=sections+40*i
  va,raw,off=struct.unpack_from("<III",original,p+12)
  if va<=rva and rva+n<=va+raw:return original[off+rva-va:off+rva-va+n]
 raise ValueError(hex(rva))
rows=[]
for vtable in (0x5C9DF8,):
 vals=struct.unpack("<8Q",read(vtable,64))
 print("vtable",hex(vtable),[hex(x) for x in vals])
 rows.append({"vtable":hex(vtable),"entries":[hex(x) for x in vals]})
(out/"original-vtable.json").write_text(json.dumps(rows,indent=2)+"\n",encoding="utf-8")

# Seed actual reaction-angle readers, not arbitrary nearby function names.
exception_rva,exception_size=struct.unpack_from("<II",original,pe+24+112+3*8)
pdata=read(exception_rva,exception_size)
ranges=[struct.unpack_from("<III",pdata,i)[:2] for i in range(0,len(pdata)-11,12)]
for i in range(struct.unpack_from("<H",original,pe+6)[0]):
 p=sections+40*i
 if original[p:p+8].split(b"\0")[0]!=b".text":continue
 va,raw,off=struct.unpack_from("<III",original,p+12)
 data=original[off:off+raw]
 for disp in (1488,1144):
  needle=struct.pack("<I",disp);at=0
  while True:
   at=data.find(needle,at)
   if at<0:break
   rva=va+at
   if 0x1e0000<=rva<=0x210000:
    containing=next(((a,b) for a,b in ranges if a<=rva<b),None)
    print("reaction seed",disp,hex(rva),data[max(at-5,0):at+9].hex(),[hex(x) for x in containing] if containing else None)
   at+=1

selected={
 0x19D340:1,0x19D3D0:1,0x19CBA0:1,0x19D5A0:1,0x19DF80:1,
 0x164520:2,0x1654D0:2,0x166100:2,0x165110:2,
 0x3FA790:4,0x3FA860:4,0x3F9F20:4,0x3FA4C0:4,0x3FA880:4,
 0x1FFE80:8,0x1FDA40:8,0x200440:8,
 0x1DE0C0:16,0x1DD510:16,0x1DEB50:16,0x1DC5B0:16,0x1E0880:16,
 0x19CE40:16,0x19CFB0:16,0x1A8E60:16,0x4AD240:16,0x4AD2C0:16,0x4AD390:16
}
inventory={}
for line in (root/"docs/research/coverage/function_status.jsonl").read_text(encoding="utf-8-sig").splitlines():
 item=json.loads(line);addr=int(item["address"],16)-0x140000000
 if addr in selected:inventory[addr]=item["size"]
# REA identifies1E0880 as the shared tail chunk of1DC5B0 (last RET1E08BD).
# The top-level function inventory intentionally lists only its14-byte head.
inventory[0x1E0880]=0x3E
assert len(inventory)==len(selected)
text=["// Generated from the SHA256-pinned original. See world/generate_pins.py.",
      "namespace discovery_world_pins {",
      "struct Pin { uintptr_t rva; const BYTE* bytes; size_t size; unsigned group; };"]
manifest=[]
for addr,group in selected.items():
 data=read(addr,inventory[addr])
 name=f"code_{addr:x}"
 text.append(f"constexpr BYTE {name}[]={{"+",".join(f"0x{x:02x}" for x in data)+"};")
 manifest.append({"rva":hex(addr),"size":len(data),"sha256":hashlib.sha256(data).hexdigest(),"group":group})
text.append("constexpr Pin Pins[]={")
for addr,group in selected.items():text.append(f"{{0x{addr:X},code_{addr:x},sizeof(code_{addr:x}),{group}}},")
text.extend(["};","}",""])
(root/"src/KH2Trainer.Bridge/DiscoveryWorldPins.inl").write_text("\n".join(text),encoding="utf-8")
(out/"pin-manifest.json").write_text(json.dumps(manifest,indent=2)+"\n",encoding="utf-8")
print("Generated",len(manifest),"pins",sum(x["size"] for x in manifest),"bytes")



