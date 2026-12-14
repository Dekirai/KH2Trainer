using KH2Trainer.Core;
internal static class MechanicsSnapshotTests
{
    private const uint Tick = 10000;
    private static void Set(TrainerSnapshot s, int slot, double value)
    { s.Values[slot] = value; s.Valid[slot / 64] |= 1UL << (slot % 64); s.Supported[slot / 64] |= 1UL << (slot % 64); }
    internal static TrainerSnapshot Frame(MechanicKind kind)
    {
        var s = new TrainerSnapshot { Connected = true, ProtocolVersion = BridgeProtocol.Version, Status = 1, SceneReady = true };
        Set(s, 463, Tick);
        if (kind <= MechanicKind.Card)
        {
            int b = 726 + (int)kind * 7;
            for (int i = 0; i < 7; ++i) Set(s, b + i, 0);
            Set(s, b, 1); Set(s, b + 1, 0xFEDCBA98u); Set(s, b + 2, 0x81234567u);
            Set(s, b + 3, 12.5); Set(s, b + 4, 25); Set(s, b + 6, 100);
            Set(s, 747, 0x12345678); Set(s, 748, 0x87654321u); Set(s, 749, 7);
        }
        else
        {
            foreach (int n in new[] { 784,785,786,787,788,789,790,791,795,796,797 }) Set(s, n, 1);
            Set(s, 784, (int)kind - 2); Set(s, 787, 12.5);
            Set(s, 788, 0xFEDCBA98u); Set(s, 789, 0x81234567u); Set(s, 790, 0x12345678); Set(s, 791, 0x87654321u);
        }
        return s;
    }
    internal static void Run(Action<bool,string> check)
    {
        foreach (var kind in Enum.GetValues<MechanicKind>())
        {
            var s = Frame(kind); var a = MechanicsSnapshot.FromSnapshot(s, Tick, kind);
            check(a.Available && a.Active && a.Ready && a.Owner == 0x81234567FEDCBA98UL &&
                a.BridgeInstance == 0x8765432112345678UL && a.RemainingSeconds == 12.5, $"{kind}: coherent owner and parameters");
            check(!MechanicsSnapshot.FromSnapshot(s, Tick + 1001, kind).Available &&
                !MechanicsSnapshot.FromSnapshot(s with { Connected = false }, Tick, kind).Available &&
                !MechanicsSnapshot.FromSnapshot(s with { ProtocolVersion = 1 }, Tick, kind).Available, $"{kind}: old/stale/disconnected rejected");
            int start = kind <= MechanicKind.Card ? 726 + 7 * (int)kind : 784;
            int[] required = kind <= MechanicKind.Card ? [463, start,start+1,start+2,start+3,start+4,start+5,start+6,747,748,749] : [463,784,785,786,787,788,789,790,791,795,796,797];
            foreach (int slot in required)
            {
                var invalid = Frame(kind); invalid.Valid[slot / 64] &= ~(1UL << (slot % 64));
                check(!MechanicsSnapshot.FromSnapshot(invalid, Tick, kind).Available, $"{kind}: missing {slot} rejected");
                invalid = Frame(kind); invalid.Supported[slot / 64] &= ~(1UL << (slot % 64));
                check(!MechanicsSnapshot.FromSnapshot(invalid, Tick, kind).Available, $"{kind}: unsupported {slot} rejected");
                foreach (double bad in new[] { double.NaN, double.PositiveInfinity, -1, (double)uint.MaxValue + 1 })
                {
                    invalid = Frame(kind); Set(invalid, slot, bad);
                    check(!MechanicsSnapshot.FromSnapshot(invalid, Tick, kind).Available, $"{kind}: malformed {slot} rejected");
                }
            }
            Set(s, start, 0);
            check(!MechanicsSnapshot.FromSnapshot(s, Tick, kind).Available, $"{kind}: idle cannot retain ownership");
            var manual = Frame(kind); Set(manual, kind <= MechanicKind.Card ? start+1 : 788, 0); Set(manual, kind <= MechanicKind.Card ? start+2 : 789, 0);
            check(MechanicsSnapshot.FromSnapshot(manual, Tick, kind).Manual, $"{kind}: manual identity preserved");
        }
        var pending = Frame(MechanicKind.Brush); Set(pending,726,2);
        var result = MechanicsSnapshot.FromSnapshot(pending,Tick,MechanicKind.Brush);
        check(result.Available && !result.Active && result.State==2 && result.Owner!=0,"Restoring profile retains owner without appearing active");
        foreach (int slot in new[] { 730,731,732 })
        {
            var fraction=Frame(MechanicKind.Brush);Set(fraction,slot,25.5);
            check(!MechanicsSnapshot.FromSnapshot(fraction,Tick,MechanicKind.Brush).Available,"Attack integer parameter cannot be fractional: "+slot);
        }
        check(!MechanicsSnapshot.FromSnapshot(Frame(MechanicKind.Brush),Tick,(MechanicKind)99).Available,"Unknown mechanic kind rejected");
    }
}
