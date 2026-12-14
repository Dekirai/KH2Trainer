from pathlib import Path
import concurrent.futures as cf, hashlib, json,os,subprocess,sys
root=Path(os.environ["KH2_DROP_WORK"]).resolve()
orig=root
out=root/"decoded"
out.mkdir(exist_ok=True)
tool=Path(sys.argv[1]).resolve(strict=True)
models=json.loads((root/"originals/models.json").read_text(encoding="utf-8-sig"))
hashes=sorted({s["sha256"] for entry in models["models"] for s in entry["scripts"]})
evidence=[{"hash":value} for value in hashes]
# VM words for syscall 1, 92. Subsequent proofs also check the decoded opcode,
# call registration and exact original per-script word address.
code=bytes.fromhex("4a005c00")
def inspect(s):
    f=orig/"originals"/(s["hash"]+".bdx")
    data=f.read_bytes()
    assert hashlib.sha256(data).hexdigest()==s["hash"]
    pcs=[(x-16)//2 for x in range(16,len(data)-3,2) if data.startswith(code,x)]
    item=dict(hash=s["hash"],name=data[:16].split(b"\0",1)[0].decode("ascii"),possiblePcs=pcs)
    if pcs:
        o=out/(s["hash"]+".bdscript")
        subprocess.run([str(tool),"decode","-r","-b",str(f),str(o)],check=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
        lines=o.read_text(encoding="utf-8-sig").splitlines()
        item["decodedLines"]=[i+1 for i,line in enumerate(lines) if line.lstrip().startswith("syscall 1, 92 ")]
    return item
with cf.ThreadPoolExecutor(max_workers=5) as pool:
    records=list(pool.map(inspect,evidence))
(root/"decode-index.json").write_text(json.dumps(dict(code=code.hex(),scripts=records),indent=2)+"\n")
print(len(records),"scripts;",sum(bool(s["possiblePcs"]) for s in records),"with physical call words;",sum(len(s.get("decodedLines",[])) for s in records),"decoded sites")