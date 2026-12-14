"""Prove the Bulky Vendor reaction tiers against the decoded model and original tables."""
from pathlib import Path
import hashlib,json,runpy,re
F=runpy.run_path(str(Path(__file__).with_name('dataflow.py')));ROOT=F['ROOT'];read=F['read'];ORIG=F['ORIG'];Script=F['Script']
def main():
    sh='6ad5ec84cc78cee9c460537190b4946001a209cc13a8b2d1c3f20eb94a9a1595'
    raw=(ORIG/'originals'/(sh+'.bdx')).read_bytes();assert hashlib.sha256(raw).hexdigest()==sh
    a=Script(ROOT/'decoded'/(sh+'.bdscript'))
    def near(label,seq):
        start=a.labels[label]; hits=[i for i in range(start,min(len(a.ops)-len(seq),start+260)) if a.ops[i:i+len(seq)]==seq]
        assert hits, (label,seq)
        i=hits[0];return a.lines[i],a.lines[i+len(seq)-1]
    direct=[(r,n,entry,lab) for r,n,entry,lab in a.regs if r in a.walk(a.init)]
    actions={n:(r,entry,lab) for r,n,entry,lab in direct}
    for action,label in [('rc_gacha','L5246'),('mode_changer','L5623'),('gacha_leave','L3664'),('leave','L6314'),('dead','L6209')]:
        assert actions[action][2]==label
    table=a.ops[actions['rc_gacha'][0]-12];assert table=='push.wp W272' and any(a.ops[i-2:i+1]==['push.d.sp 0',table,'syscall 1, 7'] for i in a.walk(a.init))
    # Every accepted command ID joins one callback; its hook starts rc_gacha.
    callback=a.labels['REACTION_CALLBACK']
    for id in range(629,633):near('REACTION_CALLBACK',[f'push {id}','sub','beqz L386'])
    assert a.labels['L434'] in a.walk(callback)
    near('L434',['push L470','push 0','syscall 1, 112'])
    near('L470',['push.wp W0','push.bd L6690','syscall 1, 8'])
    assert a.strings['L6690']=='rc_gacha'
    award=near('L5246',['push.sp 32','push.d.sp 0','push.d.pop 28','syscall 6, 1','push.d.sp 0','push 28','add','push 142','memcpy 0'])
    near('L5246',['push.d.sp 0','syscall 1, 209','ret'])
    assert not [x for x in a.walk(actions['leave'][1]) if a.ops[x] in ('syscall 6, 1','syscall 1, 92')]
    # This timeout route requests a delta of exactly 1 - current HP before leaving.
    near('L3905',['push 1','push.d.sp 0','syscall 1, 84','push 0','syscall 1, 228','sub','pop.sp 8',
                  'push.d.sp 0','push.d.sp 8','push 0','push 0','syscall 1, 155','drop','push.d.sp 0','push.bd L6638','syscall 1, 8'])
    assert a.strings['L6638']=='gacha_leave' and a.strings['L6795']=='leave'
    near('L3664',['push.d.sp 0','push.bd L6795','syscall 1, 8'])
    near('L5623',['push.s 0.75','push.d.sp 0','jal 4, L5717','sub.s','sltz.s','beqz L5651'])
    near('L5651',['push.s 0.5','push.d.sp 0','jal 4, L5717','sub.s','sltz.s','beqz L5677'])
    near('L5677',['push.s 0.25','push.d.sp 0','jal 4, L5717','sub.s','sltz.s','beqz L5703'])
    near('L5717',['push.d.sp 0','syscall 1, 84','push 0','syscall 1, 230','ret'])
    near('L5729',['push.d.sp 0','push 24','add','push.d.sp 12','memcpy 0','push.d.sp 0','push 28','add','push.d.sp 8','memcpy 0'])
    collision=read(ROOT/'vendor-reactions.json')
    m=next(m for m in read(ORIG/'originals/models.json')['models'] if m['path']=='obj/M_EX590.mdlx')
    assert m['sha256']==collision['modelSha256'] and m['actors'][0]['id']==75 and m['scripts'][0]['sha256']==sh
    titles=read(ROOT/'journal-names.json')['languages'];names={lang:next(r for r in titles[lang] if r['objectId']==75)['name'] for lang in ('us','gr')}
    assert names=={'us':'Bulky Vendor','gr':'Freudenspender'}
    prices={r['row']:r['items'] for r in read(ROOT/'prizes-retail.json')['rows']};assert prices[142]==[]
    conds_en=['above 75% HP','above 50% and at most 75% HP','above 25% and at most 50% HP','at most 25% HP, before it leaves']
    conds_de=['über 75 % Rest-HP','über 50 % bis einschließlich 75 % Rest-HP','über 25 % bis einschließlich 50 % Rest-HP','höchstens 25 % Rest-HP, bevor er verschwindet']
    out=[]
    for tier,(r,loc,ratio,rec,rate) in enumerate(zip(range(138,142),['L5623','L5651','L5677','L5703'],['0.74','0.49','0.24','0'],collision['groups'],[8,10,12,16])):
        span=near(loc,['push.d.sp 0',f'push {tier}',f'push {r}',f'push.s {ratio}','jal 4, L5729'])
        which=['L4049','L4080','L4111','L4142'][tier]
        collisionSpan=near(which,['push.d.sp 0',f'push {tier+3}','syscall 1, 54'])
        for group in range(3,7):
            near(which,['push.d.sp 0',f'push {group}', 'syscall 1, 54' if group==tier+3 else 'syscall 1, 53'])
        # The switch forwards the matching Work+24 mode to its respective collision function.
        key=['L3984','L3999','L4014','L4029'][tier]
        near('L3971',['dup',f'push {tier}','sub',f'beqz {key}'])
        near(key,['push.d.sp 0',f'jal 4, {which}'])
        assert rec['group']==tier+3 and rec['cmd']==629+tier
        assert [(d['id'],d['pct']) for d in prices[r]]==[(357+tier,100),(377,rate)]
        items=[dict(id=i['id'],slot=i['slot'],pct=i['pct'],en=i['en'],de=i['de']) for i in prices[r]]
        out.append(dict(objectId=75,enemyEn=names['us'],enemyDe=names['gr'],prizeRow=r,mechanic='reaction-command',
                        conditionEn=f"Use {rec['en']} ({conds_en[tier]}).",
                        conditionDe=f"{rec['de']} einsetzen ({conds_de[tier]}).",
                        commandId=rec['cmd'],commandEn=rec['en'],commandDe=rec['de'],baseItems=items,
                        hpPercentExclusiveLower=[75,50,25,None][tier],hpPercentInclusiveUpper=[100,75,50,25][tier],
                        timingEn="The current command marks the active tier. The escape timer leaves the vendor at 1 HP.",
                        timingDe="Das angezeigte Kommando zeigt die aktive Stufe. Beim Ablauf des Timers verschwindet der Freudenspender mit 1 HP.",
                        evidence=dict(model=m['path'],modelSha256=m['sha256'],bdxSha256=sh,modeSelectionLines=span,activeCollisionGroup=rec['group'],collisionEnableLine=collisionSpan[-1],commandMessage=rec['message'],awardLines=award,action='rc_gacha',prizeCall='syscall 6, 1',deathRowAfterAward=142)))
    for hp,expected in [(1.0,138),(.75001,138),(.75,139),(.5,140),(.25,141),(.01,141)]:
        match=[r['prizeRow'] for r in out if (r['hpPercentExclusiveLower'] is None or hp*100>r['hpPercentExclusiveLower']) and hp*100<=r['hpPercentInclusiveUpper']]
        assert match==[expected]
    (ROOT/'conditional-drops.json').write_text(json.dumps(out,indent=2,ensure_ascii=False)+'\n',encoding='utf-8')
    print("Verified four reward rows, four collision group/command links, both labels, escape, post-award reset, and six equality/edge cases.")
if __name__=='__main__':main()
