using System.Security.Cryptography;
using KH2Trainer.Core;

internal static class AbilityLoadoutTests
{
    private const uint Now=40;
    private const ulong Ticket=(1UL<<52)-1;
    private const int Header=579, First=580, ActionSlot=596;
    private sealed class Fixture
    {
        internal readonly TrainerSnapshot Frame = new() {
            Connected=true, Status=1, SceneReady=true, ProtocolVersion=BridgeProtocol.Version };
        internal Fixture()
        {
            Put(463,Now); Put(456,1); Role(PlayerRole.Sora);
            Put(40,1); Put(47,0); Put(81,0);
            for (int i=0;i<16;++i) Put(First+i,0);
            Put(ActionSlot,Ticket);
            Budget();
        }
        internal void Role(PlayerRole role,GameplayBlockers blockers=GameplayBlockers.None)
        {
            Put(457,(int)role); Put(458,(int)blockers);
            Put(459,blockers==0 && role is PlayerRole.Sora or PlayerRole.Roxas or PlayerRole.Mickey ? 1 : 0);
        }
        internal void Put(int slot,double value)
        {
            Frame.Supported[slot/64]|=1UL<<(slot%64);
            Frame.Valid[slot/64]|=1UL<<(slot%64);
            Frame.Values[slot]=value;
        }
        internal void Budget(int maximum=10,int basis=10,int used=0,int form=0,bool roxas=false,int boost=0)
        {
            Put(Header,(uint)maximum | (ulong)basis<<16 | (ulong)used<<32 | (ulong)form<<41 |
                (roxas?1UL<<44:0) | (ulong)boost<<45);
        }
        internal void Learn(int position,int code,bool on=false)
        {
            int word=First+position/5, shift=position%5*9;
            ulong clear=(ulong)Frame.Values[word] & ~(511UL<<shift);
            Put(word,clear|(((uint)code|(on?256UL:0))<<shift));
        }
        internal AbilityLoadout? Read()=>AbilityLoadout.FromSnapshot(Frame,Now);
    }

    internal static void Run(Action<bool,string> check)
    {
        var all=AbilityCatalog.All;
        // SHA-256 of little-endian ITEM id and the two bytes at +6/+7, in publication code order.
        // Extracted independently from Steam 03system.bin/item, b5b53266...241c4a2.
        byte[] fields=all.SelectMany(a=>new[]{(byte)a.Id,(byte)(a.Id>>8),(byte)a.Class,(byte)a.Cost}).ToArray();
        check(all.Count==171 && all.Select(a=>a.Id).Distinct().Count()==171 &&
            Convert.ToHexString(SHA256.HashData(fields))=="7D910BB971170A4ED5FDC050AB610AEF28EB5FDC66842B5321B33D79D8ED480D",
            "AP catalog: 171 independent ITEM ids, classes and costs in code order");
        int[] allowed=[390,391,392,396,397,398,399,400,405,406,407,408,409,410,411,412,413,414,542];
        check(all.Where(a=>a.Support).Select(a=>a.Id).Order().SequenceEqual(allowed) &&
            all[0].Name(true)=="Reflektor" && all[^1].Name(false)=="Protectga",
            "AP catalog: exact 19 support ids and localized edges");
        var f=new Fixture();
        var empty=f.Read()!;
        check(empty is {Learned:0,Enabled:0,Empty:80,Used:0,Free:10,Suppressed:0,Ticket:Ticket} &&
            empty.FirstOverflow==null && empty.Offers.Count==0,"AP loadout: empty publication");
        bool codes=true;
        foreach(var ability in all)
        {
            f=new Fixture(); f.Learn(79,ability.Code);
            f.Budget(ability.Cost,ability.Cost);
            var view=f.Read()!;
            codes &= view.Entries.Single() is { Index:79, Enabled:false } entry &&
                entry.Ability==AbilityCatalog.ById(ability.Id) && view.Offers.Count==(allowed.Contains(ability.Id)?1:0);
            if(ability.Support)
            {
                var offer=view.Offers.Single();
                codes &= offer.Arguments().SequenceEqual(new[]{(double)Ticket,79,ability.Id}) &&
                    offer.Tip(true).EndsWith("0 AP frei") && offer.Tip(false).EndsWith("0 AP left");
                f.Budget(ability.Cost-1,ability.Cost-1);
                codes &= f.Read()!.Offers.Count==0;
            }
            f.Learn(79,ability.Code,true); f.Budget(10,10,ability.Cost);
            codes &= f.Read() is {Enabled:1,Offers.Count:0} active && active.Used==ability.Cost;
        }
        check(codes,"AP loadout: all 171 codes, exact-cost offers, action arguments and one AP short");
        f=new Fixture(); f.Learn(0,81,true); f.Learn(4,81); f.Learn(5,1,true); f.Learn(79,81);
        f.Budget(12,10,7);
        var sparse=f.Read()!;
        check(sparse is { Learned:4, Empty:76, Enabled:2, Free:5 } &&
              sparse.Entries.Select(e=>e.Index).SequenceEqual(new[]{0,4,5,79}) &&
              sparse.Offers.Select(e=>e.Index).SequenceEqual(new[]{4,79}) &&
              sparse.Offers.All(o=>o.Ability.Id==390 && o.Free==5),
              "AP loadout: preserve indices across holes, duplicate copies and word boundaries");
        for(int form=1;form<=6;++form)
        {
            f.Budget(12,10,7,form);
            check(f.Read() is {Roxas:false,Used:7,Suppressed:1,Offers.Count:0,Ticket:0} v && v.Form==form,
                $"AP loadout: Sora form {form} charges suppressed abilities and blocks actions");
        }
        f.Budget(12,10,7,7); check(f.Read()==null,"AP loadout: reject Sora with Roxas form");
        f.Role(PlayerRole.Roxas); check(f.Read()==null,"AP loadout: role/header disagreement");
        for(int form=0;form<8;++form)
        {
            f.Budget(12,10,7,form,true);
            var v=f.Read();
            check(form is 0 or 7 ? v is { Roxas:true, Route:null, FirstOverflow:null, Ticket:0, Offers.Count:0 } &&
                v.Form==(form==7?10:0) && v.Suppressed==(form==7?1:0) : v==null,
                $"AP loadout: Roxas header form {form}");
        }
        f.Budget(12,10,7);f.Role(PlayerRole.Sora);
        foreach(var role in new[]{PlayerRole.Unknown,PlayerRole.Other,PlayerRole.Mickey})
        {
            f.Role(role); check(f.Read()==null,$"AP loadout: reject {role}");
        }
        foreach(var flag in new[]{ GameplayBlockers.Menu,GameplayBlockers.Cutscene,GameplayBlockers.InputBlocked,
                                   GameplayBlockers.TrainerActorFreeze,GameplayBlockers.TrainerFieldPause })
        {
            f.Role(PlayerRole.Sora,flag);
            check(f.Read() is {Used:7,Ticket:0,Offers.Count:0},$"AP loadout: observation only during {flag}");
        }
        foreach(var flag in new[]{GameplayBlockers.Unknown,GameplayBlockers.NoPlayer,GameplayBlockers.Dead,
                                   GameplayBlockers.Loading,GameplayBlockers.Transition})
        {
            f.Role(PlayerRole.Sora,flag);check(f.Read()==null,$"AP loadout: reject {flag}");
        }
        f=new Fixture();f.Learn(0,81);
        f.Put(463,unchecked(Now-1000));check(f.Read() is {Offers.Count:1},"AP loadout: fresh through tick wrap");
        f.Put(463,unchecked(Now-1001));check(f.Read()==null,"AP loadout: stale through tick wrap");
        f.Put(463,Now+1);check(f.Read()==null,"AP loadout: future timestamp");
        f.Put(463,Now); f.Put(456,0); check(f.Read()==null,"AP loadout: unknown publication");
        f.Put(456,1); f.Put(459,0); check(f.Read()==null,"AP loadout: incoherent control flag"); f.Put(459,1);
        check(new[]{f.Frame with {SceneReady=false},f.Frame with {Connected=false},f.Frame with {ErrorCode=1},
            f.Frame with {ProtocolVersion=BridgeProtocol.Version+1},f.Frame with {Status=0}}
            .All(s=>AbilityLoadout.FromSnapshot(s,Now)==null),"AP loadout: connection, scene, version and error guards");
        for(int slot=Header;slot<=ActionSlot;++slot)
        {
            bool Safe() => slot==ActionSlot ? f.Read() is {Ticket:0, Offers.Count:0, Learned:1} : f.Read()==null;
            double saved=f.Frame.Values[slot];
            f.Frame.Valid[slot/64]&=~(1UL<<(slot%64)); bool safe=Safe(); f.Put(slot,saved);
            f.Frame.Supported[slot/64]&=~(1UL<<(slot%64));safe&=Safe(); f.Put(slot,saved);
            foreach(double bad in new[]{double.NaN,double.NegativeInfinity,double.PositiveInfinity,-1,0.5,
                (double)(1UL<<(slot==Header || slot==ActionSlot?52:45))})
            {
                f.Put(slot,bad); safe&=Safe();
            }
            check(safe,$"AP loadout: invalid, missing, unsupported or oversized word {slot}");
            f.Put(slot,saved);
        }
        f.Put(ActionSlot,0); check(f.Read() is {Offers.Count:0},"AP loadout: zero ticket");
        f=new Fixture();
        foreach(int bad in new[]{172,255,256,511})
        {
            f.Learn(79,bad&255,(bad&256)!=0); check(f.Read()==null,$"AP loadout: invalid final code {bad}");
        }
        f=new Fixture(); f.Budget(439,199,0,0,false,100);
        check(f.Read() is {Maximum:439, Base:199, Boost:100, Free:439},"AP loadout: full legal AP range");
        f.Budget(440,199,0,0,false,100);check(f.Read()==null,"AP loadout: 241 gear AP");
        f.Budget(200,200);check(f.Read()==null,"AP loadout: base above 199");
        f.Budget(101,101,0,0,false,101);check(f.Read()==null,"AP loadout: boost above 100");
        f.Budget(10,9,0,0,false,10);check(f.Read()==null,"AP loadout: boost exceeds base");
        f.Budget(9,10);check(f.Read()==null,"AP loadout: maximum below base");
        f.Budget(10,10,1);check(f.Read()==null,"AP loadout: incorrect used AP");
        for(int i=0;i<80;i++)f.Learn(i,32,true);
        f.Budget(10,10,400);
        check(f.Read() is {Learned:80, Enabled:80, Empty:0, Used:400, Free:0, Offers.Count:0} full &&
            full.Tip(true)=="Sora · 400/10 AP · 80/80 voll" && full.Tip(false)=="Sora · 400/10 AP · 80/80 full",
            "AP loadout: 80 charged copies, over-budget readout and no unsigned wrap");
        // Known original LVUP award levels, independent of LevelRoutes.Rewards.
        int[] rewards=[7,9,12,15,17,20,23,25,28,31,33,36,39,41,44,47,49,53,59,65,73,85,99];
        bool overflow=true;
        f=new Fixture();
        for(int i=0;i<80;i++) f.Learn(i,1);
        for(int free=0;free<=23;++free)
        {
            if(free>0) f.Learn((free*17)%80,0);
            foreach(var step in LevelRoutes.Steps)
            {
                f.Put(40,step.Level); f.Put(81,step.Total); f.Put(47,step.Level%3);
                var view=f.Read()!;
                int expected=rewards.Where(r=>r>step.Level).Skip(free).FirstOrDefault();
                overflow &= view.Empty==free && view.Route?.Level==step.Level &&
                    (view.FirstOverflow?.Level??0)==expected;
            }
        }
        check(overflow,"AP loadout: exact first unplaceable reward at every level and 0–23 holes");
        f=new Fixture();for(int i=0;i<80;++i)f.Learn(i,1);
        f.Put(40,7);f.Put(81,LevelRoutes.Steps[6].Total);
        check(f.Read()!.FirstOverflow?.Level==9,"AP loadout: current reward is excluded");
        f.Put(81,0);
        check(f.Read() is {Learned:80,Route:null,FirstOverflow:null},"AP loadout: inconsistent EXP clears prediction only");
    }
}
