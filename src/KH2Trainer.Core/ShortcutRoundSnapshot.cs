namespace KH2Trainer.Core;

public enum ShortcutMode { Off = 0, Swap = 1, Lock = 2 }

internal static class ShortcutFields
{
    internal static bool Read(TrainerSnapshot frame, int slot, ulong maximum, out ulong value)
    {
        value=0;
        if (!frame.Supports(slot) || !frame.HasValue(slot)) return false;
        double number=frame.Values[slot];
        if (!double.IsInteger(number) || number<0 || number>maximum) return false;
        value=(ulong)number;
        return true;
    }

    internal static long Ticket(TrainerSnapshot frame, int slot) =>
        Read(frame,slot,(1UL<<52)-1,out var value) ? (long)value : 0;
}

/// <summary>Lease identity remains observable in menus even when a player snapshot is unavailable.</summary>
public readonly record struct ShortcutRoundSnapshot(bool Available, ShortcutMode Mode, int First, int Second,
    int Source, ulong Owner, ulong BridgeInstance, bool Effective, long Ticket)
{
    public static readonly ShortcutRoundSnapshot Unavailable = default;

    public static ShortcutRoundSnapshot FromSnapshot(TrainerSnapshot frame, uint now)
    {
        if (frame.ProtocolVersion!=BridgeProtocol.Version || !GameplayState.HasFreshPublication(frame,now) ||
            !ShortcutFields.Read(frame,674,0x37f,out var header) || (header&128)!=0 ||
            !ShortcutFields.Read(frame,675,uint.MaxValue,out var ownerLo) ||
            !ShortcutFields.Read(frame,676,uint.MaxValue,out var ownerHi) ||
            !ShortcutFields.Read(frame,677,uint.MaxValue,out var bridgeLo) ||
            !ShortcutFields.Read(frame,678,uint.MaxValue,out var bridgeHi)) return Unavailable;
        ulong owner=ownerLo|(ownerHi<<32), bridge=bridgeLo|(bridgeHi<<32);
        var mode=(ShortcutMode)(header&3);
        int a=(int)(header>>2)&3, b=(int)(header>>4)&3, source=(int)(header>>8);
        if (bridge==0) return Unavailable;
        if (mode==ShortcutMode.Off)
        {
            if (header!=0 || owner!=0) return Unavailable;
            return new(true,mode,0,0,0,0,bridge,false,ShortcutFields.Ticket(frame,679));
        }
        if (source is not (1 or 2) || (source==1 ? owner!=0 : owner==0) ||
            (mode==ShortcutMode.Swap ? a>=b : mode!=ShortcutMode.Lock || a!=0 || b!=0)) return Unavailable;
        return new(true,mode,a,b,source,owner,bridge,(header&64)!=0,0);
    }
}
