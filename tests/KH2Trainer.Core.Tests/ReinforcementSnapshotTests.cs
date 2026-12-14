using KH2Trainer.Core;

internal static class ReinforcementSnapshotTests
{
    private const uint Now = 123456;
    private static void Set(TrainerSnapshot s, int slot, double value)
    { s.Values[slot] = value; s.Valid[slot / 64] |= 1UL << (slot % 64); s.Supported[slot / 64] |= 1UL << (slot % 64); }
    private static TrainerSnapshot Frame(int state = 2, ulong owner = 0xF123456789ABCDEF, int index = 0)
    {
        var s = new TrainerSnapshot { Connected = true, ProtocolVersion = BridgeProtocol.Version, Status = 1, SceneReady = true };
        Set(s, 463, Now); foreach (int slot in Enumerable.Range(682, 34).Where(n => n != 686)) Set(s, slot, 0);
        Set(s, 714, uint.MaxValue); Set(s, 715, 0xE1234567); Set(s, 683, 1);
        if (state != 0)
        {
            Set(s, 682, 1); Set(s, 684, uint.MaxValue); Set(s, 685, 2);
            Set(s, 687, state == 1 ? 1 : 0); Set(s, 688, state == 3 ? 1 : 0); Set(s, 689, owner == 0 ? 1 : 0);
            Entry(s, index, state, owner, 33);
        }
        return s;
    }
    private static void Entry(TrainerSnapshot s, int index, int state, ulong owner, ulong generation)
    {
        int slot = 690 + index * 8;
        Set(s, slot, state); Set(s, slot + 1, (uint)owner); Set(s, slot + 2, (uint)(owner >> 32));
        Set(s, slot + 3, state == 2 ? 120 : 0); Set(s, slot + 4, 301); Set(s, slot + 5, (uint)generation); Set(s, slot + 6, (uint)(generation >> 32));
    }
    public static void Run(Action<bool, string> check)
    {
        ReinforcementSnapshot Read(TrainerSnapshot s) => ReinforcementSnapshot.FromSnapshot(s, Now);
        foreach (int state in new[] { 0, 1, 2, 3 }) foreach (ulong owner in new[] { 0UL, 0xF123456789ABCDEFUL }) foreach (int index in new[] { 0, 1, 2 })
        {
            var r = Read(Frame(state, owner, index));
            check(r.Available && r.Count == (state == 0 ? 0 : 1) && r.ManualCount == (state != 0 && owner == 0 ? 1 : 0), $"reinforcement coherent state{state}/owner{owner}/entry{index}");
            if (state != 0) check(r.Find(owner)?.Initialized == (state == 2), "reinforcement initialization is distinct from admission and retirement");
        }
        var three = Frame(); Entry(three, 1, 2, 0, 34); Entry(three, 2, 2, 0, 35); Set(three, 682, 3); Set(three, 689, 2); Set(three, 683, 0);
        check(Read(three) is { Available: true, Count: 3, ManualCount: 2 }, "reinforcement allows multiple manual owners but unique generations");
        foreach (int slot in Enumerable.Range(682, 34).Where(n => n != 686))
        {
            var missing = Frame(); missing.Valid[slot / 64] &= ~(1UL << (slot % 64));
            var unsupported = Frame(); unsupported.Supported[slot / 64] &= ~(1UL << (slot % 64));
            check(!Read(missing).Available && !Read(unsupported).Available, $"reinforcement field{slot} must be valid and supported");
            foreach (double value in new[] { double.NaN, double.PositiveInfinity, -1, .5, (double)uint.MaxValue + 1 })
            {
                if (slot == 693 && value == .5) continue;
                var malformed = Frame(); Set(malformed, slot, value); check(!Read(malformed).Available, $"reinforcement malformed field{slot}/{value}");
            }
        }
        foreach (var (slot, value) in new[] { (682, 0d), (683, 2d), (684, 0d), (685, 0d), (687, 1d), (688, 1d), (689, 1d), (690, 4d), (693, 121d), (694, 302d), (695, 0d), (697, 1d) })
        { var s = Frame(); Set(s, slot, value); check(!Read(s).Available, $"reinforcement rejects incoherent field{slot}"); }
        var duplicate = Frame(); Entry(duplicate, 1, 2, 0xF123456789ABCDEF, 34); Set(duplicate, 682, 2);
        check(!Read(duplicate).Available, "reinforcement rejects duplicate Twitch owners");
        duplicate = Frame(); Entry(duplicate, 1, 2, 42, 33); Set(duplicate, 682, 2);
        check(!Read(duplicate).Available, "reinforcement rejects duplicate lease generations");
        foreach (int slot in new[] { 691, 692, 693, 694, 695, 696, 697 })
        { var s = Frame(0); Set(s, slot, 1); check(!Read(s).Available, "reinforcement empty entries must be fully zero"); }
        foreach (int state in new[] { 1, 3 }) { var s = Frame(state); Set(s, 693, 1); check(!Read(s).Available, "pending/retiring reinforcement does not advertise active TTL"); }
        var zeroBridge = Frame(); Set(zeroBridge, 714, 0); Set(zeroBridge, 715, 0);
        check(!Read(zeroBridge).Available && !Read(Frame() with { Connected = false }).Available &&
            !Read(Frame() with { ProtocolVersion = BridgeProtocol.Version - 1 }).Available &&
            !ReinforcementSnapshot.FromSnapshot(Frame(), Now + 1001).Available, "reinforcement requires fresh connected current-protocol bridge identity");
        var wrap = Frame(); Set(wrap, 463, uint.MaxValue - 100);
        check(ReinforcementSnapshot.FromSnapshot(wrap, 25).Available, "reinforcement freshness tolerates uptime wrap");
    }
}
