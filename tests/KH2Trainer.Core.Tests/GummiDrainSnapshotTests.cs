using KH2Trainer.Core;
internal static class GummiDrainSnapshotTests
{
    private static void Set(TrainerSnapshot s,int slot,double v){s.Values[slot]=v;s.Valid[slot/64]|=1UL<<(slot%64);s.Supported[slot/64]|=1UL<<(slot%64);}
    private static TrainerSnapshot Frame(int state=2)
    {
        var s=new TrainerSnapshot{Connected=true,ProtocolVersion=BridgeProtocol.Version,Status=1,SceneReady=false};
        Set(s,463,1000);for(int i=964;i<=972;i++)Set(s,i,0);Set(s,964,3);Set(s,965,state);Set(s,966,state==2?20.5:0);
        Set(s,967,state==0?0:0xFEDCBA98u);Set(s,968,state==0?0:0x81234567u);Set(s,969,0x89ABCDEFu);Set(s,970,0xFEDCBA98u);Set(s,972,state==2?30:0);return s;
    }
    public static void Run(Action<bool,string> check)
    {
        var s=Frame();var r=GummiDrainSnapshot.FromSnapshot(s,1000);
        check(r.Available&&r.Absorbing&&r.Owner==0x81234567FEDCBA98UL&&r.BridgeInstance==0xFEDCBA9889ABCDEFUL&&r.HeldCallbacks==30,"Drain preserves full owner and bridge without field player");
        foreach(int slot in new[]{463,964,965,966,967,968,969,970,971,972})
        {
            var missing=Frame();missing.Valid[slot/64]&=~(1UL<<(slot%64));var unsupported=Frame();unsupported.Supported[slot/64]&=~(1UL<<(slot%64));
            check(!GummiDrainSnapshot.FromSnapshot(missing,1000).Available&&!GummiDrainSnapshot.FromSnapshot(unsupported,1000).Available,"Drain requires published supported slot "+slot);
            foreach(double bad in new[]{double.NaN,double.PositiveInfinity,-1d,(double)uint.MaxValue+1})
            {var invalid=Frame();Set(invalid,slot,bad);check(!GummiDrainSnapshot.FromSnapshot(invalid,1000).Available,"Drain malformed slot refused "+slot);}
        }
        foreach(var(slot,value) in new[]{(964,4d),(965,4d),(966,30.01),(967,.5),(971,9d),(972,0d)})
        {var invalid=Frame();Set(invalid,slot,value);check(!GummiDrainSnapshot.FromSnapshot(invalid,1000).Available,"Drain inconsistent state refused "+slot);}
        foreach(int slot in new[]{966,967,968,972}){var idle=Frame(0);Set(idle,slot,1);check(!GummiDrainSnapshot.FromSnapshot(idle,1000).Available,"Idle Drain cannot retain lease data "+slot);}
        foreach(int state in new[]{0,1,3})check(GummiDrainSnapshot.FromSnapshot(Frame(state),1000) is {Available:true,Absorbing:false},"Non-absorbing Drain state "+state+" is not completed");
        var manual=Frame();Set(manual,967,0);Set(manual,968,0);check(GummiDrainSnapshot.FromSnapshot(manual,1000).Manual,"Manual Drain has zero owner");
        check(!GummiDrainSnapshot.FromSnapshot(s,2001).Available&&!GummiDrainSnapshot.FromSnapshot(s,999).Available&&!GummiDrainSnapshot.FromSnapshot(s with{Connected=false},1000).Available&&!GummiDrainSnapshot.FromSnapshot(s with{ProtocolVersion=1},1000).Available,"Drain refuses stale/future/disconnected/protocol state");
        Set(s,969,0);Set(s,970,0);check(!GummiDrainSnapshot.FromSnapshot(s,1000).Available,"Drain requires bridge identity");
    }
}
