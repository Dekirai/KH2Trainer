from pathlib import Path
import json,hashlib,importlib.util
root=Path(__file__).resolve().parents[3]
research=root/'docs/research';loose=Path(r'E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-\Modding/openkh/data/kh2')
spec=importlib.util.spec_from_file_location('stored_bdx',research/'bdx-inspection-20261008/bdx_inspect.py');decoder=importlib.util.module_from_spec(spec);spec.loader.exec_module(decoder)
rows=json.loads((research/'app-timer-dispatch-20261008/script-event10-census.json').read_text())['events'];result=[]
for asset in ['obj/B_AL100_1ST.mdlx','obj/B_AL100_2ND.mdlx']:
 row=next(r for r in rows if r['asset']==asset)
 data=(loose/asset).read_bytes()[row['offset']:row['offset']+row['length']];sha=hashlib.sha256(data).hexdigest();assert sha==row['scriptSha256']
 doc=decoder.inspect(data);nodes=[n for n in doc['instructions'] if 989<=n['pc']<=1150]
 result.append(dict(asset=asset,scriptSha256=sha,instructions=nodes))
Path(__file__).with_name('spawn-script-followup.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
for r in result:
 print(r['asset'])
 for n in r['instructions']:print(n['pc'],n['name'],n['operands'],('native '+str(n['sub']) if n['group']==10 else ''))
