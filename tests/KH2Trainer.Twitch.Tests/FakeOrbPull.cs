using KH2Trainer.Core;
internal sealed partial class FakeGame
{
    public int OrbPullMoveLimit { get; set; } = 8;
    public int OrbPullTerminalOutcome { get; set; } = 2;
    private void InitializeOrbPull()
    {
        Set("loot.orb_pull_ready", 1); Set("loot.orb_pull_eligible", 16);
        Set("loot.orb_pull_requested", 0); Set("loot.orb_pull_moved", 0); Set("loot.orb_pull_result", 0);
    }
    private void DispatchOrbPull(double[] args)
    {
        if (args.Length != 2 || args[0] is < 1 or > 32 || args[0] != Math.Truncate(args[0]) ||
            args[1] is < 0 or > uint.MaxValue || args[1] != Math.Truncate(args[1]))
            throw new ArgumentException("Orb pull requires a bounded maximum and exact nonce.");
        var before = NativeState(NativeRequestKind.OrbPull);
        if (before.Nonce == (uint)args[1] && before.Serial != 0 && args[1] != 0) return;
        uint serial = unchecked(before.Serial + 1); if (serial == 0) serial = 1;
        if (NativeAcceptWithoutApplying) return;
        Set("loot.orb_pull_requested", args[0]); Set("loot.orb_pull_moved", 0);
        int outcome = !SceneReady || !Gameplay.IsControllable || Get("loot.orb_pull_ready") != 1 || Get("loot.orb_pull_eligible") < 1 ? 6 : 1;
        SetNativeResult(NativeRequestKind.OrbPull, serial, outcome, (uint)args[1]); Set("loot.orb_pull_result", outcome);
        if (outcome == 1 && NativeAutoComplete) CompleteOrbPull();
    }
    public void CompleteOrbPull()
    {
        var current = NativeState(NativeRequestKind.OrbPull); if (current.Outcome != 1) return;
        int count = Math.Max(0, Math.Min(OrbPullMoveLimit, Math.Min((int)(Get("loot.orb_pull_requested") ?? 0), (int)(Get("loot.orb_pull_eligible") ?? 0))));
        Set("loot.orb_pull_moved", count); Set("loot.orb_pull_eligible", (Get("loot.orb_pull_eligible") ?? 0) - count);
        Set("loot.orb_pull_ready", Get("loot.orb_pull_eligible") > 0 ? 1 : 0);
        int outcome = OrbPullTerminalOutcome == 2 && count == 0 ? 6 : OrbPullTerminalOutcome;
        SetNativeResult(NativeRequestKind.OrbPull, current.Serial, outcome, current.Nonce); Set("loot.orb_pull_result", outcome);
    }
}
