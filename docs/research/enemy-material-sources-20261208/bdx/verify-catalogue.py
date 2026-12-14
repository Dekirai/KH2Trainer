"""Validate init dominance, action-table ownership and original instruction words."""
from collections import Counter, defaultdict, deque
from pathlib import Path
import json, re, runpy
FLOW=runpy.run_path(str(Path(__file__).with_name("dataflow.py")))
ROOT,ORIG,read,Script,integer=(FLOW[n] for n in ("ROOT","ORIG","read","Script","integer"))
PREFIX=bytes.fromhex("30000000b0001c004a005c00")
def dump(p,v): (ROOT/p).write_text(json.dumps(v,indent=2,ensure_ascii=False)+"\n",encoding="utf-8")
def parse(s):
    return int(re.fullmatch(r'push.wp W(\d+)',s)[1])
def may_return(cls, blocked=()):
    ops=cls.ops; blocked=set(blocked); followers=defaultdict(list); q=deque(); counts={}
    for i,op in enumerate(ops):
        if i in blocked:continue
        parts=op.split()
        if op=='ret':q.append(i);continue
        if not parts or i+1>=len(ops) or op.startswith(('section ','db ','dw ','resb ','resd ','dd ')):continue
        cmd=parts[0]; nxt=[i+1];required=1
        if cmd in ('b','beqz','bnez','jal'):
            label=cls.labels.get(parts[-1])
            if label is None:continue
            if cmd=='b':nxt=[label]
            else:nxt.append(label)
            if cmd=='jal':required=2
        for to in nxt:followers[to].append(i)
        counts[i]=required
    ret=set(q)
    while q:
        for i in followers[q.popleft()]:
            if i in ret:continue
            counts[i]-=1
            if counts[i]==0:ret.add(i);q.append(i)
    return ret
def rejoins(a,i):
    target=a.labels.get(a.ops[i].split()[-1],-1)
    if not i<target:return False
    for j in range(i+1,target):
        op=a.ops[j];name=op.split()[0]
        if name in ('ret','exit','halt','beqz','bnez'):return False
        if name=='b' and (j!=target-1 or a.labels.get(op.split()[-1])!=target):return False
    return True
def direct(a,reach):
    result=[]
    for i,op in enumerate(a.ops):
        if i not in reach or i<4 or op!='memcpy 0' or a.ops[i-4:i-1]!=['push.d.sp 0','push 28','add']:continue
        val=integer(a.ops[i-1])
        if val is None or val<0:continue
        near=[(j,integer(a.ops[j-2])) for j in range(max(3,i-100),min(len(a.ops),i+100))
              if a.ops[j]=='syscall 2, 9' and a.ops[j-3]=='push.d.sp 0' and a.ops[j-1]=='push 0'
              and integer(a.ops[j-2]) is not None and a.start(j)==a.start(i)]
        if len(near)==1:
            j,s=near[0];result.append(dict(sheet=s,prize=val,callerArguments=[],sheetNative=a.ref(j),setter=a.ref(i)))
    return result
def names(rows):
    by=defaultdict(dict)
    seen=set()
    for lang in ('us','gr'):
        for r in rows[lang]:
            k=(r['objectId'],r['journalId'],r['titleMessage'])
            if r['name']:by[k][lang]=r['name']
            seen.add(k)
    group=defaultdict(list)
    for (oid,jid,mid),value in sorted(by.items()):
        if set(value)=={'us','gr'}:group[oid].append(dict(journalId=jid,message=mid,en=value['us'],de=value['gr']))
    return group
def main():
    decoded=read(ROOT/'decode-index.json')['scripts'];prices={r['row']:r['items'] for r in read(ROOT/'prizes-retail.json')['rows']}
    modelMap=defaultdict(list)
    for m in read(ORIG/'originals/models.json')['models']:
        for s in m['scripts']:modelMap[s['sha256']].append({'model':m['path'],'modelSha256':m['sha256'],'bdxTag':s['name'],'actors':m['actors']})
    titles=names(read(ROOT/'journal-names.json')['languages']);results=[];skips=[]
    for row in decoded:
        sha=row['hash']
        if not row.get('decodedLines') or row['name'].startswith('m_ex350_'):continue
        a=Script(ROOT/'decoded'/(sha+'.bdscript'))
        to_op={l:i for i,l in enumerate(a.lines)}
        reach=a.walk(a.init);reg=a.death(reach)
        data=(ORIG/'originals'/(sha+'.bdx')).read_bytes()
        from hashlib import sha256
        assert sha256(data).hexdigest()==sha
        init=direct(a,reach)
        for i,ss,lc,st,pr in a.setter_paths(reach):
            init.append(dict(sheet=st,prize=pr,callerArguments=[a.ref(c) for c in reversed(lc)],sheetNative=a.ref(ss),setter=a.ref(i)))
        if not init or not reg:continue
        pset={s['prize'] for s in init};sset={s['sheet'] for s in init}
        problem=[]
        if len(pset)!=1 or len(sset)!=1:problem.append("multiple-possible-row-or-sheet")
        if not pset<=prices.keys():problem.append("missing-prize-row")
        if problem:skips.append(dict(name=row['name'],hash=sha,reason=problem,rows=sorted(pset)));continue
        prize=next(iter(pset));sheet=next(iter(sset))
        targets={to_op[(sub['callerArguments']or[sub['setter']])[0]['line']] for sub in init}
        initreturns=a.init in may_return(a)
        if not initreturns or a.init in may_return(a,targets):problem.append("init-can-return-without-setting-row")
        if a.init in may_return(a,{to_op[sub['setter']['line']] for sub in init}):problem.append("field-write-not-mandatory")
        if a.init in may_return(a,{to_op[sub['sheetNative']['line']] for sub in init}):problem.append("sheet-write-not-mandatory")
        relevant={to_op[r['registration']['line']] for r in reg}
        if a.init in may_return(a,relevant):problem.append("dead-registration-not-mandatory")
        for r in reg:
            index=to_op[r['registration']['line']]
            table=a.ops[index-12]
            linked=[i for i in reach if i>=2 and a.ops[i]=='syscall 1, 7' and a.ops[i-2:i]==['push.d.sp 0',table]]
            if not linked or a.init in may_return(a,linked):problem.append('action-table-not-assigned')
            r['workActionTable']=table.split()[-1];r['tableAssignment']=[a.ref(i) for i in sorted(linked)]
            trace=[to_op[j['line']] for j in r['trace']]
            guards=[i for i in trace[:-4] if a.ops[i].startswith(('beqz ','bnez '))]
            cond=[old for i,old in zip(guards,r['conditions']) if not rejoins(a,i)]
            r['conditions']=cond
            if 'other-branch' in cond:problem.append('unresolved-death-condition')
            r['rejoiningBranches']=[a.ref(i) for i in guards if rejoins(a,i)]
        # Link each nonnegative guard and native call to the original encoded BDX words.
        rawpcs=[(i+8-16)//2 for i in range(16,len(data)-len(PREFIX)+1,2) if data.startswith(PREFIX,i)]
        srcinds=[i for i in range(2,len(a.ops)) if a.ops[i-2:i+1]==['push.d.sp 0','push.d.sp.d 28','syscall 1, 92']]
        if len(rawpcs)!=len(srcinds):problem.append('ambiguous-native-physical-location')
        else:
            mapping=dict(zip(srcinds,rawpcs))
            for r in reg:
                pc=mapping[to_op[r['nativeCall']['line']]]
                assert pc in row['possiblePcs']
                r['nativeCall']['pc']=pc;r['nativeCall']['fileOffset']=16+2*pc;r['nativeCall']['originalWords']=PREFIX[-4:].hex()
        writes={to_op[sub['setter']['line']] for sub in init};others=[]
        for i,op in enumerate(a.ops):
            if i in writes:continue
            arg=None
            if i>=4 and op=='memcpy 0' and a.ops[i-4:i-1]==['push.d.sp 0','push 28','add']:arg=a.ops[i-1]
            elif i and op=='pop.sp.d 28':arg=a.ops[i-1]
            if arg is not None and integer(arg) not in (-1,prize):
                others.append(dict(line=a.lines[i],source=arg))
        if others:problem.append("other-potential-positive-field-writes")
        for s in init:
            for c in s['callerArguments']:
                i=to_op[c['line']];fun=a.labels[a.ops[i].split()[-1]];v=a.args(fun,i)
                c['parameterStackSlots']={str(key):value for key,value in v.items()}
            for name in ('setter','sheetNative'):
                i=to_op[s[name]['line']];s[name]['inputs']=[a.ref(j) for j in range(i-(4 if name=='setter' else 3),i)]
        if problem:
            skips.append(dict(name=row['name'],hash=sha,rows=[prize],reason=sorted(set(problem)),additionalWrites=others))
            continue
        models=modelMap[sha]
        for m in models:
            for actor in m['actors']:
                actor['journal']=titles.get(actor['id'],[])
        items=[dict(id=i['id'],slot=i['slot'],pct=i['pct'],en=re.sub(r'\{:width \d+\}','',i['en']),de=re.sub(r'\{:width \d+\}','',i['de'])) for i in prices[prize]]
        results.append(dict(script=row['name'],sha256=sha,models=models,sheetStatusId=sheet,prizeRow=prize,items=items,init=init,death=reg))
    dump('katalog.json',results);dump('nonconstant-or-incomplete.json',skips)
    report=dict(decodedScripts=sum(bool(r.get('decodedLines')) for r in decoded),sourceScripts=len(decoded),modelCount=len(read(ORIG/'originals/models.json')['models']),decodedSites=sum(len(r.get('decodedLines',[])) for r in decoded),provenScripts=len(results),scriptsWithItems=sum(bool(r['items']) for r in results),objectIdsWithItems=len({o['id'] for r in results if r['items'] for m in r['models'] for o in m['actors']}),distinctPriceRows=len({r['prizeRow'] for r in results}),rejectedAfterInitAndDeath=len(skips),reasons=dict(Counter(k for s in skips for k in s['reason'])),scriptsWithNames=sum(any(i['journal'] for m in r['models'] for i in m['actors']) for r in results),scriptsWithNamedItems=sum(bool(r['items']) and any(i['journal'] for m in r['models'] for i in m['actors']) for r in results))
    dump('validation.json',report); print(json.dumps(report))
if __name__=='__main__':main()
