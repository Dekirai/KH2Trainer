namespace KH2Trainer.Core;

public readonly record struct ReinforcementEntry(int State, ulong Owner, double RemainingSeconds, int ObjectId, ulong Generation)
{
    public bool Present => State != 0;
    public bool Initialized => State == 2;
}

/// <summary>All three native reinforcement leases from one fresh publication.</summary>
public sealed record ReinforcementSnapshot(bool Available, ulong BridgeInstance, bool Ready, uint Serial, int Outcome,
    IReadOnlyList<ReinforcementEntry> Entries)
{
    public static readonly ReinforcementSnapshot Unavailable = new(false, 0, false, 0, 0, []);
    public int Count => Entries.Count(e => e.Present);
    public int ManualCount => Entries.Count(e => e.Present && e.Owner == 0);
    public ReinforcementEntry? Find(ulong owner) => Entries.Where(e => e.Present && e.Owner == owner).Select(e => (ReinforcementEntry?)e).FirstOrDefault();
    public static ReinforcementSnapshot FromSnapshot(TrainerSnapshot s, uint now)
    {
        if (s.ProtocolVersion != BridgeProtocol.Version || !GameplayState.HasFreshPublication(s, now) ||
            !Integer(s, 682, 3, out uint count) || !Integer(s, 683, 1, out uint ready) ||
            !Integer(s, 684, uint.MaxValue, out uint serial) || !Integer(s, 685, 6, out uint outcome) ||
            !Integer(s, 687, 3, out uint initializing) || !Integer(s, 688, 3, out uint retiring) ||
            !Integer(s, 689, 3, out uint manual) || !Token(s, 714, out ulong bridge) || bridge == 0 ||
            (serial == 0) != (outcome == 0)) return Unavailable;
        var entries = new ReinforcementEntry[3]; var owners = new HashSet<ulong>(); var generations = new HashSet<ulong>();
        for (int i = 0; i < 3; ++i)
        {
            int slot = 690 + i * 8;
            if (!Integer(s, slot, 3, out uint state) || !Token(s, slot + 1, out ulong owner) ||
                !Integer(s, slot + 4, 303, out uint objectId) || !Token(s, slot + 5, out ulong generation) ||
                !Integer(s, slot + 7, 0, out _) || !s.Supports(slot + 3) || !s.HasValue(slot + 3)) return Unavailable;
            double remaining = s.Values[slot + 3];
            if (!double.IsFinite(remaining) || remaining < 0 || remaining > 120 || (state != 2 && remaining != 0)) return Unavailable;
            if (state == 0 ? owner != 0 || objectId != 0 || generation != 0 :
                objectId is not (301 or 303) || generation == 0 || !generations.Add(generation) || (owner != 0 && !owners.Add(owner))) return Unavailable;
            entries[i] = new((int)state, owner, remaining, (int)objectId, generation);
        }
        if (entries.Count(e => e.Present) != count || entries.Count(e => e.State == 1) != initializing ||
            entries.Count(e => e.State == 3) != retiring || entries.Count(e => e.Present && e.Owner == 0) != manual ||
            (count == 3 && ready != 0) || (count > 0 && serial == 0)) return Unavailable;
        return new(true, bridge, ready != 0, serial, (int)outcome, Array.AsReadOnly(entries));
    }
    private static bool Token(TrainerSnapshot s, int slot, out ulong value)
    {
        value = 0; if (!Integer(s, slot, uint.MaxValue, out uint lo) || !Integer(s, slot + 1, uint.MaxValue, out uint hi)) return false;
        value = lo | ((ulong)hi << 32); return true;
    }
    private static bool Integer(TrainerSnapshot s, int slot, uint max, out uint value)
    {
        value = 0; if (!s.Supports(slot) || !s.HasValue(slot)) return false; double n = s.Values[slot];
        if (!double.IsFinite(n) || n < 0 || n > max || n != Math.Truncate(n)) return false; value = (uint)n; return true;
    }
}
