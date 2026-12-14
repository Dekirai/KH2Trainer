from pathlib import Path
from collections import defaultdict,deque,Counter
import json,re,hashlib,os
ROOT=Path(os.environ['KH2_DROP_WORK']).resolve()
ORIG=ROOT
def read(p):return json.loads(p.read_text(encoding="utf-8-sig"))
def integer(op):
    m=re.fullmatch(r'push L?(-?\d+)',op)
    return int(m[1]) if m else None
class Script:
    def __init__(self,path):
        self.ops=[]; self.lines=[]; self.labels={}; self.strings={}; waiting=[]
        for i,line in enumerate(path.read_text(encoding='utf-8-sig').splitlines()):
            t=line.split(';',1)[0].strip()
            if not t:continue
            if re.fullmatch(r'\w+:',t):
                s=t[:-1]; self.labels[s]=len(self.ops);waiting.append(s);continue
            m=re.match(r"db '([^']*)',",t)
            if m:
                for s in waiting:self.strings[s]=m[1]
            waiting=[]
            self.ops.append(t);self.lines.append(i+1)
        self.calls=defaultdict(list);self.entries=set();self.regs=[]
        for i,t in enumerate(self.ops):
            m=re.fullmatch(r'jal \d+, (\w+)',t)
            if m and m[1] in self.labels:
                target=self.labels[m[1]]
                self.entries.add(target); self.calls[target].append(i)
            if t=='syscall 1, 6' and i>=12:
                args=self.ops[i-12:i]
                if args[0].startswith('push.wp ') and args[1].startswith('push.bd ') and args[3].startswith('push L') and all(x.startswith('push') for x in args):
                    label=args[3].split()[-1]
                    if label in self.labels:
                        entry=self.labels[label]
                        self.entries.add(entry)
                        self.regs.append((i,self.strings.get(args[1].split()[-1]),entry,label))
        self.init=self.labels.get("OBJ_INIT",-1)
        self.entries.update(self.labels[x] for x in self.labels if x.startswith('OBJ_'))
        self.entries=sorted(self.entries)
    def start(self,i):
        from bisect import bisect_right
        k=bisect_right(self.entries,i)-1
        return self.entries[k] if k>=0 else None
    def successors(self,i):
        o=self.ops[i]; parts=o.split()
        if not parts or o in ('ret','exit','halt') or o.startswith('section ') or i+1>=len(self.ops):return []
        if parts[0] in ('jal','b','beqz','bnez'):
            j=self.labels.get(parts[-1])
            n=[] if parts[0]=='b' else [i+1]
            if j is not None:n.append(j)
            return n
        return [i+1]
    def walk(self,start):
        if start is None or start<0:return {}
        prior={start:None}; q=deque([start])
        while q:
            i=q.popleft()
            for j in self.successors(i):
                if j not in prior:prior[j]=i;q.append(j)
        return prior
    def args(self,entry,call):
        slots=[];j=entry
        while j<len(self.ops):
            m=re.fullmatch(r'pop.sp (\d+)',self.ops[j])
            if not m:break
            slots.append(int(m[1]));j+=1
        if not slots or len(set(slots))!=len(slots) or call<len(slots):return {}
        pushes=self.ops[call-len(slots):call]
        if not all(re.match(r'push(?:\.| )',v) for v in pushes):return {}
        return dict(zip(reversed(slots),pushes))
    def ref(self,i):
        return {"line":self.lines[i],"op":self.ops[i]}
    def find_status(self,entry,stop):
        for i in range(entry+3,stop):
            if self.ops[i]=='syscall 2, 9' and self.ops[i-3]=='push.d.sp 0' and self.ops[i-1]=='push 0':
                m=re.fullmatch(r'push.d.sp (\d+)',self.ops[i-2])
                if m:return int(m[1]),i
        return None,None
    def setter_paths(self,reachable):
        results=[]
        for i in range(4,len(self.ops)):
            if self.ops[i-4:i-1]!=['push.d.sp 0','push 28','add'] or self.ops[i]!='memcpy 0':continue
            a=re.fullmatch(r'push.d.sp (\d+)',self.ops[i-1])
            if not a:continue
            entry=self.start(i)
            if entry is None or any(o.split()[0] in ('beqz','bnez','b','ret','halt') for o in self.ops[entry:i]):continue
            status,site=self.find_status(entry,i)
            pending=[(entry,int(a[1]),status,site,(),None,None)]
            while pending:
                fun,pr,s,ss,chain,fixedpr,fixedst=pending.pop()
                for call in self.calls[fun]:
                    if call not in reachable or call in chain:continue
                    vals=self.args(fun,call)
                    if vals.get(0) not in ('push.d.sp 0','push.wp W0'):continue
                    def resolve(slot,known):
                        if known is not None:return known,None
                        value=vals.get(slot,'')
                        num=integer(value)
                        loc=re.fullmatch(r'push.d.sp (\d+)',value)
                        return num,int(loc[1]) if loc else None
                    p,lp=resolve(pr,fixedpr)
                    st,ls=resolve(s,fixedst)
                    lc=(*chain,call)
                    if p is not None and st is not None:
                        results.append((i,ss,lc,st,p));continue
                    if p is None and lp is None or len(lc)>3:continue
                    parent=self.start(call)
                    if parent is None or parent==fun:continue
                    ns,nsite=self.find_status(parent,call)
                    newsite=ss
                    if st is None and ls is None and ns is not None:ls=ns;newsite=nsite
                    if st is None and ls is None:continue
                    pending.append((parent,lp,ls,newsite,lc,p,st))
        return results
    def death(self,reachable):
        records=[]
        for reg,name,cb,label in self.regs:
            if name!='dead' or reg not in reachable:continue
            reached=self.walk(cb)
            for i in reached:
                if i<7 or self.ops[i]!='syscall 1, 92' or self.ops[i-7:i-3]!=['push.d.sp.d 28','push 0','sub','sgez'] or not self.ops[i-3].startswith('beqz ') or self.ops[i-2:i]!=['push.d.sp 0','push.d.sp.d 28']:continue
                path=[i]
                while reached[path[-1]] is not None:path.append(reached[path[-1]])
                path.reverse(); trace=[self.ops[j] for j in path]
                guards=[j for j in path[:-4] if self.ops[j].startswith(('beqz ','bnez '))]
                conditions=[]
                for b in guards:
                    if b>=6 and self.ops[b-6:b]==['push.d.sp 0','push 1','syscall 1, 39','push 1','sub','snez'] and self.ops[b].startswith('beqz '):
                        conditions.append("unit-argument-1-not-1")
                    else:conditions.append("other-branch")
                records.append(dict(action=label,registration=self.ref(reg),entry=self.ref(cb),nativeCall=self.ref(i),conditions=conditions,trace=[self.ref(j) for j in path]))
        return records
