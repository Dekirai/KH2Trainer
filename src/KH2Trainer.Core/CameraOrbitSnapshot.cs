namespace KH2Trainer.Core;

/// <summary>One coherent publication of the camera orbit and its bridge owner.</summary>
public readonly record struct CameraOrbitSnapshot(bool Available, bool Active, double RemainingSeconds,
    ulong Owner, int Source, ulong BridgeInstance)
{
    public static readonly CameraOrbitSnapshot Unavailable = new(false, false, 0, 0, 0, 0);
    public static CameraOrbitSnapshot FromSnapshot(TrainerSnapshot snapshot, uint now)
    {
        if (snapshot.ProtocolVersion != BridgeProtocol.Version || !GameplayState.HasFreshPublication(snapshot, now) ||
            !Integer(snapshot, 525, 1, out uint active) || !Integer(snapshot, 527, uint.MaxValue, out uint lo) ||
            !Integer(snapshot, 528, uint.MaxValue, out uint hi) || !Integer(snapshot, 529, 2, out uint source) ||
            !Integer(snapshot, 536, uint.MaxValue, out uint bl) || !Integer(snapshot, 537, uint.MaxValue, out uint bh) ||
            !snapshot.Supports(526) || !snapshot.HasValue(526)) return Unavailable;
        double remaining = snapshot.Values[526];
        ulong owner = lo | ((ulong)hi << 32), bridge = bl | ((ulong)bh << 32);
        if (bridge == 0 || !double.IsFinite(remaining) || remaining < 0 || remaining > 120) return Unavailable;
        if (active == 0 ? source != 0 || owner != 0 || remaining != 0 :
            source == 0 || (source == 1 ? owner != 0 : owner == 0)) return Unavailable;
        return new(true, active != 0, remaining, owner, (int)source, bridge);
    }
    private static bool Integer(TrainerSnapshot snapshot, int slot, uint max, out uint value)
    {
        value = 0;
        if (!snapshot.Supports(slot) || !snapshot.HasValue(slot)) return false;
        double number = snapshot.Values[slot];
        if (!double.IsFinite(number) || number < 0 || number > max || number != Math.Truncate(number)) return false;
        value = (uint)number; return true;
    }
}

