from pathlib import Path
import hashlib,json,struct,sys

def verify(image):
    data=Path(image).read_bytes()
    source=json.loads((Path(__file__).parent/'ida-spans.json').read_text(encoding="utf-8-sig"))
    assert hashlib.sha256(data).hexdigest()==source["steamSha256"],"Unexpected game build"
    nt=struct.unpack_from("<I",data,60)[0]
    table=nt+24+struct.unpack_from("<H",data,nt+20)[0]
    sections=[]
    for i in range(struct.unpack_from("<H",data,nt+6)[0]):
        _,rva,size,offset=struct.unpack_from("<IIII",data,table+40*i+8)
        sections.append((rva,size,offset))
    for row in source["spans"]:
        rva=int(row["rva"],0); n=row["length"]
        base,size,offset=next(s for s in sections if s[0]<=rva and rva+n<=s[0]+s[1])
        start=offset+rva-base
        assert data[start:start+n].hex()==row["hex"],row["label"]
    print(f'{len(source["spans"])} original IDA spans matched, {sum(x["length"] for x in source["spans"])} bytes.')
if __name__=="__main__":
    verify(sys.argv[1])

