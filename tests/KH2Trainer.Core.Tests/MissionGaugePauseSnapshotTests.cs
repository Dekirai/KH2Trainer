using KH2Trainer.Core;
internal static class MissionGaugePauseSnapshotTests
{
    private static void Set(TrainerSnapshot s,int slot,double v){s.Values[slot]=v;s.Valid[slot/64]|=1UL<<(slot%64);s.Supported[slot/64]|=1UL<<(slot%64);}
    private static TrainerSnapshot Frame(int state=1)
    {
        var s=new TrainerSnapshot{Connected=true,ProtocolVersion=BridgeProtocol.Version,Status=1,SceneReady=true};
        Set(s,463,1000);for(int i=912;i<=922;i++)Set(s,i,0);Set(s,912,state);Set(s,913,state==0?1:0);Set(s,914,state==1?20.5:0);
        Set(s,915,state==0?0:0xFEDCBA98u);Set(s,916,state==0?0:0x81234567u);Set(s,917,0x89ABCDEFu);Set(s,918,0xFEDCBA98u);
        Set(s,919,state==0?0:0xFEEDCAFEu);Set(s,920,state==0?0:0x87654321u);Set(s,922,state==0?0:3);return s;
    }
    public static void Run(Action<bool,string> check)
    {
        var s=Frame();var result=MissionGaugePauseSnapshot.FromSnapshot(s,1000);
        check(result.Available&&result.Active&&result.Owner==0x81234567FEDCBA98UL&&result.BridgeInstance==0xFEDCBA9889ABCDEFUL&&result.Generation==0x87654321FEEDCAFEUL&&result.GaugeCount==3,"Gauge pause preserves all identity halves and its registered gauges");
        foreach(int slot in new[]{463,912,913,914,915,916,917,918,919,920,921,922})
        {
            var missing=Frame();missing.Valid[slot/64]&=~(1UL<<(slot%64));var unsupported=Frame();unsupported.Supported[slot/64]&=~(1UL<<(slot%64));
            check(!MissionGaugePauseSnapshot.FromSnapshot(missing,1000).Available&&!MissionGaugePauseSnapshot.FromSnapshot(unsupported,1000).Available,"Gauge requires a published supported field "+slot);
            foreach(double bad in new[]{double.NaN,double.PositiveInfinity,-1d,(double)uint.MaxValue+1})
            {var invalid=Frame();Set(invalid,slot,bad);check(!MissionGaugePauseSnapshot.FromSnapshot(invalid,1000).Available,"Gauge malformed field rejected "+slot);}
        }
        foreach(var(slot,value) in new[]{(912,3d),(913,.5),(914,120.01),(915,.5),(921,8d),(922,4d),(922,0d)})
        {var invalid=Frame();Set(invalid,slot,value);check(!MissionGaugePauseSnapshot.FromSnapshot(invalid,1000).Available,"Gauge rejects invalid native state "+slot);}
        foreach(int slot in new[]{914,915,916,919,920,922}){var idle=Frame(0);Set(idle,slot,1);check(!MissionGaugePauseSnapshot.FromSnapshot(idle,1000).Available,"Idle gauge cannot keep lease data "+slot);}
        check(MissionGaugePauseSnapshot.FromSnapshot(Frame(2),1000) is {Available:true,Active:false,State:2},"Cleanup retains ownership without pretending active");
        var manual=Frame();Set(manual,915,0);Set(manual,916,0);Set(manual,914,0);check(MissionGaugePauseSnapshot.FromSnapshot(manual,1000).Manual,"Indefinite manual gauge pause has zero owner and duration");
        check(!MissionGaugePauseSnapshot.FromSnapshot(s,2001).Available&&!MissionGaugePauseSnapshot.FromSnapshot(s,999).Available&&!MissionGaugePauseSnapshot.FromSnapshot(s with{Connected=false},1000).Available&&!MissionGaugePauseSnapshot.FromSnapshot(s with{ProtocolVersion=1},1000).Available,"Gauge stale/future/disconnected/protocol publication refused");
        Set(s,917,0);Set(s,918,0);check(!MissionGaugePauseSnapshot.FromSnapshot(s,1000).Available,"Gauge requires a nonzero bridge identity");
    }
}
