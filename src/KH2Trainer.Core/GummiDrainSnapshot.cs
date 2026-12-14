namespace KH2Trainer.Core;

/// <summary>Fresh ownership and native input observations from one publication.</summary>
public readonly record struct GummiDrainSnapshot(bool Available,int State,int ReadyMask,double RemainingSeconds,
    ulong Owner,ulong BridgeInstance,int EndReason,uint HeldCallbacks)
{
    public static readonly GummiDrainSnapshot Unavailable=default;
    public bool Absorbing=>State==2&&HeldCallbacks>0;
    public bool Manual=>State!=0&&Owner==0;
    public static GummiDrainSnapshot FromSnapshot(TrainerSnapshot s,uint now)
    {
        if(s.ProtocolVersion!=BridgeProtocol.Version||!GameplayState.HasFreshPublication(s,now)||
            !Integer(s,964,3,out uint ready)||!Integer(s,965,3,out uint state)||!Number(s,966,30,out double remaining)||
            !Integer(s,967,uint.MaxValue,out uint lo)||!Integer(s,968,uint.MaxValue,out uint hi)||
            !Integer(s,969,uint.MaxValue,out uint bl)||!Integer(s,970,uint.MaxValue,out uint bh)||
            !Integer(s,971,8,out uint reason)||!Integer(s,972,uint.MaxValue,out uint held))return Unavailable;
        ulong owner=lo|((ulong)hi<<32),bridge=bl|((ulong)bh<<32);
        if(bridge==0||state==0&&(owner!=0||remaining!=0||held!=0)||state!=2&&remaining!=0||state==2&&held==0)return Unavailable;
        return new(true,(int)state,(int)ready,remaining,owner,bridge,(int)reason,held);
    }
    private static bool Integer(TrainerSnapshot s,int slot,uint max,out uint value)
    {value=0;if(!Number(s,slot,max,out double n)||n!=Math.Truncate(n))return false;value=(uint)n;return true;}
    private static bool Number(TrainerSnapshot s,int slot,double max,out double value)
    {value=0;if(!s.Supports(slot)||!s.HasValue(slot))return false;double n=s.Values[slot];if(!double.IsFinite(n)||n<0||n>max)return false;value=n;return true;}
}
