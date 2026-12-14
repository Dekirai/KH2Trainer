namespace KH2Trainer.Core;

public enum AttackProfileKind { Brush = 0, Dice = 1, Card = 2 }

/// <summary>One native attack-table lease from a single fresh publication.</summary>
public readonly record struct AttackProfileSnapshot(bool Available, int State, ulong Owner,
    double RemainingSeconds, double FirstPower, double FollowPower, double IntervalPercent,
    ulong BridgeInstance, bool Ready)
{
    public static readonly AttackProfileSnapshot Unavailable = default;
    public bool Active => State == 1;
    public bool Manual => State != 0 && Owner == 0;
    public static AttackProfileSnapshot FromSnapshot(TrainerSnapshot s, uint now, AttackProfileKind kind)
    {
        if ((uint)kind > 2 || s.ProtocolVersion != BridgeProtocol.Version || !GameplayState.HasFreshPublication(s, now)) return Unavailable;
        int start = 726 + (int)kind * 7;
        if (!Integer(s, start, 2, out uint state) || !Integer(s, start + 1, uint.MaxValue, out uint lo) ||
            !Integer(s, start + 2, uint.MaxValue, out uint hi) || !Integer(s, 747, uint.MaxValue, out uint bl) ||
            !Integer(s, 748, uint.MaxValue, out uint bh) || !Integer(s, 749, 7, out uint ready) ||
            !Number(s, start + 3, 0, 120, out double remaining) ||
            !Integer(s, start + 4, 400, out uint first) || !Integer(s, start + 5, 400, out uint follow) ||
            !Integer(s, start + 6, 400, out uint interval)) return Unavailable;
        ulong owner = lo | ((ulong)hi << 32), bridge = bl | ((ulong)bh << 32);
        if (bridge == 0 || state == 0 && (owner != 0 || remaining != 0) ||
            state != 0 && interval < 25) return Unavailable;
        return new(true, (int)state, owner, remaining, first, follow, interval, bridge, (ready & (1u << (int)kind)) != 0);
    }
    private static bool Integer(TrainerSnapshot s, int slot, uint max, out uint value)
    {
        value = 0;
        if (!Number(s, slot, 0, max, out double n) || n != Math.Truncate(n)) return false;
        value = (uint)n; return true;
    }
    private static bool Number(TrainerSnapshot s, int slot, double min, double max, out double value)
    {
        value = 0;
        if (!s.Supports(slot) || !s.HasValue(slot)) return false;
        double n = s.Values[slot]; if (!double.IsFinite(n) || n < min || n > max) return false;
        value = n; return true;
    }
}
