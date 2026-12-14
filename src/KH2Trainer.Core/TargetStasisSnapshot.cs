namespace KH2Trainer.Core;

/// <summary>One fresh publication of the targeted actor's owned update pause.</summary>
public readonly record struct TargetStasisSnapshot(bool Available,int State,bool Ready,double RemainingSeconds,
    ulong Owner,ulong BridgeInstance,ulong Generation,uint AppliedCallbacks,int EndReason,uint ObjectId)
{
    public static readonly TargetStasisSnapshot Unavailable=default;
    public bool Active=>State==2;
    public bool Manual=>State!=0&&Owner==0;
    public static TargetStasisSnapshot FromSnapshot(TrainerSnapshot s,uint now)
    {
        if(s.ProtocolVersion!=BridgeProtocol.Version||!GameplayState.HasFreshPublication(s,now)||
            !Integer(s,942,3,out uint state)||!Integer(s,943,1,out uint ready)||!Number(s,944,30,out double remaining)||
            !Integer(s,945,uint.MaxValue,out uint lo)||!Integer(s,946,uint.MaxValue,out uint hi)||
            !Integer(s,947,uint.MaxValue,out uint bl)||!Integer(s,948,uint.MaxValue,out uint bh)||
            !Integer(s,949,uint.MaxValue,out uint gl)||!Integer(s,950,uint.MaxValue,out uint gh)||
            !Integer(s,951,uint.MaxValue,out uint applied)||!Integer(s,952,10,out uint reason)||
            !Integer(s,953,uint.MaxValue,out uint objectId))return Unavailable;
        ulong owner=lo|((ulong)hi<<32),bridge=bl|((ulong)bh<<32),generation=gl|((ulong)gh<<32);
        if(bridge==0||state==0&&(owner!=0||generation!=0||remaining!=0||applied!=0||objectId!=0)||
            state!=0&&generation==0||state!=2&&remaining!=0||state==2&&applied==0)return Unavailable;
        return new(true,(int)state,ready==1,remaining,owner,bridge,generation,applied,(int)reason,objectId);
    }
    private static bool Integer(TrainerSnapshot s,int slot,uint max,out uint value)
    {value=0;if(!Number(s,slot,max,out double n)||n!=Math.Truncate(n))return false;value=(uint)n;return true;}
    private static bool Number(TrainerSnapshot s,int slot,double max,out double value)
    {value=0;if(!s.Supports(slot)||!s.HasValue(slot))return false;double n=s.Values[slot];if(!double.IsFinite(n)||n<0||n>max)return false;value=n;return true;}
}
