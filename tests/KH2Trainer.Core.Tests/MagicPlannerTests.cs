using KH2Trainer.Core;

internal static class MagicPlannerTests
{
    private const uint Now = 40;
    private const long Rule = (1L << 52) - 1, Pulse = (1L << 51) + 1;
    // Independent expectations from 00battle/magc, 03system/cmd, 03system/item and both SYS archives.
    private static readonly int[] Commands = [49,119,120,51,121,122,50,123,124,52,125,126,174,175,176,177,178,179];
    private static readonly int[] Items = [21,22,23,24,87,88], Slots = [20,21,22,23,79,80];
    private static readonly int[] Messages = [34056,34062,34059,34065,34068,34071], Costs = [12,15,18,255,30,10];
    private static readonly string[] En = "Fire Fira Firaga Blizzard Blizzara Blizzaga Thunder Thundara Thundaga Cure Cura Curaga Magnet Magnera Magnega Reflect Reflera Reflega".Split();
    private static readonly string[] De = "Feuer Feura Feuga Eis Eisra Eisga Blitz Blitzra Blitzga Vita Vitra Vigra Magnet Magnera Magnega Reflek Reflera Reflega".Split();

    private sealed class Fixture
    {
        internal readonly TrainerSnapshot Frame = new() {
            Connected=true, Status=1, SceneReady=true, ProtocolVersion=BridgeProtocol.Version };
        internal Fixture()
        {
            Put(456,1); Put(463,Now); Role(PlayerRole.Sora);
            Put(19,0); Put(501,0); Put(664,Rule); Put(666,Pulse);
            Set();
        }
        internal void Put(int slot, double value)
        {
            Frame.Supported[slot/64] |= 1UL<<(slot%64);
            Frame.Valid[slot/64] |= 1UL<<(slot%64);
            Frame.Values[slot] = value;
        }
        internal void Hide(int slot, bool unsupported)
        {
            var mask = unsupported ? Frame.Supported : Frame.Valid;
            mask[slot/64] &= ~(1UL<<(slot%64));
        }
        internal void Role(PlayerRole role, GameplayBlockers blockers = GameplayBlockers.None)
        {
            Put(457,(int)role); Put(458,(int)blockers);
            Put(459,blockers==0 && role is PlayerRole.Sora or PlayerRole.Roxas or PlayerRole.Mickey ? 1 : 0);
        }
        internal void Set(int levels=4095, int rules=0, int mp=23, int max=100, float total=0, float left=0,
            int form=0, bool roxas=false, bool blocked=false)
        {
            // Assemble this independently of MagicPlanner, preserving the top bit in a double.
            long word=(long)levels + ((long)rules<<12) + ((long)mp<<18) + ((long)max<<26) +
                (total>0 ? 1L<<34 : 0) + ((long)form<<35) + (roxas ? 1L<<39 : 0) + (blocked ? 1L<<40 : 0);
            Put(2,mp); Put(3,max); Put(23,left); Put(662,word); Put(663,total); Put(665,left);
            Put(12,form); Put(461,roxas ? 14 : 1); Put(462,form); Put(66,2); Put(67,0);
        }
        internal MagicPlanner? Read() => MagicPlanner.FromSnapshot(Frame, Now);
        internal MagicPlanner Valid() => Read() ?? throw new Exception("Fresh magic data unexpectedly rejected");
    }

    private static bool Rejects<T>(Action action) where T : Exception
    {
        try { action(); return false; }
        catch (T) { return true; }
    }

    public static void Run(Action<bool,string> check)
    {
        check(MagicPlanner.Feature=="magic.planner" && MagicPlanner.Rule=="magic.rule" &&
            MagicPlanner.Pulse=="magic.pulse" && MagicPlanner.Slot==662 &&
            MagicPlanner.RuleSlot==664 && MagicPlanner.PulseSlot==666, "Magic planner: native feature and value slots");
        Catalog(check);
        Rankings(check);
        Gauge(check);
        Readiness(check);
        Integrity(check);
    }

    private static void Catalog(Action<bool,string> check)
    {
        bool data=MagicCatalog.All.Count==18, variants=true, budgets=true;
        for(int i=0; i<18; ++i)
        {
            int family=i/3, level=i%3+1;
            var spell=MagicCatalog.Get(family,level);
            data &= spell==MagicCatalog.All[i] && spell==MagicCatalog.ByCommand(Commands[i]) &&
                spell==MagicCatalog.Find(Commands[i]) && spell.Family==family && spell.Level==level &&
                spell.Command==Commands[i] && spell.Item==Items[family] && spell.Slot==Slots[family] &&
                spell.Message==Messages[family]+level-1 && spell.Cost==Costs[family] && spell.Special==(family==3) &&
                spell.Name(true)==De[i] && spell.Name(false)==En[i] &&
                spell.ItemName(true)==(family==5 ? "Reflekt" : De[family*3])+"-Element" &&
                spell.ItemName(false)==En[family*3]+" Element" &&
                spell.CostLabel(true)==(family==3 ? "Alle MP" : Costs[family]+" MP") &&
                spell.CostLabel(false)==(family==3 ? "All MP" : Costs[family]+" MP");
            for(int world=0; world<256; ++world)
            {
                bool lion=world==10, finisher=family is not (3 or 4);
                int ground=56+3*family;
                var row=spell.Variant(world);
                variants &= row.World==(lion ? 10 : 0) && row.GroundMotion==ground && row.HasFinisher==finisher &&
                    row.AirMotion==(lion ? ground : ground+2) &&
                    row.FinishMotion==(finisher ? (lion ? ground : ground+1) : 65535) &&
                    row.FileName=="magic/"+En[family*3].ToUpperInvariant()+"_"+level+(lion ? "lk" : "")+".mag";
            }
            for(int mp=0; mp<=255; ++mp)
            {
                var allowed = family==3 ? SpellBudget.All : mp<Costs[family] ? SpellBudget.Shortfall : SpellBudget.Covered;
                var disabled = family==3 ? SpellBudget.All : mp<Costs[family] ? SpellBudget.Blocked : SpellBudget.Covered;
                budgets &= MagicPlanner.Predict(spell,mp,true)==allowed && MagicPlanner.Predict(spell,mp,false)==disabled;
            }
        }
        check(data,"Magic catalog: original IDs, MP, bilingual item and command names of 18 spell levels");
        check(variants,"Magic catalog: 4608 world selections, motion fields, sentinels and archive names");
        check(budgets,"Magic planner: 9216 MP comparisons including equality, insufficient MP and Cure sentinel");
        check(MagicCatalog.Charge(true,true)=="MP aufladen" && MagicCatalog.Charge(false,true)=="MP nicht aufladen" &&
            MagicCatalog.Charge(true,false)=="MP Charge" && MagicCatalog.Charge(false,false)=="Don't MP Charge" &&
            MagicCatalog.Menu(true)=="Magie" && MagicCatalog.Menu(false)=="Magic" &&
            MagicCatalog.PrideLands(true)=="Das Geweihte Land" && MagicCatalog.PrideLands(false)=="Pride Lands",
            "Magic catalog: original menu labels in both languages");
        var m=new Fixture().Valid();
        bool invalid=true;
        foreach(int n in new[] { int.MinValue, -1, 0, 1, 2, 118, 127, 180, int.MaxValue })
            invalid &= MagicCatalog.Find(n)==null && Rejects<ArgumentOutOfRangeException>(()=>MagicCatalog.ByCommand(n));
        foreach(int n in new[] { int.MinValue, -1, 6, 7, int.MaxValue })
            invalid &= Rejects<ArgumentOutOfRangeException>(()=>MagicCatalog.Get(n,1)) &&
                Rejects<ArgumentOutOfRangeException>(()=>m.Level(n)) && Rejects<ArgumentOutOfRangeException>(()=>m.Budget(n));
        foreach(int n in new[] { int.MinValue, -1, 0, 4, int.MaxValue })
            invalid &= Rejects<ArgumentOutOfRangeException>(()=>MagicCatalog.Get(0,n));
        check(invalid && Rejects<ArgumentNullException>(()=>MagicPlanner.Predict(null!,0,true)) &&
            Rejects<ArgumentOutOfRangeException>(()=>MagicPlanner.Predict(MagicCatalog.Get(0,1),-1,false)) &&
            Rejects<ArgumentOutOfRangeException>(()=>MagicPlanner.Predict(MagicCatalog.Get(0,1),256,true)) &&
            Rejects<ArgumentOutOfRangeException>(()=>m.TargetMp(2)) && !m.Applicable(-1) && !m.Applicable(3),
            "Magic planner: invalid families, levels, commands, MP values and actions");
    }

    private static void Rankings(Action<bool,string> check)
    {
        var f=new Fixture();
        bool levels=true, actions=true, budget=true;
        for(int ranks=0; ranks<4096; ++ranks)
        for(int settings=0; settings<64; ++settings)
        {
            int mp=(ranks+settings)%31;
            f.Set(ranks,settings,mp);
            var m=f.Valid();
            bool canSet=false;
            for(int family=0; family<6; ++family)
            {
                int level=(ranks>>(2*family))&3;
                var spell=m.Spell(family);
                levels &= m.Level(family)==level && (level==0 ? spell==null : spell?.Command==Commands[3*family+level-1]);
                bool allow=level>0 && (family==3 || (settings&(1<<family))==0);
                bool edit=family!=3 && level>0;
                canSet |= edit;
                actions &= m.CanEdit(family)==edit && m.AllowsCharge(family)==allow;
                var expected=level==0 ? SpellBudget.Unlearned : family==3 ? SpellBudget.All :
                    Costs[family]<=mp ? SpellBudget.Covered : allow ? SpellBudget.Shortfall : SpellBudget.Blocked;
                budget &= m.Budget(family)==expected;
            }
            levels &= m.Learned==(ranks!=0);
            actions &= m.RuleToken==(canSet ? Rule : 0) && m.PulseToken==Pulse;
        }
        check(levels,"Magic planner: all 4096 learned spell combinations and 64 preference masks");
        check(actions,"Magic planner: independent family bits, no editable Cure, no ticket for empty or Cure-only menu");
        check(budget,"Magic planner: learned, unlearned, automatic charge, shortfall and equality in 262144 snapshots");

        // A parsed readout must stay independent of subsequent changes to the transport buffers.
        f.Set(levels:1+(2<<4)+(3<<6)+(1<<10),mp:17,rules:63);
        var saved=f.Valid();
        f.Set(levels:0,mp:42);
        check(saved.Tip(true)=="17/100 MP · Feuer · Blitzra · Vigra · Reflek" &&
            saved.Tip(false)=="17/100 MP · Fire · Thundara · Curaga · Reflect" &&
            !saved.AllowsCharge(0) && saved.AllowsCharge(3) && saved.Budget(2)==SpellBudget.Blocked &&
            f.Valid().Tip(true)=="42/100 MP" && !f.Valid().Learned,
            "Magic planner: bilingual summaries omit unlearned spells and retain the sampled values");
    }

    private static void Gauge(Action<bool,string> check)
    {
        var f=new Fixture();
        bool valid=true;
        for(int max=0; max<=255; ++max)
        for(int mp=0; mp<=max; ++mp)
        {
            f.Set(mp:mp,max:max);
            var m=f.Valid();
            valid &= m.Mp==mp && m.Maximum==max && !m.Charging && !m.CanBoost && m.RemainingPercent==0 &&
                m.Applicable(0)==(mp<max) && m.Applicable(1)==(mp>=2) && !m.Applicable(2) &&
                m.PulseToken==(mp<max || mp>=2 ? Pulse : 0) &&
                m.TargetMp(0)==(max-mp<30 ? max : mp+30) && m.TargetMp(1)==mp/2;
        }
        check(valid,"Magic planner: 32896 gauges from 0/0 to 255/255, capped gift and rounded-down half");
        f.Set(mp:0,max:0,levels:1+(3<<6));
        var empty=f.Valid();
        check(empty.PulseToken==0 && empty.Budget(0)==SpellBudget.NoGauge && empty.Budget(3)==SpellBudget.NoGauge &&
            empty.Budget(1)==SpellBudget.Unlearned && empty.Tip(true)=="Keine MP-Leiste · Feuer · Vigra" &&
            empty.Tip(false)=="No MP gauge · Fire · Curaga", "Magic planner: no MP action with a missing gauge");
        f.Set(mp:239,max:255);
        var full=f.Valid();
        check(full.PulseTip(0,true)=="239 → 255 MP" && full.PulseTip(1,false)=="239 → 119 MP" &&
            full.PulseTip(2,true)=="Restzeit halbiert" && full.PulseTip(2,false)=="Remaining time halved",
            "Magic planner: action details distinguish absolute MP from a halved timer");
        bool timer=true;
        foreach(var (total,rest,canBoost) in new (float,float,bool)[] {
            (15300,15300,true), (15300,1530,true), (15300,MathF.BitDecrement(1530),false),
            (100,10,true), (100,MathF.BitDecrement(10),false), (100,MathF.BitIncrement(10),true),
            (100,9.5f,false), (100,0,false), (0.0005f,0.0001f,true),
            (0.0005f,MathF.BitDecrement(0.0001f),false), (0.25f,0.125f,true) })
        {
            f.Set(levels:1+(1<<6),mp:0,total:total,left:rest);
            var m=f.Valid();
            timer &= m.Charging && m.Duration==total && m.Remaining==rest && m.CanBoost==canBoost &&
                !m.Applicable(0) && !m.Applicable(1) && m.Applicable(2)==canBoost &&
                m.Budget(0)==SpellBudget.Charging && m.Budget(3)==SpellBudget.Charging &&
                m.Budget(1)==SpellBudget.Unlearned && m.PulseToken==(canBoost ? Pulse : 0) &&
                m.RemainingPercent==(int)(100d*rest/total);
        }
        check(timer,"Magic planner: recharge limits, adjacent float32 thresholds, zero remaining and 10 percent");
        f.Set(levels:1,mp:0,total:240,left:60);
        var charging=f.Valid();
        check(charging.RemainingPercent==25 && charging.Tip(true)=="Aufladung · 25% übrig · Feuer" &&
            charging.Tip(false)=="Charging · 25% left · Fire","Magic planner: bilingual charging summary");
        f.Set(levels:1,mp:0,total:240,left:60,blocked:true);
        var blocked=f.Valid();
        check(blocked.MapBlocked && blocked.RuleToken==0 && blocked.PulseToken==0 && !blocked.CanEdit(0) &&
            blocked.Tip(true)=="Magie hier gesperrt · Feuer" && blocked.Tip(false)=="Magic blocked here · Fire",
            "Magic planner: a map restriction wins over recharge status and suppresses both actions");
    }

    private static void Readiness(Action<bool,string> check)
    {
        var f=new Fixture();
        bool roles=true;
        foreach(var role in Enum.GetValues<PlayerRole>())
        foreach(bool roxas in new[] {false,true})
        for(int form=0; form<=15; ++form)
        {
            f.Role(role); f.Set(form:form,roxas:roxas);
            bool accepted=roxas ? role==PlayerRole.Roxas && form is 0 or 10 : role==PlayerRole.Sora && form<=6;
            bool edit=accepted && !roxas && form==0;
            var m=f.Read();
            roles &= !accepted ? m==null : m!=null && m.Roxas==roxas && m.Form==form &&
                m.RuleToken==(edit ? Rule : 0) && m.PulseToken==(edit ? Pulse : 0) && m.CanEdit(5)==edit;
        }
        check(roles,"Magic planner: 160 role, Roxas flag and form combinations, only base Sora can edit");
        f.Set();
        bool blockers=true;
        for(int mask=0; mask<1024; ++mask)
        {
            f.Role(PlayerRole.Sora,(GameplayBlockers)mask);
            var m=f.Read();
            blockers &= (mask & (1|2|16|32|64))!=0 ? m==null : m!=null && m.Learned &&
                m.RuleToken==(mask==0 ? Rule : 0) && m.PulseToken==(mask==0 ? Pulse : 0);
        }
        check(blockers,"Magic planner: all 1024 blocker masks, no edits from a read-only observation");
        f.Role(PlayerRole.Sora);
        bool effects=true;
        foreach(double lockMp in new[] {0d,1,-1,0.5,double.NaN,double.PositiveInfinity})
        foreach(double challenge in new[] {0d,1,2,3,4,-1,1.5,double.NaN})
        {
            f.Put(19,lockMp); f.Put(501,challenge);
            var m=f.Valid();
            bool usable=lockMp==0 && challenge is 0 or 1 or 3;
            effects &= m.PulseToken==(usable ? Pulse : 0) && m.RuleToken==Rule;
        }
        check(effects,"Magic planner: MP lock and command challenge isolate pulse actions from spell preferences");
        bool optional=true;
        foreach(int slot in new[] {19,501,664,666})
        foreach(bool unsupported in new[] {false,true})
        {
            f=new Fixture();
            f.Hide(slot,unsupported);
            var m=f.Valid();
            optional &= m.RuleToken==(slot==664 ? 0 : Rule) && m.PulseToken==(slot==664 ? Pulse : 0);
        }
        check(optional,"Magic planner: absent optional values disable only the affected action");
        bool tokens=true;
        foreach(double value in new[] {double.NaN,double.PositiveInfinity,double.NegativeInfinity,-1,0,0.5,1.5,1L<<52})
        foreach(int slot in new[] {664,666})
        {
            f=new Fixture();
            f.Put(slot,value);
            var m=f.Valid();
            tokens &= m.RuleToken==(slot==664 ? 0 : Rule) && m.PulseToken==(slot==666 ? 0 : Pulse);
        }
        f=new Fixture();
        f.Put(664,1); f.Put(666,Rule);
        check(tokens && f.Valid() is { RuleToken:1, PulseToken:Rule },
            "Magic planner: corrupt tickets, one and the exact 52-bit upper bound");
    }

    private static void Integrity(Action<bool,string> check)
    {
        var f=new Fixture();
        bool required=true;
        foreach(int slot in new[] {2,3,23,456,457,458,459,463,662,663,665})
        foreach(bool unsupported in new[] {false,true})
        {
            f=new Fixture();
            f.Hide(slot,unsupported);
            required &= f.Read()==null;
        }
        check(required,"Magic planner: valid and supported bits required for each mandatory slot");
        var ok=new Fixture().Frame;
        bool envelopes=true;
        foreach(var bad in new[] { TrainerSnapshot.Disconnected, ok with { Connected=false }, ok with { Status=0 },
            ok with { SceneReady=false }, ok with { ErrorCode=1 }, ok with { ProtocolVersion=BridgeProtocol.Version+1 },
            ok with { Valid=[] }, ok with { Supported=[] }, ok with { Values=new double[662] } })
            envelopes &= MagicPlanner.FromSnapshot(bad,Now)==null;
        check(envelopes,"Magic planner: absent scene, bridge error, mismatched protocol and truncated transport arrays");
        f=new Fixture();
        f.Put(463,unchecked(Now-1000));
        bool age=f.Read()!=null;
        f.Put(463,unchecked(Now-1001)); age &= f.Read()==null;
        f.Put(463,Now+1); age &= f.Read()==null;
        f.Put(463,Now); age &= f.Read()!=null;
        check(age,"Magic planner: unsigned tick wrap, inclusive 1000 ms, stale and future publications");

        bool corrupt=true;
        foreach(var (slot,value) in new (int,double)[] {
            (2,22),(3,99),(23,1),(456,0),(457,5),(458,1024),(459,0),(463,40.5),
            (662,-1),(662,0.5),(662,1L<<41),(663,-1),(663,15301),(665,-1),(665,1) })
        {
            f=new Fixture(); f.Put(slot,value);
            corrupt &= f.Read()==null;
        }
        foreach(int slot in new[] {2,3,23,456,457,458,459,463,662,663,665})
        foreach(double value in new[] {double.NaN,double.PositiveInfinity,double.NegativeInfinity})
        {
            f=new Fixture(); f.Put(slot,value);
            corrupt &= f.Read()==null;
        }
        check(corrupt,"Magic planner: invalid header, non-finite fields, mismatched gauges, timers and control state");

        f=new Fixture();
        f.Set(mp:100,max:99); bool timer=f.Read()==null;
        f.Set(mp:1,total:20,left:10); timer &= f.Read()==null;
        f.Set(mp:0,max:0,total:1); timer &= f.Read()==null;
        f.Set(mp:0,total:20,left:21); timer &= f.Read()==null;
        f.Set(mp:0,total:15301); timer &= f.Read()==null;
        f.Set(mp:0,total:20,left:7); f.Put(23,8); timer &= f.Read()==null;
        f.Set(mp:0,total:20,left:7); f.Put(663,20.1); timer &= f.Read()==null;
        f.Set(mp:0,total:20,left:7); f.Put(23,7.1); f.Put(665,7.1); timer &= f.Read()==null;
        f.Set(mp:0,total:20); f.Put(663,0); timer &= f.Read()==null;
        f.Set(mp:0); f.Put(663,20); timer &= f.Read()==null;
        check(timer,"Magic planner: impossible MP, charge flag, remaining time and non-float32 timer combinations");
    }
}
