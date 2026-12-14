using KH2Trainer.Core;
internal static class StasisAndLaserSnapshotTests
{
    private static void Set(TrainerSnapshot s,int slot,double v){s.Values[slot]=v;s.Valid[slot/64]|=1UL<<(slot%64);s.Supported[slot/64]|=1UL<<(slot%64);}
    private static TrainerSnapshot Frame(int state=2)
    {
        var s=new TrainerSnapshot{Connected=true,ProtocolVersion=BridgeProtocol.Version,Status=1,SceneReady=true};
        Set(s,463,1000);for(int i=942;i<=953;i++)Set(s,i,0);for(int i=984;i<=1006;i++)Set(s,i,0);
        Set(s,942,state);Set(s,943,state==0?1:0);Set(s,944,state==2?10:0);
        Set(s,945,state==0?0:0xFEDCBA98u);Set(s,946,state==0?0:0x81234567u);Set(s,947,0x89ABCDEFu);Set(s,948,0xFEDCBA98u);
        Set(s,949,state==0?0:0xFEEDCAFEu);Set(s,950,state==0?0:0x87654321u);Set(s,951,state==2?2:0);Set(s,953,state==0?0:2079);
        foreach(int b in new[]{984,995})
        {
            Set(s,b,state);Set(s,b+1,state==0?1:0);Set(s,b+2,state==2?15.5:0);
            Set(s,b+3,state==0?0:0xFEDCBA98u);Set(s,b+4,state==0?0:0x81234567u);
            Set(s,b+5,state==0?0:0xFEEDCAFEu);Set(s,b+6,state==0?0:0x87654321u);Set(s,b+8,state==0?0:b==984?200:10);
        }
        Set(s,1004,0x89ABCDEFu);Set(s,1005,0xFEDCBA98u);Set(s,1006,4);return s;
    }
    public static void Run(Action<bool,string> check)
    {
        var s=Frame();var stasis=TargetStasisSnapshot.FromSnapshot(s,1000);
        check(stasis is{Available:true,Active:true,AppliedCallbacks:2,ObjectId:2079}&&stasis.Owner==0x81234567FEDCBA98UL&&stasis.BridgeInstance==0xFEDCBA9889ABCDEFUL&&stasis.Generation==0x87654321FEEDCAFEUL,"Stasis preserves full identity and confirms actual applied updates");
        foreach(int slot in Enumerable.Range(942,12).Prepend(463))
        {
            var missing=Frame();missing.Valid[slot/64]&=~(1UL<<(slot%64));var unsupported=Frame();unsupported.Supported[slot/64]&=~(1UL<<(slot%64));
            check(!TargetStasisSnapshot.FromSnapshot(missing,1000).Available&&!TargetStasisSnapshot.FromSnapshot(unsupported,1000).Available,"Stasis requires fresh supported field "+slot);
            foreach(double bad in new[]{double.NaN,double.PositiveInfinity,-1d,(double)uint.MaxValue+1})
            {var invalid=Frame();Set(invalid,slot,bad);check(!TargetStasisSnapshot.FromSnapshot(invalid,1000).Available,"Stasis malformed field rejected "+slot);}
        }
        foreach(var(slot,value) in new[]{(942,4d),(943,.5),(944,30.1),(945,.5),(951,0d),(952,11d),(953,.5)})
        {var invalid=Frame();Set(invalid,slot,value);check(!TargetStasisSnapshot.FromSnapshot(invalid,1000).Available,"Stasis rejects invalid native state "+slot);}
        foreach(int state in new[]{0,1,3})
        {
            check(TargetStasisSnapshot.FromSnapshot(Frame(state),1000) is{Available:true,Active:false},"Stasis pending/idle/cleanup never claims applied effect "+state);
            var wrong=Frame(state);Set(wrong,944,1);check(!TargetStasisSnapshot.FromSnapshot(wrong,1000).Available,"Stasis has no running countdown before confirmation "+state);
        }
        foreach(int slot in new[]{945,946,949,950,951,953}){var invalid=Frame(0);Set(invalid,slot,1);check(!TargetStasisSnapshot.FromSnapshot(invalid,1000).Available,"Stasis idle cannot retain lease data "+slot);}
        foreach(var kind in new[]{LaserBarrageKind.Pace,LaserBarrageKind.Damage})
        {
            int b=kind==LaserBarrageKind.Pace?984:995;var result=LaserBarrageSnapshot.FromSnapshot(s,1000,kind);
            check(result.Available&&result.Active&&result.Owner==stasis.Owner&&result.BridgeInstance==stasis.BridgeInstance&&result.Generation==stasis.Generation&&result.Phase==4,"Laser exact coherent ownership "+kind);
            foreach(int slot in Enumerable.Range(b,9).Concat(new[]{463,1004,1005,1006}))
            {
                var missing=Frame();missing.Valid[slot/64]&=~(1UL<<(slot%64));var unsupported=Frame();unsupported.Supported[slot/64]&=~(1UL<<(slot%64));
                check(!LaserBarrageSnapshot.FromSnapshot(missing,1000,kind).Available&&!LaserBarrageSnapshot.FromSnapshot(unsupported,1000,kind).Available,"Laser requires supported field "+kind+slot);
                foreach(double bad in new[]{double.NaN,double.PositiveInfinity,-1d,(double)uint.MaxValue+1})
                {var invalid=Frame();Set(invalid,slot,bad);check(!LaserBarrageSnapshot.FromSnapshot(invalid,1000,kind).Available,"Laser rejects malformed field "+kind+slot);}
            }
            foreach(var(slot,value) in new[]{(b,4d),(b+1,.5),(b+2,120.01),(b+3,.5),(b+7,9d),(b+8,kind==LaserBarrageKind.Pace?100d:25d),(b+8,10.5),(1006,8d)})
            {var invalid=Frame();Set(invalid,slot,value);check(!LaserBarrageSnapshot.FromSnapshot(invalid,1000,kind).Available,"Laser rejects invalid native state "+kind+slot);}
            foreach(int state in new[]{0,1,3}){check(LaserBarrageSnapshot.FromSnapshot(Frame(state),1000,kind) is{Available:true,Active:false},"Laser recognizes pending/cleanup "+kind+state);var invalid=Frame(state);Set(invalid,b+2,1);check(!LaserBarrageSnapshot.FromSnapshot(invalid,1000,kind).Available,"Laser no unconfirmed countdown "+kind+state);}
            foreach(int offset in new[]{2,3,4,5,6,8}){var invalid=Frame(0);Set(invalid,b+offset,1);check(!LaserBarrageSnapshot.FromSnapshot(invalid,1000,kind).Available,"Laser idle cannot retain lease data "+kind+offset);}
            var manual=Frame();Set(manual,b+3,0);Set(manual,b+4,0);Set(manual,b+2,0);check(LaserBarrageSnapshot.FromSnapshot(manual,1000,kind).Manual,"Laser indefinite manual session "+kind);
            check(!LaserBarrageSnapshot.FromSnapshot(s,2001,kind).Available&&!LaserBarrageSnapshot.FromSnapshot(s,999,kind).Available&&!LaserBarrageSnapshot.FromSnapshot(s with{Connected=false},1000,kind).Available&&!LaserBarrageSnapshot.FromSnapshot(s with{ProtocolVersion=1},1000,kind).Available,"Laser freshness and protocol gates "+kind);
        }
        check(!TargetStasisSnapshot.FromSnapshot(s,2001).Available&&!TargetStasisSnapshot.FromSnapshot(s,999).Available&&!TargetStasisSnapshot.FromSnapshot(s with{Connected=false},1000).Available&&!TargetStasisSnapshot.FromSnapshot(s with{ProtocolVersion=1},1000).Available,"Stasis freshness and protocol gates");
        check(!LaserBarrageSnapshot.FromSnapshot(s,1000,(LaserBarrageKind)99).Available,"Unknown laser family refused");
    }
}
