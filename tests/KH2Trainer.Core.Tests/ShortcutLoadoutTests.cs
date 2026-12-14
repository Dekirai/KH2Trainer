using KH2Trainer.Core;

internal static class ShortcutLoadoutTests
{
    private const uint Now=40;
    private const ulong Bridge=0x9ABCDEF012345678, Viewer=0xFEDCBA9876543210;
    private const long Edit=(1L<<52)-1, Offer=(1L<<51)+3;
    private static readonly int[] Limits=[698,701,704,683];
    private static readonly int[] Items=[23,20,21,22,242,243,244];
    private static readonly int[] Spells=[49,119,120,51,121,122,50,123,124,52,125,126,174,175,176,177,178,179];

    private sealed class Fixture
    {
        internal readonly TrainerSnapshot Frame=new() {
            ProtocolVersion=BridgeProtocol.Version, Connected=true, Status=1, SceneReady=true };
        internal Fixture()
        {
            Put(463,Now); Put(456,1); Put(457,1); Put(458,0); Put(459,1);
            Put(2,30); Put(3,100); Put(23,0); Put(663,0); Put(665,0);
            Put(19,0); Put(501,0); Put(673,Edit); Put(679,Offer);
            Set(); Lease();
        }
        internal void Put(int slot, double value)
        {
            Frame.Supported[slot/64]|=1UL<<(slot%64);
            Frame.Valid[slot/64]|=1UL<<(slot%64);
            Frame.Values[slot]=value;
        }
        internal void Hide(int slot, bool unsupported=false)
        {
            var bits=unsupported ? Frame.Supported : Frame.Valid;
            bits[slot/64]&=~(1UL<<(slot%64));
        }
        internal void Lease(int header=0, ulong owner=0, ulong bridge=Bridge)
        {
            Put(674,header);
            Put(675,owner & uint.MaxValue); Put(676,owner>>32);
            Put(677,bridge & uint.MaxValue); Put(678,bridge>>32);
        }
        internal void Set(int[]? cmds=null, int[]? statuses=null, int form=0, bool roxas=false,
            int[]? equipped=null, int[]? bag=null, int capacity=8, int levels=4095, bool blocked=false)
        {
            cmds ??= [120,23,126,179];
            equipped ??= [1,1,1,1,1,1,1];
            bag ??= [5,99,0,1,34,98,63];
            Put(457,roxas ? 2 : 1);
            Put(662,levels+(30L<<18)+(100L<<26)+((long)form<<35)+(roxas ? 1L<<39 : 0)+(blocked ? 1L<<40 : 0));
            ulong saved=0,active=0,states=0,counts=(ulong)capacity<<28,stock=0;
            for(int i=0;i<4;i++)
            {
                int id=cmds[i], item=Array.IndexOf(Items,id);
                int actual=form==3 && item<0 ? Limits[i] : id;
                int status=statuses?[i] ?? (actual==0 ? 5 : item>=0 && equipped[item]==0 ? 6 : 0);
                saved|=(ulong)id<<(10*i);
                active|=(ulong)actual<<(10*i);
                states|=(ulong)status<<(8*i);
            }
            for(int i=0;i<7;i++)
            {
                counts|=(ulong)equipped[i]<<(4*i);
                stock|=(ulong)bag[i]<<(7*i);
            }
            Put(667,saved); Put(668,active); Put(669,counts); Put(670,stock); Put(671,states);
        }
        internal ShortcutLoadout? Read() => ShortcutLoadout.FromSnapshot(Frame,Now);
        internal ShortcutLoadout Valid() => Read() ?? throw new Exception("Fresh shortcut fixture unexpectedly rejected");
        internal ShortcutRoundSnapshot Round() => ShortcutRoundSnapshot.FromSnapshot(Frame,Now);
    }

    private static bool Rejected(Action action)
    {
        try { action(); return false; }
        catch(ArgumentOutOfRangeException) { return true; }
    }

    public static void Run(Action<bool,string> check)
    {
        check(ShortcutLoadout.Feature=="shortcuts.loadout" && ShortcutLoadout.Edit=="shortcuts.edit" &&
            ShortcutLoadout.Challenge=="shortcuts.challenge" && ShortcutLoadout.Owned=="shortcuts.owned",
            "Shortcut loadout: stable feature keys");
        Readouts(check);
        Candidates(check);
        Integrity(check);
        Rounds(check);
    }

    private static void Readouts(Action<bool,string> check)
    {
        var f=new Fixture();
        var original=f.Valid();
        int[] commands=[0,..Items,..Spells];
        bool active=true;
        for(int form=0;form<7;++form)
        for(int index=0;index<4;++index)
        foreach(int id in commands)
        {
            int[] saved=[0,0,0,0];
            saved[index]=id;
            int k=Array.IndexOf(Spells,id);
            int levels=k<0 ? 0 : (k%3+1)<<(2*(k/3));
            f.Set(saved,form:form,levels:levels);
            var view=f.Valid();
            active &= view.Magic.Form==form && view.CanAssign(id) && view.EditToken==(form==0 ? Edit : 0);
            for(int slot=0;slot<4;++slot)
            {
                int expected=form==3 && !Items.Contains(saved[slot]) ? Limits[slot] : saved[slot];
                active &= view.Active(slot).Command==expected && view.Saved(slot).Command==saved[slot] &&
                    view.Status(slot)==(expected==0 ? 5 : 0) && view.Usable(slot)==(expected!=0);
            }
        }
        check(active,"Shortcut loadout: 728 saved/active combinations over seven Sora forms");
        f.Set([0,179,22,0],form:3);
        var limit=f.Valid();
        check(limit.Tip(true)=="1 Limitklatsche · 2 Amok-Arkana · 3 Elixier · 4 Ragnarök" &&
            limit.Tip(false)=="1 Sonic Rave · 2 Last Arcanum · 3 Elixir · 4 Infinity" &&
            original.Tip(true)=="1 Feuga · 2 Potion · 3 Vigra · 4 Reflega" && original.EditToken==Edit,
            "Shortcut loadout: stable bilingual active summaries, replacement of empty slots");
        bool learned=true;
        for(int ranks=0;ranks<4096;++ranks)
        {
            f.Set([0,0,0,0],levels:ranks);
            var view=f.Valid();
            for(int i=0;i<Spells.Length;++i)
                learned &= view.CanAssign(Spells[i])==(((ranks>>(2*(i/3)))&3)==i%3+1);
            learned &= view.CanAssign(0) && !view.CanAssign(554) && !view.CanAssign(698) && !view.CanAssign(-1) &&
                !view.CanAssign(1024) && !view.CanLock && !view.Pairs.Any();
        }
        check(learned,"Shortcut loadout: only current ranks from each of 4096 learned spell combinations");
        bool items=true;
        for(int item=0;item<7;++item)
        for(int qty=0;qty<=8;++qty)
        {
            var worn=new int[7]; worn[item]=qty;
            var bag=new int[7]; bag[item]=qty==0 ? 99 : 0;
            f.Set([Items[item],0,0,0],equipped:worn,bag:bag,capacity:qty);
            var view=f.Valid();
            items &= view.Capacity==qty && view.Usable(0)==(qty>0) && view.CanLock==(qty>0);
            for(int id=1;id<=7;++id)
                items &= view.Equipped(id)==worn[id-1] && view.Bag(id)==bag[id-1] &&
                    view.CanAssign(Items[id-1])==(worn[id-1]>0);
        }
        check(items,"Shortcut loadout: all item positions and capacities, bag quantity cannot replace equipment");
        bool rejectRange=true;
        foreach(int n in new[] {int.MinValue,-1,4,5,int.MaxValue})
            rejectRange &= Rejected(()=>original.Active(n)) && Rejected(()=>original.Saved(n)) &&
                Rejected(()=>original.Status(n)) && Rejected(()=>original.Usable(n));
        foreach(int n in new[] {int.MinValue,-1,0,8,int.MaxValue})
            rejectRange &= Rejected(()=>original.Equipped(n)) && Rejected(()=>original.Bag(n));
        check(rejectRange,"Shortcut loadout: bad indices never alias a valid slot or item");
    }

    private static void Candidates(Action<bool,string> check)
    {
        var f=new Fixture();
        bool pairs=true;
        for(int word=0;word<2401;++word)
        {
            int[] status=[word%7,word/7%7,word/49%7,word/343];
            f.Set(statuses:status);
            var view=f.Valid();
            var expected=new List<int>();
            for(int i=0;i<4;i++)
            {
                bool ready=status[i]<4;
                pairs &= view.Status(i)==status[i] && view.Usable(i)==ready;
                if(ready) for(int j=i+1;j<4;j++) if(status[j]<4) expected.Add(i*4+j);
            }
            pairs &= view.Pairs.SequenceEqual(expected) && view.CanLock==status.Any(x=>x<4);
        }
        check(pairs,"Shortcut loadout: ordered distinct candidates across 2401 status combinations");
        f.Set([120,120,23,23]);
        var repeated=f.Valid();
        check(repeated.Pairs.SequenceEqual([2,3,6,7]) && repeated.CanLock,
            "Shortcut loadout: equal commands excluded from swap pairs");
        f.Set([23,23,23,23]);
        check(!f.Valid().Pairs.Any() && f.Valid().CanLock,"Shortcut loadout: lock can exist without a swap candidate");
        bool noStock=true;
        for(int item=0;item<7;++item)
        for(int status=0;status<=6;++status)
        {
            f.Set([Items[item],0,0,0],[status,5,5,5],equipped:new int[7]);
            bool present=status==6 || item>=4 && status is 1 or 5;
            var view=f.Read();
            noStock &= present ? view!=null && !view.Usable(0) && !view.CanLock && !view.CanAssign(Items[item]) &&
                !view.Pairs.Any() : view==null;
        }
        check(noStock,"Shortcut loadout: unavailable items cannot become candidates through group submenu status 1");

        f.Set(); f.Hide(671);
        var partial=f.Valid();
        check(partial.Status(0)==null && partial.Status(3)==null && !partial.Usable(1) && !partial.CanLock &&
            !partial.Pairs.Any() && partial.EditToken==0 && partial.Saved(0).Command==120 &&
            Rejected(()=>partial.Status(-1)), "Shortcut loadout: missing list status preserves only safe readouts");

        bool roles=true;
        foreach(int form in new[] {0,10})
        {
            f.Set(form:form,roxas:true);
            roles &= f.Valid() is { EditToken:0, Magic.Roxas:true };
        }
        f.Set(blocked:true);
        roles &= f.Valid().EditToken==0;
        f.Set(); f.Put(458,(int)GameplayBlockers.Menu); f.Put(459,0);
        roles &= f.Valid().EditToken==0;
        f.Put(458,0); f.Put(459,1); f.Lease(0x142);
        roles &= f.Valid().EditToken==0;
        f.Lease(0x200,Viewer);
        roles &= f.Valid().EditToken==0;
        check(roles,"Shortcut loadout: read-only for Roxas, blocked maps, menus and conflicting rounds");
    }

    private static void Integrity(Action<bool,string> check)
    {
        var f=new Fixture();
        bool missing=true;
        foreach(int slot in new[] {2,3,23,456,457,458,459,463,662,663,665,667,668,669,670})
        foreach(bool unsupported in new[] {false,true})
        {
            f=new Fixture(); f.Hide(slot,unsupported);
            missing &= f.Read()==null;
        }
        f=new Fixture(); f.Put(463,unchecked(Now-1000)); missing &= f.Read()!=null;
        f.Put(463,unchecked(Now-1001)); missing &= f.Read()==null;
        check(missing,"Shortcut loadout: reject missing magic or layout fields and stale data at tick wrap");
        bool corrupt=true;
        foreach(var (slot,bits) in new[] {(667,40),(668,40),(669,32),(670,49),(671,32)})
        foreach(double bad in new[] {double.NaN,double.NegativeInfinity,double.PositiveInfinity,-1,0.5,1L<<bits})
        {
            f=new Fixture(); f.Put(slot,bad); corrupt &= f.Read()==null;
        }
        f=new Fixture(); f.Put(669,9L<<28); corrupt &= f.Read()==null;
        f.Set(capacity:6); corrupt &= f.Read()==null;
        f.Set(); f.Put(670,100L<<42); corrupt &= f.Read()==null;
        f.Set(); f.Put(671,7L<<24); corrupt &= f.Read()==null;
        f.Set([0,0,0,0],[5,5,0,5]); corrupt &= f.Read()==null;
        f.Set([120,0,0,0],levels:1); corrupt &= f.Read()==null;
        f.Set([49,0,0,0],levels:0); corrupt &= f.Read()==null;
        f.Set([23,554,0,0]); corrupt &= f.Read()==null;
        f.Set([0,0,683,0],form:3); corrupt &= f.Read()==null;
        f.Set(); f.Put(668,f.Frame.Values[668]+1); corrupt &= f.Read()==null;
        f.Set(form:3); f.Put(668,f.Frame.Values[667]); corrupt &= f.Read()==null;
        check(corrupt,"Shortcut loadout: malformed words, quantities, stale spell levels and inconsistent active commands");
        bool tokens=true;
        f=new Fixture();
        foreach(double bad in new[] {double.NaN,double.PositiveInfinity,-1,0,1.5,1L<<52})
        {
            f.Put(673,bad); tokens &= f.Valid().EditToken==0;
        }
        f.Put(673,1); tokens &= f.Valid().EditToken==1;
        f.Hide(673); tokens &= f.Valid().EditToken==0;
        f.Put(673,Edit); f.Hide(673,true); tokens &= f.Valid().EditToken==0;
        check(tokens,"Shortcut loadout: absent, fractional, non-finite or oversized edit ticket cannot write");
    }

    private static void Rounds(Action<bool,string> check)
    {
        var f=new Fixture();
        bool contracts=true;
        foreach(ulong owner in new[] {0UL, Viewer})
        for(int word=0;word<1024;++word)
        {
            f.Lease(word,owner);
            var view=f.Round();
            int type=word%4, a=word/4%4, b=word/16%4, source=word/256;
            bool live=(source==1 && owner==0 || source==2 && owner!=0) && (word&128)==0 &&
                (type==1 && a<b || type==2 && a==0 && b==0);
            bool off=word==0 && owner==0;
            contracts &= live || off ? view.Available && view.Owner==owner && view.BridgeInstance==Bridge &&
                (int)view.Mode==type && view.Source==source && view.First==a && view.Second==b &&
                view.Effective==((word&64)!=0) && view.Ticket==(off ? Offer : 0) : view==ShortcutRoundSnapshot.Unavailable;
        }
        check(contracts,"Shortcut round: all 2048 header/owner combinations with reserved bits and sorted pairs");
        f.Lease(0x231,Viewer,ulong.MaxValue);
        var menu=f.Frame with {SceneReady=false};
        f.Hide(456); f.Hide(457); f.Hide(458); f.Hide(459); f.Hide(662);
        var still=ShortcutRoundSnapshot.FromSnapshot(menu,Now);
        check(still is {Available:true, Mode:ShortcutMode.Swap, First:0, Second:3, Source:2, Effective:false,
                Owner:Viewer, BridgeInstance:ulong.MaxValue, Ticket:0} && ShortcutLoadout.FromSnapshot(menu,Now)==null,
            "Shortcut round: menu publication retains exact lease identity without a field player");
        f=new Fixture(); f.Lease(0x142);
        bool age=f.Round() is {Available:true, Effective:true, Mode:ShortcutMode.Lock, Owner:0, Source:1};
        f.Put(463,unchecked(Now-1000)); age &= f.Round().Available;
        f.Put(463,unchecked(Now-1001)); age &= !f.Round().Available;
        f.Put(463,Now+1); age &= !f.Round().Available;
        f.Put(463,Now);
        foreach(var bad in new[] {f.Frame with {Connected=false},f.Frame with {Status=0},f.Frame with {ErrorCode=1},
            f.Frame with {ProtocolVersion=BridgeProtocol.Version+1},f.Frame with {Values=new double[674]}})
            age &= !ShortcutRoundSnapshot.FromSnapshot(bad,Now).Available;
        check(age,"Shortcut round: protocol, bridge health and 1000 ms publication age, no future timestamps");
        bool identities=true;
        foreach(int slot in new[] {674,675,676,677,678})
        {
            foreach(bool unsupported in new[] {false,true})
            {
                f=new Fixture(); f.Hide(slot,unsupported);
                identities &= !f.Round().Available;
            }
            foreach(double bad in new[] {-1d,0.5,double.NaN,double.NegativeInfinity,double.PositiveInfinity,1L<<32})
            {
                f=new Fixture(); f.Put(slot,bad); identities &= !f.Round().Available;
            }
        }
        f=new Fixture(); f.Lease(bridge:0); identities &= !f.Round().Available;
        f.Lease(0x202,1UL<<32,1UL<<32); identities &= f.Round() is {Available:true, Owner:1UL<<32, BridgeInstance:1UL<<32};
        f.Lease(0x202,1,1); identities &= f.Round() is {Available:true, Owner:1, BridgeInstance:1};
        check(identities,"Shortcut round: both halves of owner and bridge, zero bridge and damaged identities");
        bool offers=true;
        f=new Fixture();
        foreach(double bad in new[] {-1,0,1.5,double.NaN,double.PositiveInfinity,(double)(1L<<52)})
        {
            f.Put(679,bad); offers &= f.Round() is {Available:true, Ticket:0};
        }
        f.Put(679,Edit); offers &= f.Round().Ticket==Edit;
        f.Hide(679); offers &= f.Round() is {Available:true, Ticket:0};
        f.Put(679,1); offers &= f.Round().Ticket==1;
        f.Hide(679,true); offers &= f.Round() is {Available:true, Ticket:0};
        check(offers,"Shortcut round: optional 52-bit idle offers are independent of lease availability");
    }
}
