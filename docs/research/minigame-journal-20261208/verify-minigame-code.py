"""Verify the documented IDA spans against a local, original Steam executable."""
import argparse
import hashlib
import json
from pathlib import Path
import struct


def verify(executable: Path, manifest: Path):
    evidence=json.loads(manifest.read_text(encoding="utf-8"))
    data=executable.read_bytes()
    if hashlib.sha256(data).hexdigest()!=evidence["originalSha256"]:
        raise ValueError("Unexpected executable")
    pe=struct.unpack_from("<I",data,60)[0]
    sections=struct.unpack_from("<H",data,pe+6)[0]
    directory=pe+24+struct.unpack_from("<H",data,pe+20)[0]
    spans=[struct.unpack_from("<III",data,directory+i*40+12) for i in range(sections)]
    count=0
    for target in evidence["spans"]:
        rva=int(target["rva"],16)
        n=target["size"]
        section=next((s for s in spans if s[0]<=rva and rva+n<=s[0]+s[1]),None)
        if section is None:
            raise ValueError(f"No original file section for {rva:#x}")
        start,_,raw=section
        excerpt=data[raw+rva-start:raw+rva-start+n]
        if len(excerpt)!=n or hashlib.sha256(excerpt).hexdigest()!=target["sha256"]:
            raise ValueError(f"Original disagrees with IDA at {rva:#x}")
        if "fnv64" in target:
            value=14695981039346656037
            for b in excerpt:
                value=((value^b)*1099511628211)&0xffffffffffffffff
            if f"{value:016x}"!=target["fnv64"]:
                raise ValueError(f"Original disagrees with production pin at {rva:#x}")
        count+=n
    print(f"Matched {len(evidence['spans'])} IDA spans and {count} original executable bytes.")


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("original",type=Path)
    verify(parser.parse_args().original,Path(__file__).with_name("minigame-ida-spans.json"))


