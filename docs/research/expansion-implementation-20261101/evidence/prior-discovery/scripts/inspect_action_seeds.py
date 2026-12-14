"""Read stored BDX bytes; never execute game or script code.

The seed census is deliberately the 66 previously hash-pinned Event10 assets,
not a claim to all KH2 scripts. Decode all declared event roots in each script.
"""
import collections
import hashlib
import importlib.util
import json
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
RESEARCH = ROOT / 'docs/research'
LOOSE = Path(r'E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-\Modding/openkh/data/kh2')
spec = importlib.util.spec_from_file_location('stored_bdx', RESEARCH / 'bdx-inspection-20261008/bdx_inspect.py')
decoder = importlib.util.module_from_spec(spec)
spec.loader.exec_module(decoder)
rows = json.loads((RESEARCH / 'app-timer-dispatch-20261008/script-event10-census.json').read_text())['events']
keys = {(1, 0), (1, 2), (1, 8), (1, 9), (1, 10)}
findings = []
seen = set()
counts = collections.Counter()
for row in rows:
    data = (LOOSE / row['asset']).read_bytes()[row['offset']:row['offset'] + row['length']]
    sha = hashlib.sha256(data).hexdigest()
    assert sha == row['scriptSha256']
    if sha in seen:
        continue
    seen.add(sha)
    doc = decoder.inspect(data)
    nodes = doc['instructions']
    for pos, x in enumerate(nodes):
        if x['group'] != 10 or (x['sub'], x['operands'][0]) not in keys:
            continue
        key = f"{x['sub']}:{x['operands'][0]}"
        counts[key] += 1
        context = []
        for y in nodes[max(0, pos - 12):pos + 3]:
            entry = dict(y)
            if y['group'] == 0 and y['mode'] == 2 and y['sub'] == 3:
                at = 16 + 2 * y['operands'][0]
                raw = data[at:at + 96].split(b'\0')[0]
                if raw and all(32 <= b < 127 for b in raw):
                    entry['possibleStoredString'] = raw.decode('ascii')
            context.append(entry)
        findings.append(dict(asset=row['asset'], scriptSha256=sha, key=key, pc=x['pc'], context=context))
result = dict(scope='66 prior hash-pinned loose asset rows, deduplicated by script SHA; stored event-rooted CFG only',
              uniqueScripts=len(seen), callCounts=dict(counts), findings=findings,
              limits=['No target code or script execution.', 'Syntactic predecessor listing is not proof of runtime operand flow.',
                      'Loose bytes match the previous census; original package equality is established only for separately witnessed assets.'])
(HERE / 'action-seed-script-context.json').write_text(json.dumps(result, indent=2), encoding='utf-8')
print(json.dumps(dict(uniqueScripts=len(seen), callCounts=dict(counts), samples=[{k: f[k] for k in ('asset','key','pc')} for f in findings[:16]]), indent=2))
