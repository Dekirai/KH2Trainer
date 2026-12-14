namespace KH2Trainer.Core;

/// <summary>Readiness and current route from one publication of the existing Xemnas flight controller.</summary>
public readonly record struct SidecarRouteSnapshot(bool Available,bool ContextKnown,int ReadyMask,int Section,int Phase,int Cursor,
    double Position,double Begin,double End)
{
    public static readonly SidecarRouteSnapshot Unavailable=default;
    public bool CanMove(int direction)=>Available&&ContextKnown&&Phase==0&&direction is -1 or 1&&(ReadyMask&(direction==1?1:2))!=0;
    public static SidecarRouteSnapshot FromSnapshot(TrainerSnapshot s,uint now)
    {
        if(!NativeRequestSnapshot.FromSnapshot(s,now,NativeRequestKind.SidecarRoute).Available||
            !Integer(s,898,0,3,out int ready))return Unavailable;
        bool any=Enumerable.Range(899,6).Any(i=>s.HasValue(i));
        if(!any)return ready==0?new(true,false,0,0,0,0,0,0,0):Unavailable;
        if(!Integer(s,899,1,5,out int section)||!Integer(s,900,0,2,out int phase)||!Integer(s,901,0,5,out int cursor)||
            !Number(s,902,out double position)||!Number(s,903,out double begin)||!Number(s,904,out double end)||
            begin<0||begin>end||end>100000||position<begin||position>end||
            phase!=0&&ready!=0||(ready&1)!=0&&cursor>4||(ready&2)!=0&&cursor<1)return Unavailable;
        return new(true,true,ready,section,phase,cursor,position,begin,end);
    }
    private static bool Integer(TrainerSnapshot s,int slot,int min,int max,out int value)
    {value=0;if(!Number(s,slot,out double n)||n<min||n>max||n!=Math.Truncate(n))return false;value=(int)n;return true;}
    private static bool Number(TrainerSnapshot s,int slot,out double value)
    {value=0;if(!s.Supports(slot)||!s.HasValue(slot)||!double.IsFinite(s.Values[slot]))return false;value=s.Values[slot];return true;}
}
