from pathlib import Path
import hashlib,json,struct
path=Path(r"E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-\Modding\openkh\data\kh2\00objentry.bin")
data=path.read_bytes();sha=hashlib.sha256(data).hexdigest()
assert sha=='bdff8d46bdb71512792c3bdf352b8c7e1ca8c9aa1ab3c481f0f50f7259ad93a5'
version,count=struct.unpack_from('<II',data);assert(version,count,len(data))==(3,1900,182416)
names=['M_EX020','M_EX050','M_EX950','M_EX010','M_EX060','M_EX130','M_EX500','B_EX100','N_EX650_BTL10']
rows=[]
for i in range(count):
 row=data[8+96*i:8+96*(i+1)]
 model=row[8:40].split(b'\0')[0].decode('ascii')
 if model in names:rows.append(dict(index=i,id=struct.unpack_from('<I',row)[0],type=row[4],model=model,mset=row[40:72].split(b'\0')[0].decode('ascii'),flags72=struct.unpack_from('<I',row,72)[0],hex=row.hex()))
result=dict(source=str(path),sha256=sha,packageWitness='docs/research/timer-audience-operation-20261008/retail-witnesses.json',version=version,count=count,rows=rows)
Path(__file__).with_name('spawn-objentry.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
print(json.dumps(rows,indent=2))
