"""Verify the jigsaw file and picture dictionary and export their gameplay fields."""
from pathlib import Path
from collections import Counter
import hashlib, json, struct,sys
work=Path(__file__).parent.resolve()
resource_dir=Path(sys.argv[1]) if len(sys.argv)>1 else Path(r'E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-\Modding\openkh\data\kh2')
catalog=Path(sys.argv[2]) if len(sys.argv)>2 else work/'puzzle-sources.json'
data=json.loads(catalog.read_text(encoding='utf-8-sig'))
fingerprints={r['name']:r['sha256'] for r in data['files']}
def checked(name):
    raw=(resource_dir/name).read_bytes()
    assert hashlib.sha256(raw).hexdigest()==fingerprints[name]
    return raw
def member(raw,label):
    assert raw[:4]==b'BAR\x01'
    rows=[struct.unpack_from('<I4sII',raw,16+16*j) for j in range(struct.unpack_from('<I',raw,4)[0])]
    hits=[(pos,sz) for typ,tag,pos,sz in rows if tag==label and pos+sz<=len(raw)]
    assert len(hits)==1
    pos,sz=hits[0];return raw[pos:pos+sz]
loc=checked('15jigsaw.bin')
puzz=member(checked('menu/us/jiminy.bar'), b'puzz')
assert loc[:8]==struct.pack('<II',2,158) and len(loc)>=8+158*10
assert puzz[:4]==b'JMPZ' and struct.unpack_from('<I',puzz,8)[0]==6 and len(puzz)==16+6*16
out=[]
for i in range(158):
    image,part,message,world,room,actor_id,reserved,flag=struct.unpack_from('<BBHBBBBH',loc,8+10*i)
    out.append(dict(image=image,part=part,world=world,room=room,roomPlacementId=actor_id,
                    message=message,requiredStoryFlag=flag,reservedByte=reserved))
assert len(set((a['world'],a['room'],a['roomPlacementId']) for a in out))==158
names=data['puzzles']; pictures=[]
for i,n in enumerate(names):
    image,format_flags,name_id,reward=struct.unpack_from('<BBHH',puzz,16+16*i)
    assert image==i and reward==n['reward']
    positions=[a for a in out if a['image']==image]
    parts=set(a['part'] for a in positions)
    dims=[(3,4),(6,8)][format_flags&15]
    total=dims[0]*dims[1]
    assert parts==set(range(total)) and len(parts)==n['distinctParts']
    assert len(positions)==n['locations']
    pictures.append(dict(id=image,en=n['nameEn'].strip('"'),de=n['nameDe'].strip('"'),
                         columns=dims[0],rows=dims[1],parts=total,formatFlags=format_flags,
                         localizedNameMessage=name_id,rewardId=reward,rewardEn=n['rewardEn'],
                         rewardDe=n['rewardDe'],solvedMask=1<<i,ownedMask=f'0x{(1<<total)-1:X}',
                         placedCount=len(positions)))
assert sum(a['parts'] for a in pictures)==144
outdoc={'originalFiles':{n:fingerprints[n] for n in ('15jigsaw.bin','menu/us/jiminy.bar','msg/us/jm.bar','msg/gr/jm.bar')},
        'pictures':pictures,'placements':out}
(work/'puzzle-layout.json').write_text(json.dumps(outdoc,ensure_ascii=False,indent=2)+'\n',encoding='utf-8', newline='\r\n')
print('158 unique room placement keys, 144 unique picture / part pairs, six separately solved pictures.')
