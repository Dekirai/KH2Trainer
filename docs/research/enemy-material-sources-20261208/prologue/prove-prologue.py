"""Reconstruct the normal death reward row of three Nobodies from their retail BDX."""
import argparse
from hashlib import sha256
from itertools import product
import json
import os
from pathlib import Path
import runpy
import struct

HERE = Path(__file__).resolve().parent
SPECS = [
    # object, model, script hash, gate helper, common join, sheet setter, sheet, dead, normal PRZT, item ID/rate, extra branches
    (318, 'M_EX990', '53a3f46e058892ed5a813962fe5c9d68198b32df7ce520a7d4683a3b34025735', 5881, 1850, 5915, 41, 2357, 6, 341, 10, [120,119,145]),
    (317, 'M_EX880', 'aab64d219d14df3e1dd45b94da79b90d5890436c7d1783e0b4edc629ada553d6', 4463, 1233, 4497, 52, 1731, 29, 337, 8, [121]),
    (309, 'M_EX900', '55e8e5f9731324354abfec3ca10a17c773eb43b1fd3f016b81ab4c1239cc8089', 6806, 2221, 6840, 45, 2736, 23, 343, 12, [130]),
]
FLAGS = (2267, 2256, 2122, 2091)
NORMAL = ('Outside Roxas’s prologue.', 'Außerhalb von Roxas’ Prolog.')
WINDOWS = {
    120: ('During Roxas’s prologue after the chest reveals the large door at the Station of Serenity.',
          'Während Roxas’ Prolog, sobald die Schatzkiste am Ort der inneren Ruhe die große Tür erscheinen lässt.'),
    119: ('During Roxas’s prologue after the first scenario ends, before the chest reveals the large door.',
          'Während Roxas’ Prolog nach dem Ende des ersten Szenarios, bevor die Schatzkiste die große Tür erscheinen lässt.'),
    145: ('During Roxas’s prologue before the first scenario ends and before the chest reveals the large door.',
          'Während Roxas’ Prolog vor Ende des ersten Szenarios und bevor die Schatzkiste die große Tür erscheinen lässt.'),
    121: ('Throughout Roxas’s prologue.', 'Während des gesamten Prologs von Roxas.'),
    130: ('Throughout Roxas’s prologue.', 'Während des gesamten Prologs von Roxas.'),
}

def read(path):
    return json.loads(path.read_text(encoding='utf-8-sig'))

def write(path, value):
    path.write_bytes((json.dumps(value, ensure_ascii=False, indent=2)+'\n').encode())

def run_selection(script, pc, end, gate, flags):
    """Interpret only the flag predicate and the selected-row stores, rejecting unknown operations."""
    def evaluate(start, stop, helper=False):
        ip, stack, local, selected = start, [], {}, None
        for _ in range(90):
            if ip == stop:
                assert not stack and selected is not None
                return selected
            op = script.ops[ip]
            ip += 1
            if op == 'pop.sp 0':
                assert helper and ip == start+1
            elif op == 'push.d.sp 0':
                stack.append(0x10000)  # synthetic actor, only pointer addition is permitted
            elif op == 'push.d.sp 4':
                stack.append(local[4])
            elif op.startswith('push '):
                stack.append(int(op.split()[1]))
            elif op == 'pop.sp 4':
                local[4] = stack.pop()
            elif op == 'syscall 0, 15':
                stack.append(int(flags[stack.pop()]))
            elif op == 'dup':
                stack.append(stack[-1])
            elif op == 'land':
                b, a = stack.pop(), stack.pop()
                stack.append(int(bool(a and b)))
            elif op == 'seqz':
                stack.append(int(stack.pop() == 0))
            elif op.startswith('beqz '):
                if not stack.pop():
                    ip = script.labels[op.split()[1]]
            elif op.startswith('b '):
                ip = script.labels[op.split()[1]]
            elif op == 'add':
                b, a = stack.pop(), stack.pop()
                assert (a,b) == (0x10000,28)
                stack.append(a+b)
            elif op == 'memcpy 0':
                assert selected is None
                selected = stack.pop()
                assert stack.pop() == 0x10000+28
            elif op == f'jal 4, L{gate}':
                assert not helper and stack.pop() == 0x10000
                stack.append(evaluate(script.labels[f'L{gate}'], None, True))
            elif op == 'ret':
                assert helper and len(stack) == 1
                return stack.pop()
            else:
                raise ValueError(f'Unsupported instruction at line {script.lines[ip-1]}: {op}')
        raise ValueError('Selector did not terminate')
    return evaluate(pc, end)

def native_proof(game):
    pe_type = runpy.run_path(str(HERE.parent/'native/original_pe.py'))['OriginalPE']
    pe = pe_type(game/'KINGDOM HEARTS II FINAL MIX.exe')
    assert struct.unpack('<Q',pe.read(0x752EF0,8))[0] == 0x14041DB60
    call = pe.read(0x41DB6B,5)
    assert call[0] == 0xe8 and 0x41DB70 + struct.unpack('<i',call[1:])[0] == 0x39A980
    getter = pe.read(0x39A980,62)
    assert getter.hex() == '448bc181f9ffff0000750332c0c3418bc04181e0ff030000c1f80a4898418bc84183e01f48c1e905488d14c1488d058d0b61008b0490440fa3c00f92c0c3'
    return dict(flagDescriptorRva='0x752ef0',flagTrapRva='0x41db60',flagGetterRva='0x39a980',flagBitArrayRva='0x9ab540',
                flagTrapCallBytes=call.hex(),flagGetterBytes=getter.hex(),prizeTrapRva='0x42c960')

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('game','bdx','locations','story','evidence','conditional'):
        parser.add_argument('--'+name, type=Path, required=True)
    args = parser.parse_args()
    os.environ['KH2_DROP_WORK'] = str(args.bdx)
    Script = runpy.run_path(str(HERE.parent/'bdx/dataflow.py'))['Script']
    story = read(args.story)
    assert {r['id']:r['label'] for r in story['flags']} == {2267:'ROXAS_START',2256:'ROXAS_END',2122:'313_END_L',2091:'SCENARIO_1_END'}
    assert story['storyFlag']==2122 and story['summaryId']==18258
    en, de = story['regions']
    assert en['eventScript']==de['eventScript'] and en['program']==de['program']==155
    assert 'treasure chest' in en['summary'] and 'Schatzkiste' in de['summary']
    assert 'door' in en['summary'] and 'Tür' in de['summary']
    locations = read(args.locations)
    assert any(r['key']=='tt32' and (r['en'],r['de'])==('Station of Serenity','Ort der inneren Ruhe') for r in locations['rooms'])
    actors = {e['objectId']:e for e in locations['enemies']}
    models = {m['path']:m for m in read(args.bdx/'originals/models.json')['models']}
    prices = {r['row']:r['items'] for r in read(args.bdx/'prizes-retail.json')['rows']}
    names = read(args.bdx/'journal-names.json')['languages']
    expected_prizes = {6:[(341,10)],23:[(343,12)],29:[(337,8)],119:[],120:[(1,10)],121:[],130:[(2,5)],145:[]}
    assert all([(item['id'],item['pct']) for item in prices[row]] == expected for row,expected in expected_prizes.items())
    additions, evidence = [], []
    for oid, model, digest, gate, join, setter, sheet, dead, normal, item, pct, special in SPECS:
        enemy = actors[oid]
        assert enemy['model']==model
        source = models['obj/'+model+'.mdlx']
        assert oid in [a['id'] for a in source['actors']] and source['scripts']==[{'name':'m_ex','sha256':digest}]
        names_for_actor = [next(x for x in names[lang] if x['objectId']==oid) for lang in ('us','gr')]
        assert [x['name'] for x in names_for_actor] == [enemy['en'],enemy['de']]
        raw=(args.bdx/'originals'/(digest+'.bdx')).read_bytes()
        assert sha256(raw).hexdigest()==digest
        script=Script(args.bdx/'decoded'/(digest+'.bdscript'))
        init=script.walk(script.init)
        calls=[i for i in init if script.ops[i] == f'jal 4, L{gate}']
        assert len(calls)==1 and script.ops[calls[0]-1]=='push.d.sp 0'
        selection_start=calls[0]-1
        selection_end=script.labels[f'L{join}']
        assert selection_end in init
        truth=[]
        for values in product((False,True),repeat=len(FLAGS)):
            flags=dict(zip(FLAGS,values))
            row=run_selection(script,selection_start,selection_end,gate,flags)
            prologue=flags[2267] and not flags[2256]
            expected=normal
            if prologue:
                expected=special[0] if oid!=318 or flags[2122] else (119 if flags[2091] else 145)
            assert row==expected,(model,flags,row,expected)
            truth.append(dict(flags=[int(v) for v in values],prizeRow=row))
        assert set(t['prizeRow'] for t in truth)=={normal,*special}
        ops=script.ops
        assert ops[selection_end:selection_end+4]==['push.d.sp 0',f'push {sheet}','push.d.sp 0','push.d.pop 28']
        assert all(op.startswith(('push.s ','push ')) for op in ops[selection_end+4:selection_end+10])
        assert ops[selection_end+10]==f'jal 4, L{setter}'
        setter_start=script.labels[f'L{setter}']
        assert ops[setter_start:setter_start+9]==[f'pop.sp {i}' for i in (4,8,12,16,20,24,28,32,0)]
        store=['push.d.sp 0','push.d.sp 32','push 0','syscall 2, 9','push.d.sp 0','push 28','add','push.d.sp 28','memcpy 0']
        assert any(ops[i:i+len(store)]==store for i in range(setter_start,setter_start+32))
        deaths=script.death(init)
        assert len(deaths)==1 and deaths[0]['action']==f'L{dead}' and deaths[0]['conditions']==[]
        assert ops.count('syscall 1, 92')==1
        signature=bytes.fromhex('4a005c00')
        assert raw.count(signature)==1
        offset=raw.index(signature)
        pc=(offset-16)//2
        assert pc=={318:2379,317:1753,309:2758}[oid]
        variants=[]
        for row in [normal,*special]:
            english,german=NORMAL if row==normal else WINDOWS[row]
            variants.append(dict(prizeRow=row,whenEn=english,whenDe=german,items=prices[row]))
        additions.append(dict(objectId=oid,prizeRow=normal,conditionEn=NORMAL[0],conditionDe=NORMAL[1]))
        evidence.append(dict(objectId=oid,model=source['path'],modelSha256=source['sha256'],bdxSha256=digest,
                             enemyEn=enemy['en'],enemyDe=enemy['de'],journalMessage=names_for_actor[0]['titleMessage'],
                             roomCount=len(enemy['roomKeys']),sheet=sheet,initSelectionLine=script.lines[selection_start],
                             predicatePc=gate,joinPc=join,sheetSetterPc=setter,registeredDeathPc=dead,awardPc=pc,
                             awardFileOffset=offset,awardCall=deaths[0]['nativeCall'],specificAttackRequired=False,
                             variants=variants,truthTable=truth))
    native=native_proof(args.game)
    write(args.evidence,dict(native=native,story=story,truthFlagOrder=FLAGS,enemies=evidence))
    existing=read(args.bdx/'conditional-drops.json')
    assert len(existing)==4 and all(e['objectId']==75 for e in existing)
    write(args.conditional,existing+additions)
    print('Verified 3 object scripts, 48 flag combinations, 8 reward rows, 2 journal locales and original native flag reader.')
if __name__=='__main__':
    main()

