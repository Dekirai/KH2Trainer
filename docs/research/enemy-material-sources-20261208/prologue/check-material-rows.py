"""Regression for the source guide's import of the conditional death rewards."""
import argparse
import json
from pathlib import Path

def read(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('locations','merged','evidence'):
        parser.add_argument('--'+name, type=Path, required=True)
    args = parser.parse_args()
    evidence=read(args.evidence)
    assert evidence==read(Path(__file__).with_name('reference.json')), 'Original BDX or story evidence changed'
    actors={e['objectId']:e for e in read(args.locations)['enemies']}
    guides=read(args.merged)
    expected={
        'Dusk': ('Dämmerling',318,6,341,10,41,{120:[(1,10)],119:[],145:[]}),
        'Creeper': ('Kriecher',317,29,337,8,17,{121:[]}),
        'Assassin': ('Meuchler',309,23,343,12,14,{130:[(2,5)]}),
    }
    assert len(evidence['enemies'])==len(expected)
    for enemy in evidence['enemies']:
        en=enemy['enemyEn']
        de,oid,normal,material,percent,count,special=expected[en]
        assert (enemy['enemyDe'], enemy['objectId'],enemy['specificAttackRequired'])==(de,oid,False)
        entries=[r for r in guides['Drops'] if r['En']==en]
        assert len(entries)==1
        entry=entries[0]
        assert (entry['De'],entry['Item'],entry['Rates'])==(de,material,[percent])
        assert (entry['ConditionEn'],entry['ConditionDe'])==('Outside Roxas’s prologue.','Außerhalb von Roxas’ Prolog.')
        assert entry['Rooms']==sorted(set(actors[oid]['roomKeys'])) and len(entry['Rooms'])==count
        assert {v['prizeRow']:[(i['id'],i['pct']) for i in v['items']] for v in enemy['variants']}=={normal:[(material,percent)],**special}
        assert all(v['whenEn'] and v['whenDe'] for v in enemy['variants'])
    assert {1,2}.isdisjoint(r['Item'] for r in guides['Drops'])
    assert sum(1 for r in guides['Drops'] if r['En']=='Bulky Vendor')>=4
    print('Verified 3 bilingual guide entries, 72 room links, all 8 prize variants and ordinary-versus-prologue separation.')
if __name__=='__main__':
    main()

