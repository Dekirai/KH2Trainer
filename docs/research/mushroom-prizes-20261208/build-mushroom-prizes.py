from pathlib import Path
import json,re,sys
root=Path(__file__).parent
def read(p): return json.loads(p.read_text(encoding="utf-8-sig"))
def read_code(file):
    return [s for x in file.read_text(encoding="utf-8-sig").splitlines() if (s:=x.split(';')[0].strip())]
def target_info(code):
    ix=code.index('pop.sp.d 184')
    assert code.count('pop.sp.d 184')==1
    label=next(x[:-1] for x in reversed(code[:ix]) if x.endswith(':'))
    p=code.index(label+':')+1
    assert code[p:p+9]==[f'pop.sp {i}' for i in [4,8,12,16,20,24,28,32,0]]
    assert code[p+9:p+25]==[word for a,b in [(32,144),(28,148),(24,152),(20,156),(16,160),(12,184),(8,188),(4,192)] for word in (f'push.d.sp {a}',f'pop.sp.d {b}')]
    sites=[i for i,x in enumerate(code) if re.fullmatch(r'jal \d+, '+label,x)]
    assert len(sites)==1
    at=sites[0]
    assert code[at-9]=='push.d.sp 0'
    values=[int(re.fullmatch(r'push (\d+)',x)[1]) for x in code[at-8:at]]
    assert values[-2] in (0,1) and values[-1]==1
    mode=values[-2]
    # Check the complete point and time ladders including all success/failure destinations.
    for timer in (False,True):
        syscall='syscall 4, '+('40' if timer else '29')
        compare='slez' if timer else 'sgez'
        head=['push 0',syscall,'push.d.sp.d 160','sub',compare]
        choices=[i for i in range(len(code)-5) if code[i:i+5]==head]
        assert len(choices)==1,(timer,choices)
        current=choices[0]; common=None
        for offset,maxrow in [(160,170),(156,169),(152,168),(148,167),(144,166)]:
            assert code[current:current+5]==['push 0',syscall,f'push.d.sp.d {offset}','sub',compare]
            branch=re.fullmatch(r'beqz (L\d+)',code[current+5])[1]
            pos=current+6
            for row in range(maxrow,165,-1):
                assert code[pos:pos+3]==['push.d.sp 0',f'push {row}','syscall 1, 92']
                pos+=3
            if maxrow>166:
                dest=re.fullmatch(r'b (L\d+)',code[pos])[1]
                if common is None: common=dest
                assert dest==common and code[pos+1]==branch+':'
                current=pos+2
            else:
                assert common==branch and (code[pos]==common+':' or code[pos:pos+2]==['b '+common,common+':'])
    return values,sites[0],label

def normal_score_limit(number,code):
    if number!=4:
        return None
    assembly='\n'.join(code)
    for path in (
        'push.d.wp W204\npush 100\njal 4, L239',
        'push.d.sp 4\npop.sp.d 36',
        'L305:\npush 0\nsyscall 4, 29',
        'syscall 4, 6\njal 4, L219',
        'jal 4, L305\njal 4, L219\npush.d.pop 36\nsub\nsgez\nbeqz L559',
        'push.wp W208\npush.bd L8578\nsyscall 1, 8',
        'push.wp W420\npush.bd L8578\npush 100\npush L6512',
        "L8578:\nTXT8578:\ndb 'check',0",
        'push 0\npop.sp.d 112',
        'push.d.sp 0\npush.bd L8265\nsyscall 1, 8',
        "L8265:\nTXT8265:\ndb 'end_good',0,0",
    ):
        assert path in assembly, path
    return 100

def build(source,meta_path,output):
    meta=read(meta_path)
    assert [r["row"] for r in meta["prizes"]]==list(range(166,171))
    ids=[580,581,582,583]
    material=[dict(Id=m["id"],English=m["en"],German=m["de"]) for m in meta["materials"]]
    assert [m["Id"] for m in material]==ids
    totals=[0]*4; awards=[]
    for p in meta["prizes"]:
        for item,rate in p["items"]:
            if item in ids:
                assert rate==100
                totals[ids.index(item)]+=1
        awards.append(totals.copy())
    records=[]
    for n in range(1,13):
        code=read_code(source/f'pilz-{n:02}.bdscript')
        values,_,_=target_info(code)
        thresholds=values[:5];timed=not values[-2]
        target=next(t for t in meta["journal"] if t["gameId"]==27+n)
        assert ("time" if timed else "points")==target["unit"] and target["target"]==thresholds[3]
        records.append(dict(GameId=27+n,Timed=timed,JournalTarget=target["target"],Thresholds=thresholds,NormalScoreLimit=normal_score_limit(n,code)))
    out=dict(Challenges=records,Materials=material,Awards=awards)
    output.write_bytes((json.dumps(out,ensure_ascii=False,indent=2)+'\n').encode())
    print(f'{len(records)} independently decoded configurations, 120 item payout branches, five cumulative material lists.')
if __name__=="__main__":
    build(Path(sys.argv[1]),Path(sys.argv[2]),Path(sys.argv[3]))

