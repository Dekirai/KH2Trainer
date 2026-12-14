namespace KH2Trainer.Core;

public enum LaserBarrageKind { Pace=1,Damage=2 }

/// <summary>Coherent ownership of one existing-controller laser modifier.</summary>
public readonly record struct LaserBarrageSnapshot(bool Available,LaserBarrageKind Kind,int State,bool Ready,
    double RemainingSeconds,ulong Owner,ulong BridgeInstance,ulong Generation,int EndReason,double Value,int Phase)
{
    public static readonly LaserBarrageSnapshot Unavailable=default;
    public bool Active=>State==2;
    public bool Manual=>State!=0&&Owner==0;
    public static LaserBarrageSnapshot FromSnapshot(TrainerSnapshot s,uint now,LaserBarrageKind kind)
    {
        int b=kind==LaserBarrageKind.Pace?984:kind==LaserBarrageKind.Damage?995:-1;
        if(b<0||s.ProtocolVersion!=BridgeProtocol.Version||!GameplayState.HasFreshPublication(s,now)||
            !Integer(s,b,3,out uint state)||!Integer(s,b+1,1,out uint ready)||!Number(s,b+2,120,out double remaining)||
            !Integer(s,b+3,uint.MaxValue,out uint lo)||!Integer(s,b+4,uint.MaxValue,out uint hi)||
            !Integer(s,b+5,uint.MaxValue,out uint gl)||!Integer(s,b+6,uint.MaxValue,out uint gh)||
            !Integer(s,b+7,8,out uint reason)||!Number(s,b+8,kind==LaserBarrageKind.Pace?400:100,out double value)||
            !Integer(s,1004,uint.MaxValue,out uint bl)||!Integer(s,1005,uint.MaxValue,out uint bh)||
            !Integer(s,1006,7,out uint phase))return Unavailable;
        ulong owner=lo|((ulong)hi<<32),bridge=bl|((ulong)bh<<32),generation=gl|((ulong)gh<<32);
        if(bridge==0||state==0&&(owner!=0||generation!=0||remaining!=0||value!=0)||
            state!=0&&(generation==0||value!=Math.Truncate(value)||(kind==LaserBarrageKind.Pace?value<101:value==25))||
            state!=2&&remaining!=0)return Unavailable;
        return new(true,kind,(int)state,ready==1,remaining,owner,bridge,generation,(int)reason,value,(int)phase);
    }
    private static bool Integer(TrainerSnapshot s,int slot,uint max,out uint value)
    {value=0;if(!Number(s,slot,max,out double n)||n!=Math.Truncate(n))return false;value=(uint)n;return true;}
    private static bool Number(TrainerSnapshot s,int slot,double max,out double value)
    {value=0;if(!s.Supports(slot)||!s.HasValue(slot))return false;double n=s.Values[slot];if(!double.IsFinite(n)||n<0||n>max)return false;value=n;return true;}
}
