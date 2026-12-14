"""Extend the frozen closed-subset model to six explicitly selected Event0 prefixes.

This interprets abstract pointer identities, never invokes game native code, and
rejects any native operation without an explicit previously verified summary.
"""
from pathlib import Path
import json,hashlib,importlib.util
root=Path(__file__).resolve().parents[3];prior=root/'docs/research/bdx-rebind-operands-20261008'
spec=importlib.util.spec_from_file_location('prior_model',prior/'trace_model.py')
model=importlib.util.module_from_spec(spec);spec.loader.exec_module(model)
source=(prior/'trace_model.py').read_text();body=source[source.index('def trace('):source.index('\ndef derive(')]
body=body.replace("192 if al else 144","witness['wrapperOffset']").replace("480 if al else 320","witness['motionOffset']")
body=body.replace("(138 if al else 216)","witness['parameterId']").replace("frame==32","frame==48")
namespace=dict(model.__dict__);exec(body,namespace)
catalog=json.loads((root/'docs/research/bdx-bank-inventory-implementation-20261008/catalog-data.json').read_text())
descriptors={(d['bank'],d['index']):dict(addr=hex(0x140000000+d['descriptorRva']),declaredArguments=d['flags']&65535,returnsValue=bool(d['flags']&0x40000000)) for d in catalog['descriptors']}
rows=json.loads(Path(__file__).with_name('spawn-status-scripts.json').read_text());outputs=[]
for r,param,motion in zip(rows,[33,34,35,53,54,50],[108,116,112,116,112,548]):
    s=r['source'];data=(model.ASSETS/s['asset']).read_bytes()[s['offset']:s['offset']+s['length']]
    assert model.sha(data)==s['scriptSha256']
    witness=dict(asset=s['asset'],routes=[dict(entryPc=next(e['pc'] for e in r['header']['events'] if e['id']==0))],
        trap=dict(pc=r['statusCalls'][0]['pc'],index=9),wrapperOffset=0,motionOffset=motion,parameterId=param)
    try: result=namespace['trace'](data,witness,descriptors,0)
    except Exception as error: result=dict(rejected=str(error))
    outputs.append(dict(source=s,contract=witness,result=result))
    print(s['asset'],result.get('rejected',result.get('final')))
out=dict(modelSourceSha256=hashlib.sha256(source.encode()).hexdigest(),scope=__doc__,results=outputs)
Path(__file__).with_name('spawn-status-model.json').write_text(json.dumps(out,indent=2)+'\n',encoding='utf-8')

# Prove the complete Event0 return for the three accepted candidates. The one
# added native summary records only the already-proven binder arguments; actual
# allocation, STATUS values and native execution remain outside this model.
start=body.index('        if pc==target:');end=body.index('        if g==0:',start)
full=body[:start]+'''        if pc==witness['returnPc']:
            require(frame==16 and not stack,'Event0 return frame/stack')
            binds=[t for t in traps if (t['bank'],t['index'])==(2,9)]
            require(len(binds)==1,'exactly one STATUS allocation')
            return dict(pcs=pcs,stores=stores,traps=traps,calls=calls,branches=branches,
                final=dict(pc=pc,frame=frame,wrapperActor=label(load(add(wrapper,4)))),
                instructionCount=len(pcs),motionRecordCount=len(records),
                maximumOperandDepth=max_stack,maximumFrameOffset=max_frame)
'''+body[end:]
full=full.replace("            elif (bank,index)==(1,23):",'''            elif (bank,index)==(2,9):
                require(args==[wrapper,witness['parameterId'],0],'STATUS binder operands')
                require(load(add(wrapper,4))==actor,'STATUS wrapper backlink')
            elif (bank,index)==(1,97):
                require(args==[wrapper] and load(add(wrapper,4))==actor and d['returnsValue'],'Actor+296 pointer getter')
                stack.append(add(actor,296))
            elif (bank,index)==(1,23):''')
namespace=dict(model.__dict__);exec(full,namespace);complete=[]
for prefix in outputs:
    if 'rejected' in prefix['result']:continue
    row=prefix['source'];witness=prefix['contract'];witness=dict(witness,returnPc=witness['routes'][0]['entryPc']+8)
    data=(model.ASSETS/row['asset']).read_bytes()[row['offset']:row['offset']+row['length']]
    variants={};cases=[]
    rejection=None
    for difficulty in range(256):
        try:result=namespace['trace'](data,witness,descriptors,difficulty)
        except Exception as error:rejection=str(error);break
        digest=hashlib.sha256(json.dumps(result['pcs']).encode()).hexdigest();cases.append(dict(value=difficulty,pathSha256=digest));variants[digest]=result
    complete.append(dict(source=row,contract=witness,cases=cases,variants=list(variants.values())))
    if rejection:complete[-1]['rejected']=rejection
    print('complete Event0',row['asset'],rejection or (str(len(variants))+' paths'),[(v['instructionCount'],v['motionRecordCount']) for v in variants.values()])
Path(__file__).with_name('spawn-complete-event0.json').write_text(json.dumps(dict(modelSourceSha256=out['modelSourceSha256'],results=complete),indent=2)+'\n',encoding='utf-8')
