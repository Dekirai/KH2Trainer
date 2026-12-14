"""Read-only stored BDX inspection for the narrow ordinary-enemy spawn question."""
from pathlib import Path
import json, hashlib, importlib.util, collections

root = Path(__file__).resolve().parents[3]
prior = root / 'docs/research/bdx-inspection-20261008'
scan = json.loads((prior / 'loose-scan.json').read_text())
spec = importlib.util.spec_from_file_location('stored_bdx', prior / 'bdx_inspect.py')
decoder = importlib.util.module_from_spec(spec); spec.loader.exec_module(decoder)
models = {'M_EX010','M_EX020','M_EX050','M_EX060','M_EX500','M_EX950'}
result=[]
for row in scan['scripts']:
    if Path(row['asset']).stem not in models: continue
    asset = (Path(scan['sourceRoot']) / row['asset']).read_bytes()
    assert hashlib.sha256(asset).hexdigest() == row['assetSha256']
    data=asset[row['offset']:row['offset']+row['length']]
    assert hashlib.sha256(data).hexdigest() == row['scriptSha256']
    doc=decoder.inspect(data)
    nodes=doc['instructions']; calls=[n for n in nodes if n['group']==10 and n['sub']==2 and n['operands'][0] in (9,95)]
    by_pc={n['pc']:n for n in nodes}
    event_zero=next(e['pc'] for e in doc['header']['events'] if e['id']==0 and not e['shadowed'])
    previous={event_zero:None};queue=collections.deque([event_zero])
    while queue:
        pc=queue.popleft()
        for edge in by_pc.get(pc,{}).get('edges',[]):
            target=edge['target']
            if target is not None and target in by_pc and target not in previous:
                previous[target]=pc;queue.append(target)
    paths=[]
    for call in calls:
        path=[];pc=call['pc']
        if pc in previous:
            while pc is not None:path.append(by_pc[pc]);pc=previous[pc]
        paths.append(list(reversed(path)))
    result.append(dict(source=row,header=doc['header'],statusCalls=calls,eventZeroPaths=paths,
        firstInstructions=nodes[:40],windows=[[n for n in nodes if call['pc']-35<=n['pc']<=call['pc']+15] for call in calls]))
Path(__file__).with_name('spawn-status-scripts.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
for r in result:
    print(r['source']['asset'],r['header']['events'])
    for window in r['eventZeroPaths']:
        for n in window: print(n['pc'],n['name'],n['mode'],n['sub'],n['operands'],n['edges'])
