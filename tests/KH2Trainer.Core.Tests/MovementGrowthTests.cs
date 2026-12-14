using System.Security.Cryptography;
using KH2Trainer.Core;

internal static class MovementGrowthTests
{
    private const uint Now=40;
    private static readonly int[] Heights=[0,235,310,385,585,585];
    // Order follows runtime ranks, not the order of the five forms.
    private static readonly int[] Forms=[1,2,4,5,3], FirstIds=[94,98,102,106,564];
    private static readonly string[] De=["Sportsfreund","Sprint","Luftsprung","Gleiter","Ausweichrolle"];
    private static readonly string[] En=["High Jump","Quick Run","Aerial Dodge","Glide","Dodge Roll"];
    // Independent copy of the EXP columns in the original 00battle.bin/fmlv rows.
    private static readonly int[][] Costs=[
        [],[80,160,280,448,560,672,0],[12,24,48,76,133,157,0],[3,6,12,19,23,27,0],
        [40,80,140,224,448,668,0],[12,24,48,76,133,157,0]
    ];

    private sealed class Fixture
    {
        internal readonly TrainerSnapshot Frame=new() {
            Connected=true, Status=1, SceneReady=true, ProtocolVersion=BridgeProtocol.Version };
        internal Fixture()
        {
            Put(463,Now);Put(456,1);Role(PlayerRole.Sora);
            Growth();
        }
        internal void Put(int slot,double value)
        {
            Frame.Supported[slot/64]|=1UL<<(slot%64);
            Frame.Valid[slot/64]|=1UL<<(slot%64);
            Frame.Values[slot]=value;
        }
        internal void Role(PlayerRole role,GameplayBlockers blockers=GameplayBlockers.None)
        {
            Put(457,(int)role);Put(458,(int)blockers);
            Put(459,blockers==0 && role is PlayerRole.Sora or PlayerRole.Roxas or PlayerRole.Mickey ? 1 : 0);
        }
        internal void Growth(int ranks=0,int special=0,bool allowed=true,bool blocked=false,int form=0,bool roxas=false,float basis=123.5f)
        {
            int rank=special!=0?5:ranks&7;
            bool table=rank>0 && allowed && !blocked;
            int word=ranks|(special<<15)|(form<<17)|(roxas?1<<21:0)|(table?3<<22:0)|
                (allowed?1<<24:0)|(blocked?1<<25:0);
            Put(597,word);Put(598,basis);Put(599,table?Heights[rank]:basis);
        }
        internal void Training(int active,int level,int exp,int cap=7,bool allowed=true)
        {
            // Reserve the requested form first. Other owned forms stay at level one.
            int owned=active is >=1 and <=5 && level>0 ? 1<<(active+3) : 0;
            int left=cap-2-(owned==0?0:1);
            for(int i=1;i<=5 && left>0;++i)
            {
                if(i==active)continue;
                owned|=1<<(i+3);--left;
            }
            ulong a=(ulong)owned<<39|(ulong)active<<48|(allowed?1UL<<51:0);
            ulong b=a;
            for(int i=1;i<=5;++i)
            {
                ulong value=(i==active?(ulong)(level+8*exp):(owned&(1<<(i+3)))!=0?1UL:0)<<(13*(i%3));
                if(i<3)a|=value;else b|=value;
            }
            Put(171,a);Put(172,b);Put(22,0);
        }
        internal MovementGrowth? Read()=>MovementGrowth.FromSnapshot(Frame,Now);
        internal MovementTraining? Goal()=>MovementTraining.FromSnapshot(Frame,Now);
    }

    internal static void Run(Action<bool,string> check)
    {
        VerifyTable(check);
        CheckRanks(check);
        CheckFailures(check);
        CheckTraining(check);
    }

    private static void VerifyTable(Action<bool,string> check)
    {
        using var buffer=new MemoryStream();
        using var output=new BinaryWriter(buffer);
        output.Write(5);
        for(int i=0;i<5;i++)output.Write(24+68*i);
        for(int rank=1;rank<=5;++rank)
        for(int offset=0;offset<=64;offset+=4)output.Write(MovementLevels.Value(rank,offset));
        output.Flush();
        check(buffer.Length==364 && Convert.ToHexString(SHA256.HashData(buffer.ToArray()))==
            "271F672628317001F5900926CAEEE54512D81F5FE161084D85491F8AAFCD343E",
            "Movement: all 85 FMAB values reconstruct the original 364 bytes");
        for(int i=0;i<5;++i)
        {
            var move=(GrowthMove)i;
            check(MovementLevels.Name(move,true)==De[i] && MovementLevels.Name(move,false)==En[i] &&
                MovementLevels.FormId(move)==Forms[i] && MovementLevels.FirstId(move)==FirstIds[i],
                $"Movement: SYS labels, first ability and drive mapping for {move}");
        }
        static bool Refuses(Action read)
        {
            try { read(); return false; } catch(ArgumentOutOfRangeException) { return true; }
        }
        check(Refuses(()=>MovementLevels.Value(0,0)) && Refuses(()=>MovementLevels.Value(6,0)) &&
            Refuses(()=>MovementLevels.Value(1,-4)) && Refuses(()=>MovementLevels.Value(1,68)) &&
            Refuses(()=>MovementLevels.Value(1,1)) && Refuses(()=>MovementLevels.FormId((GrowthMove)5)) &&
            Refuses(()=>MovementLevels.FirstId((GrowthMove)(-1))) && Refuses(()=>MovementLevels.Rank(6,false)),
            "Movement: reject unknown ranks, fields and movement IDs");
    }

    private static void CheckRanks(Action<bool,string> check)
    {
        var f=new Fixture();
        var de=new HashSet<string>();var en=new HashSet<string>();
        int cases=0,errors=0;
        var expected=new int[5];
        for(int n=0;n<3125;++n)
        {
            int digits=n,packed=0;
            for(int i=0;i<5;++i){expected[i]=digits%5;digits/=5;packed|=expected[i]<<(3*i);}
            for(int special=0;special<=3;++special)
            for(int gate=0;gate<3;++gate)
            {
                f.Growth(packed,special,gate!=0,gate==2);
                var g=f.Read();
                int jump=special==0?expected[0]:5;
                bool table=gate==1 && jump>0;
                ++cases;
                if(g==null){++errors;continue;}
                bool valid=g.Special==(special!=0) && g.RoomOverride==((special&1)!=0) &&
                    g.FlagOverride==((special&2)!=0) && g.HighJump==table && g.Motion==(table?201:3) &&
                    g.JumpAllowed==(gate!=0) && g.JumpBlocked==(gate==2) && g.Basis==123.5f &&
                    g.Selected==(table?Heights[jump]:123.5f);
                for(int i=0;i<5;++i)
                    valid &= g.Stored((GrowthMove)i)==expected[i] && g.Effective((GrowthMove)i)==(special==0?expected[i]:5);
                if(!valid)++errors;
                if(gate==1){de.Add(g.Tip(true));en.Add(g.Tip(false));}
            }
        }
        check(cases==37500 && errors==0,"Movement: 3125 rank vectors x four override masks x three jump gates");
        check(de.Count==3126 && en.Count==3126 && de.Contains("Alle fünf Bewegungen · Sonderstufe 5") &&
            en.Contains("Jump MAX · Run 3 · Air 2 · Glide 1 · Roll 0"),"Movement: unique localized stored ranks plus special rank");
        f.Growth(2);
        check(f.Read()!.JumpTip(true)=="Sportsfreund 2 · 310 (Basis 123,5)" &&
            f.Read()!.JumpTip(false)=="High Jump 2 · 310 (base 123.5)","Movement: localized table height");
        f.Growth(0,special:1,blocked:true);
        check(f.Read()!.JumpTip(true)=="Grundsprung 123,5 · Sportsfreund pausiert" &&
            f.Read()!.JumpTip(false)=="Base jump 123.5 · High Jump inactive","Movement: special rank does not bypass actor fallback");
        f.Growth(0,basis:0);
        check(f.Read()!.JumpTip(false)=="Base jump 0 · High Jump off","Movement: rank zero uses exact zero basis");
        f.Growth(4,basis:1000);
        check(f.Read() is {Basis:1000,Selected:585,Motion:201},"Movement: height limit includes 1000");
        f.Growth(2,blocked:true,basis:310);
        check(f.Read() is {Basis:310,Selected:310,HighJump:false,Motion:3},"Movement: equal heights never imply table motion");
    }

    private static void CheckFailures(Action<bool,string> check)
    {
        var f=new Fixture();
        for(int i=0;i<5;++i)
        {
            bool rejects=true;
            for(int invalid=5;invalid<8;++invalid)
            {
                f.Growth(special:3); f.Frame.Values[597]+=invalid<<(3*i);
                rejects &= f.Read()==null;
            }
            check(rejects,$"Movement: invalid stored ranks rejected under both overrides, move {i}");
        }
        f.Growth(1);
        for(int slot=597;slot<=599;++slot)
        {
            double saved=f.Frame.Values[slot];
            f.Frame.Valid[slot/64]&=~(1UL<<(slot%64)); bool safe=f.Read()==null; f.Put(slot,saved);
            f.Frame.Supported[slot/64]&=~(1UL<<(slot%64)); safe&=f.Read()==null; f.Put(slot,saved);
            foreach(double bad in new[]{double.NaN,double.NegativeInfinity,double.PositiveInfinity,-1,
                slot==597?0.25:0.1,slot==597?(double)(1<<26):1001})
            {
                f.Put(slot,bad); safe&=f.Read()==null;
            }
            f.Put(slot,saved);
            check(safe,$"Movement: malformed, missing or unsupported data at {slot}");
        }
        bool coherent=true;
        for(int flags=0;flags<16;++flags)
        {
            bool allowed=(flags&4)!=0,blocked=(flags&8)!=0,table=allowed&&!blocked;
            f.Put(597,1|(flags<<22)); f.Put(599,table?235:123.5);
            coherent &= (f.Read()!=null)==(!(blocked&&!allowed) && (flags&3)==(table?3:0));
        }
        check(coherent,"Movement: all combinations of jump, motion and gate flags");
        f.Growth(3);f.Put(599,310);check(f.Read()==null,"Movement: wrong table height");
        f.Growth(3,blocked:true);f.Put(599,385);check(f.Read()==null,"Movement: wrong fallback height");
        f.Growth(3,special:2);f.Put(599,385);check(f.Read()==null,"Movement: normal height during override");
        for(int role=1;role<=2;++role)
        {
            f.Role((PlayerRole)role);
            bool roles=true;
            for(int form=0;form<16;++form)
            {
                f.Growth(form:form,roxas:role==2);
                roles &= (f.Read()!=null)==(role==1?form<=6:form is 0 or 10);
                f.Growth(form:form,roxas:role!=2);roles &= f.Read()==null;
            }
            check(roles,$"Movement: all 16 form fields and inconsistent role bit for {(PlayerRole)role}");
        }
        f.Growth();
        foreach(var role in new[]{PlayerRole.Unknown,PlayerRole.Other,PlayerRole.Mickey})
        {
            f.Role(role);check(f.Read()==null,$"Movement: reject {role}");
        }
        foreach(var flag in new[]{GameplayBlockers.Unknown,GameplayBlockers.NoPlayer,GameplayBlockers.Dead,
                                   GameplayBlockers.Loading,GameplayBlockers.Transition})
        {
            f.Role(PlayerRole.Sora,flag);check(f.Read()==null,$"Movement: reject {flag}");
        }
        f.Role(PlayerRole.Sora,GameplayBlockers.Menu);check(f.Read()!=null,"Movement: menu allows a read-only observation");
        f.Role(PlayerRole.Sora);f.Put(463,unchecked(Now-1000));check(f.Read()!=null,"Movement: fresh across tick wrap");
        f.Put(463,unchecked(Now-1001));check(f.Read()==null,"Movement: expired across tick wrap");
        f.Put(463,Now+1);check(f.Read()==null,"Movement: future publication");
        f.Put(463,Now);f.Put(456,0);check(f.Read()==null,"Movement: unknown publication");
        f.Put(456,1);f.Put(459,0);check(f.Read()==null,"Movement: incoherent control state");f.Put(459,1);
        check(new[]{f.Frame with {SceneReady=false},f.Frame with {Connected=false},f.Frame with {ErrorCode=1},
            f.Frame with {ProtocolVersion=BridgeProtocol.Version+1},f.Frame with {Status=0}}
            .All(s=>MovementGrowth.FromSnapshot(s,Now)==null),"Movement: connection, scene, version and error guards");
    }

    private static void CheckTraining(Action<bool,string> check)
    {
        var f=new Fixture();
        int[] next=[0,3,3,5,5,7,7,0];
        for(int move=0;move<5;++move)
        {
            int id=Forms[move];
            f.Growth(form:id);
            int errors=0,cases=0;
            for(int level=1;level<=7;++level)
            {
                int target=next[level],required=0;
                for(int i=level;i<target;++i)required+=Costs[id][i-1];
                for(int cap=3;cap<=7;++cap)
                for(int exp=0;exp<Math.Max(1,Costs[id][level-1]);++exp)
                for(int allow=0;allow<2;++allow)
                {
                    f.Training(id,level,exp,cap,allow!=0);
                    var goal=f.Goal();
                    var state=TrainingState.FromSnapshot(f.Frame,Now);
                    ++cases;
                    if(goal==null || state==null || goal.Form!=id || goal.Level!=level || goal.Target!=target ||
                        goal.Cap!=cap || goal.ExpLeft!=required-exp || goal.ExpAllowed!=(allow!=0) ||
                        goal.Reachable!=(allow!=0 && target!=0 && target<=cap) ||
                        MovementTraining.ForMove(state.Value,(GrowthMove)move)!=goal) ++errors;
                }
                f.Training(id,level,Costs[id][level-1]+(level==7?1:0));
                if(f.Goal()!=null)++errors;
                if(level==7)continue;
                f.Training(id,level,0);
                var attainable=f.Goal()!;
                if(!attainable.Tip(true).Contains(De[move]+" LV. "+((target-1)/2)) ||
                   !attainable.Tip(false).Contains(En[move]) ||
                   !attainable.Tip(false).Contains(required+" EXP left"))++errors;
            }
            check(cases==(Costs[id].Sum()+1)*10 && errors==0,
                $"Movement training: {En[move]} all EXP values, levels 1–7, caps 3–7 and both EXP gates");
            f.Training(id,0,0,2);
            check(f.Goal() is {Level:0,Cap:2,Target:0,Reachable:false},$"Movement training: locked {En[move]}");
        }
        f.Growth(form:1);f.Training(1,1,79);
        check(f.Goal() is {Target:3,ExpLeft:161,Reachable:true},"Movement training: two levels away counts remaining EXP only");
        f.Training(1,4,447,4);
        var capped=f.Goal()!;
        bool rejected=false;
        try { _=capped.Tip(true); } catch(InvalidOperationException) { rejected=true; }
        check(rejected && capped is {Target:5,ExpLeft:1,Reachable:false},"Movement training: no tip above current cap");
        f.Training(1,6,671,7,false);
        check(f.Goal() is {Target:7,ExpLeft:1,ExpAllowed:false,Reachable:false},"Movement training: EXP block at final threshold");
        f.Training(1,6,671);f.Put(22,1);
        check(f.Goal() is {Reachable:true},"Movement training: held timer alone does not block Drive EXP");
        f.Put(172,f.Frame.Values[172]+(1UL<<39));check(f.Goal()==null,"Movement training: mismatched ownership fields");
        f.Training(1,5,0);f.Put(22,2);check(f.Goal()==null,"Movement training: invalid timer flag");
        f.Training(2,2,0);check(f.Goal()==null,"Movement training: active form changed");
        // Base Sora uses Active 6, or 0 while a summon is running. Anti uses 6 as well.
        for(int form=0;form<=6;++form)
        {
            f.Growth(form:form);
            bool matches=true;
            for(int active=0;active<=6;++active)
            {
                f.Training(active,1,0);
                if(active==0)
                {
                    f.Put(171,f.Frame.Values[171]+(1UL<<39)+1); // owned summon, level one
                    f.Put(172,f.Frame.Values[172]+(1UL<<39));
                }
                var goal=f.Goal();
                bool ordinary=form is >=1 and <=5 && active==form;
                bool inactive=form==0 && active is 0 or 6 || form==6 && active==6;
                matches &= ordinary ? goal is {Level:1,Target:3,Reachable:true} && goal.Form==form :
                    inactive ? goal is {Level:0,Target:0,Reachable:false} && goal.Form==active : goal==null;
            }
            check(matches,$"Movement training: all active codes for Sora form {form}");
        }
        f.Growth(form:6);f.Training(7,0,0);
        check(f.Goal()==null,"Movement training: reject active code seven");
        f.Role(PlayerRole.Roxas);f.Growth(roxas:true);f.Training(0,0,0);
        check(f.Read()!=null && f.Goal()==null,"Movement training: Roxas has a movement readout only");
        f.Role(PlayerRole.Sora);f.Growth(form:3);f.Training(3,2,5);
        f.Put(463,unchecked(Now-1001));check(f.Goal()==null,"Movement training: stale data");
        f.Put(463,Now);f.Frame.Valid[599/64]&=~(1UL<<(599%64));check(f.Goal()==null,"Movement training: missing movement data");
        f.Growth(form:3);f.Frame.Valid[171/64]&=~(1UL<<(171%64));
        check(f.Read()!=null && f.Goal()==null,"Movement training: missing form data leaves movement readout available");
    }
}
