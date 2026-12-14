namespace KH2Trainer.Core;

public enum ContactWindowMode { GroupWindow = 1, RepeatInterval = 2, SingleContact = 3 }
public enum ContactReceiver { Player, LockedEnemy }

/// <summary>Fresh session ownership and the birth identity of its recipient, published together.</summary>
public readonly record struct ContactWindowSnapshot(bool Available, int State, ContactWindowMode Mode,
    ContactReceiver Receiver, double RemainingSeconds, ulong Owner, ulong BridgeInstance,
    double GroupFactor, double RepeatPercent, ulong Generation, uint ReadyMask)
{
    public static readonly ContactWindowSnapshot Unavailable = default;
    public bool Active => State == 1;
    public bool Manual => State != 0 && Owner == 0;
    public bool Ready(ContactWindowMode mode, ContactReceiver receiver) => Available &&
        mode is >= ContactWindowMode.GroupWindow and <= ContactWindowMode.SingleContact &&
        receiver is ContactReceiver.Player or ContactReceiver.LockedEnemy &&
        (ReadyMask & (1u << ((int)receiver * 3 + (int)mode - 1))) != 0;
    public static ContactWindowSnapshot FromSnapshot(TrainerSnapshot s, uint now)
    {
        if (s.ProtocolVersion != BridgeProtocol.Version || !GameplayState.HasFreshPublication(s, now) ||
            !Integer(s,824,2,out uint state) || !Integer(s,825,3,out uint mode) || !Integer(s,826,1,out uint receiver) ||
            !Number(s,827,30,out double remaining) || !Integer(s,828,uint.MaxValue,out uint lo) ||
            !Integer(s,829,uint.MaxValue,out uint hi) || !Integer(s,830,uint.MaxValue,out uint bl) ||
            !Integer(s,831,uint.MaxValue,out uint bh) || !Number(s,832,4,out double factor) ||
            !Number(s,833,100,out double repeat) || !Integer(s,838,uint.MaxValue,out uint gl) ||
            !Integer(s,839,uint.MaxValue,out uint gh) || !Integer(s,840,63,out uint ready)) return Unavailable;
        ulong owner=lo|((ulong)hi<<32), bridge=bl|((ulong)bh<<32), generation=gl|((ulong)gh<<32);
        if (bridge==0 || state==0 && (owner!=0 || remaining!=0 || mode!=0 || generation!=0) ||
            state!=0 && (mode==0 || generation==0 || repeat<25)) return Unavailable;
        return new(true,(int)state,(ContactWindowMode)mode,(ContactReceiver)receiver,remaining,owner,bridge,factor,repeat,generation,ready);
    }
    private static bool Integer(TrainerSnapshot s,int slot,uint max,out uint value)
    { value=0;if(!Number(s,slot,max,out double n)||n!=Math.Truncate(n))return false;value=(uint)n;return true; }
    private static bool Number(TrainerSnapshot s,int slot,double max,out double value)
    {
        value=0;if(!s.Supports(slot)||!s.HasValue(slot))return false;
        double n=s.Values[slot];if(!double.IsFinite(n)||n<0||n>max)return false;value=n;return true;
    }
}
