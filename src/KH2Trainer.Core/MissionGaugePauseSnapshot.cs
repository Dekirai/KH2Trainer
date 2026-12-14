namespace KH2Trainer.Core;

/// <summary>One coherent, fresh ownership publication for normal mission-gauge updates.</summary>
public readonly record struct MissionGaugePauseSnapshot(bool Available,int State,bool Ready,double RemainingSeconds,
    ulong Owner,ulong BridgeInstance,ulong Generation,int EndReason,int GaugeCount)
{
    public static readonly MissionGaugePauseSnapshot Unavailable=default;
    public bool Active=>State==1;
    public bool Manual=>State!=0&&Owner==0;
    public static MissionGaugePauseSnapshot FromSnapshot(TrainerSnapshot s,uint now)
    {
        if(s.ProtocolVersion!=BridgeProtocol.Version||!GameplayState.HasFreshPublication(s,now)||
            !Integer(s,912,2,out uint state)||!Integer(s,913,1,out uint ready)||!Number(s,914,120,out double remaining)||
            !Integer(s,915,uint.MaxValue,out uint lo)||!Integer(s,916,uint.MaxValue,out uint hi)||
            !Integer(s,917,uint.MaxValue,out uint bl)||!Integer(s,918,uint.MaxValue,out uint bh)||
            !Integer(s,919,uint.MaxValue,out uint gl)||!Integer(s,920,uint.MaxValue,out uint gh)||
            !Integer(s,921,7,out uint reason)||!Integer(s,922,3,out uint count))return Unavailable;
        ulong owner=lo|((ulong)hi<<32),bridge=bl|((ulong)bh<<32),generation=gl|((ulong)gh<<32);
        if(bridge==0||state==0&&(owner!=0||generation!=0||remaining!=0||count!=0)||
            state!=0&&generation==0||state==1&&count==0||state==2&&remaining!=0)return Unavailable;
        return new(true,(int)state,ready==1,remaining,owner,bridge,generation,(int)reason,(int)count);
    }
    private static bool Integer(TrainerSnapshot s,int slot,uint max,out uint value)
    {value=0;if(!Number(s,slot,max,out double n)||n!=Math.Truncate(n))return false;value=(uint)n;return true;}
    private static bool Number(TrainerSnapshot s,int slot,double max,out double value)
    {value=0;if(!s.Supports(slot)||!s.HasValue(slot))return false;double n=s.Values[slot];if(!double.IsFinite(n)||n<0||n>max)return false;value=n;return true;}
}
