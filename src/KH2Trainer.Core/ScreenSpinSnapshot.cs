namespace KH2Trainer.Core;

/// <summary>Owned screen draw effect, including proof that a native draw returned.</summary>
public readonly record struct ScreenSpinSnapshot(bool Available,bool Active,double RemainingSeconds,
    ulong Owner,int Source,ulong BridgeInstance,bool Ready,uint DrawCount)
{
    public static readonly ScreenSpinSnapshot Unavailable=new(false,false,0,0,0,0,false,0);
    public static ScreenSpinSnapshot FromSnapshot(TrainerSnapshot s,uint now)
    {
        if(s.ProtocolVersion!=BridgeProtocol.Version || !GameplayState.HasFreshPublication(s,now) ||
            !Integer(s,652,1,out uint active) || !Integer(s,654,uint.MaxValue,out uint lo) ||
            !Integer(s,655,uint.MaxValue,out uint hi) || !Integer(s,656,2,out uint source) ||
            !Integer(s,658,1,out uint ready) || !Integer(s,659,uint.MaxValue,out uint draws) ||
            !Integer(s,660,uint.MaxValue,out uint bl) || !Integer(s,661,uint.MaxValue,out uint bh) ||
            !s.Supports(653) || !s.HasValue(653))return Unavailable;
        double remaining=s.Values[653];ulong owner=lo|((ulong)hi<<32),bridge=bl|((ulong)bh<<32);
        if(bridge==0 || !double.IsFinite(remaining) || remaining<0 || remaining>30)return Unavailable;
        if(active==0 ? source!=0 || owner!=0 || remaining!=0 : source==0 || (source==1 ? owner!=0 : owner==0))return Unavailable;
        return new(true,active!=0,remaining,owner,(int)source,bridge,ready!=0,draws);
    }
    private static bool Integer(TrainerSnapshot s,int slot,uint max,out uint result)
    {
        result=0;if(!s.Supports(slot)||!s.HasValue(slot))return false;double n=s.Values[slot];
        if(!double.IsFinite(n)||n<0||n>max||n!=Math.Truncate(n))return false;result=(uint)n;return true;
    }
}
