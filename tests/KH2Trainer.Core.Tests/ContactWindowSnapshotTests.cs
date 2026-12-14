using KH2Trainer.Core;
internal static class ContactWindowSnapshotTests
{
    private static void Set(TrainerSnapshot s,int slot,double value)
    {s.Values[slot]=value;s.Valid[slot/64]|=1UL<<(slot%64);s.Supported[slot/64]|=1UL<<(slot%64);}
    private static TrainerSnapshot Frame(int state=1)
    {
        var s=new TrainerSnapshot{Connected=true,ProtocolVersion=BridgeProtocol.Version,Status=1,SceneReady=true};
        Set(s,463,1000);for(int i=824;i<=840;i++)Set(s,i,0);
        Set(s,824,state);Set(s,825,state==0?0:2);Set(s,826,1);Set(s,827,state==0?0:10.5);
        Set(s,828,state==0?0:0xFEDCBA98u);Set(s,829,state==0?0:0x81234567u);
        Set(s,830,0x89ABCDEFu);Set(s,831,0xFEDCBA98u);Set(s,832,1);Set(s,833,25);
        Set(s,838,state==0?0:0xFEEDCAFEu);Set(s,839,state==0?0:0x87654321u);Set(s,840,63);return s;
    }
    public static void Run(Action<bool,string> check)
    {
        var s=Frame();var a=ContactWindowSnapshot.FromSnapshot(s,1000);
        check(a.Available&&a.Active&&a.Owner==0x81234567FEDCBA98UL&&a.Generation==0x87654321FEEDCAFEUL&&a.BridgeInstance==0xFEDCBA9889ABCDEFUL,"Hit windows preserve all three 64-bit identities");
        foreach(var mode in Enum.GetValues<ContactWindowMode>())foreach(var receiver in Enum.GetValues<ContactReceiver>())
        {
            var f=Frame(0);Set(f,840,1<<((int)receiver*3+(int)mode-1));var p=ContactWindowSnapshot.FromSnapshot(f,1000);
            foreach(var m in Enum.GetValues<ContactWindowMode>())foreach(var r in Enum.GetValues<ContactReceiver>())
                check(p.Ready(m,r)==(m==mode&&r==receiver),"Hit-window readiness belongs to the requested mode and recipient");
        }
        foreach(int slot in new[]{463,824,825,826,827,828,829,830,831,832,833,838,839,840})
        {
            var f=Frame();f.Valid[slot/64]&=~(1UL<<(slot%64));check(!ContactWindowSnapshot.FromSnapshot(f,1000).Available,"Missing hit-window publication field "+slot);
            f=Frame();f.Supported[slot/64]&=~(1UL<<(slot%64));check(!ContactWindowSnapshot.FromSnapshot(f,1000).Available,"Unsupported hit-window field "+slot);
            foreach(double bad in new[]{double.NaN,double.PositiveInfinity,-1d,(double)uint.MaxValue+1})
            {f=Frame();Set(f,slot,bad);check(!ContactWindowSnapshot.FromSnapshot(f,1000).Available,"Malformed hit-window field "+slot);}
        }
        check(!ContactWindowSnapshot.FromSnapshot(s,2001).Available&&!ContactWindowSnapshot.FromSnapshot(s,999).Available&&!ContactWindowSnapshot.FromSnapshot(s with{Connected=false},1000).Available,"Hit-window stale/future/disconnected samples are unavailable");
        check(!ContactWindowSnapshot.FromSnapshot(s with{ProtocolVersion=1},1000).Available,"Hit-window protocol mismatch refused");
        var pending=ContactWindowSnapshot.FromSnapshot(Frame(2),1000);check(pending.Available&&!pending.Active&&pending.Owner==a.Owner,"Pending cleanup retains ownership without appearing active");
        Set(s,828,0);Set(s,829,0);check(ContactWindowSnapshot.FromSnapshot(s,1000).Manual,"Manual session uses zero owner with a nonzero actor generation");
        foreach(int slot in new[]{825,828,829,827,838,839}){var f=Frame(0);Set(f,slot,1);check(!ContactWindowSnapshot.FromSnapshot(f,1000).Available,"Idle hit-window publication cannot retain identity "+slot);}
        check(!a.Ready((ContactWindowMode)0,ContactReceiver.Player)&&!a.Ready(ContactWindowMode.GroupWindow,(ContactReceiver)2),"Unknown hit-window modes and receivers rejected");
    }
}
