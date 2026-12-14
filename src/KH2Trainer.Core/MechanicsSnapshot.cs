namespace KH2Trainer.Core;

public enum MechanicKind { Brush, Dice, Card, HitMovement, ContactEcho, Combined }

/// <summary>Coherent ownership for one bounded native mechanic. State2 means cleanup is pending.</summary>
public readonly record struct MechanicsSnapshot(bool Available, int State, int Mode, ulong Owner,
    double RemainingSeconds, ulong BridgeInstance, bool Ready, double First, double Second, double Third)
{
    public static readonly MechanicsSnapshot Unavailable = default;
    public bool Active => State == 1;
    public bool Manual => State != 0 && Owner == 0;
    public static MechanicsSnapshot FromSnapshot(TrainerSnapshot s, uint now, MechanicKind kind)
    {
        if ((uint)kind > 5) return Unavailable;
        if (kind <= MechanicKind.Card)
        {
            var a = AttackProfileSnapshot.FromSnapshot(s, now, (AttackProfileKind)kind);
            return a.Available ? new(true, a.State, a.State == 0 ? 0 : 1, a.Owner, a.RemainingSeconds,
                a.BridgeInstance, a.Ready, a.FirstPower, a.FollowPower, a.IntervalPercent) : Unavailable;
        }
        if (s.ProtocolVersion != BridgeProtocol.Version || !GameplayState.HasFreshPublication(s, now) ||
            !Integer(s, 784, 3, out uint mode) || !Integer(s, 785, 1, out uint movement) ||
            !Integer(s, 786, 1, out uint contact) || !Number(s, 787, 30, out double remaining) ||
            !Integer(s, 788, uint.MaxValue, out uint lo) || !Integer(s, 789, uint.MaxValue, out uint hi) ||
            !Integer(s, 790, uint.MaxValue, out uint bl) || !Integer(s, 791, uint.MaxValue, out uint bh) ||
            !Number(s, 795, 3, out double first) || !Number(s, 796, 3, out double second) ||
            !Number(s, 797, 3, out double third)) return Unavailable;
        ulong owner = lo | ((ulong)hi << 32), bridge = bl | ((ulong)bh << 32);
        if (bridge == 0 || mode == 0 && (owner != 0 || remaining != 0)) return Unavailable;
        bool ready = kind switch { MechanicKind.HitMovement => movement == 1, MechanicKind.ContactEcho => contact == 1, _ => movement == 1 && contact == 1 };
        return new(true, mode == 0 ? 0 : 1, (int)mode, owner, remaining, bridge, ready, first, second, third);
    }
    private static bool Integer(TrainerSnapshot s, int slot, uint max, out uint value)
    { value = 0; if (!Number(s, slot, max, out double n) || n != Math.Truncate(n)) return false; value = (uint)n; return true; }
    private static bool Number(TrainerSnapshot s, int slot, double max, out double value)
    {
        value = 0; if (!s.Supports(slot) || !s.HasValue(slot)) return false;
        double n = s.Values[slot]; if (!double.IsFinite(n) || n < 0 || n > max) return false;
        value = n; return true;
    }
}
