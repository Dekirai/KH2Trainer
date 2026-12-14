using KH2Trainer.Core;
using KH2Trainer.Twitch;
internal static class OrbPullRewardTests
{
    private sealed class Harness
    {
        public FakeGame Game { get; } public readonly FakeSink Sink = new(); public readonly TwitchSettings Settings = new(); public EffectEngine Engine { get; }
        public DateTimeOffset Now = new(2026, 11, 2, 22, 0, 0, TimeSpan.Zero);
        public Harness(IReadOnlyList<FeatureDefinition> features)
        {
            Game = new(features); Engine = new(Game, new(features), EffectCatalog.All, k => RewardResolver.Options(EffectCatalog.Find(k)!, Settings),
                () => RewardResolver.Engine(Settings), Sink, _ => { }, _ => Task.CompletedTask, new Random(9));
        }
        public async Task Start(string id = "a") { Engine.Submit(new(id, "loot-orb-pull", "Viewer", "", Now)); await Tick(); }
        public Task Tick(double seconds = .25) { Now = Now.AddSeconds(seconds); return Engine.TickAsync(Now); }
    }
    public static async Task RunAsync(IReadOnlyList<FeatureDefinition> features, Action<bool, string> check)
    {
        const string action = "loot.orb_pull";
        var definition = EffectCatalog.Find("loot-orb-pull")!;
        check(definition.DurationSeconds == 0 && !definition.CanExtend && definition.PromptDe.Contains("nicht garantiert"), "Orb pull describes one bounded movement without promising pickup value");
        var okay = new Harness(features); await okay.Start(); await okay.Tick();
        var wire = okay.Game.Calls(action).Single();
        check(wire.Length == 2 && wire[0] == 8 && wire[1] is > 0 and <= uint.MaxValue, "Orb pull sends at most eight with exact nonzero request nonce");
        check(okay.Sink.IsFulfilled("a") && okay.Game.Get("loot.orb_pull_moved") == 8, "Orb movement receipt completes one redemption");
        check(okay.Game.Commands.All(x => x.Feature == action), "Orb reward dispatches no HP, MP, Drive, Munny or pickup grant action");
        var one = new Harness(features); one.Game.OrbPullMoveLimit = 1; await one.Start(); await one.Tick();
        check(one.Sink.IsFulfilled("a") && one.Game.Get("loot.orb_pull_moved") == 1, "At least one confirmed move satisfies an up-to-eight request");
        foreach (double count in new[] { 0d, -1d, .5d, 257d, double.NaN })
        {
            var h = new Harness(features); h.Game.Set("loot.orb_pull_eligible", count); await h.Start();
            check(h.Game.Count(action) == 0 && !h.Sink.IsFulfilled("a"), "Invalid or empty eligible count waits: " + count);
        }
        var ready = new Harness(features); ready.Game.Set("loot.orb_pull_ready", 0); await ready.Start();
        check(ready.Game.Count(action) == 0, "Orb action waits when native readiness is false");
        var pending = new Harness(features); pending.Game.NativeAutoComplete = false; await pending.Start(); await pending.Tick();
        check(!pending.Sink.IsFulfilled("a"), "Accepted receipt alone is not movement confirmation");
        pending.Game.CompleteOrbPull(); await pending.Tick(); check(pending.Sink.IsFulfilled("a"), "Matching completed movement confirms pending request");
        foreach (int outcome in new[] { 3, 4, 6 })
        {
            var h = new Harness(features); h.Game.OrbPullTerminalOutcome = outcome; h.Game.OrbPullMoveLimit = 2; await h.Start(); await h.Tick();
            check(!h.Sink.IsFulfilled("a") && h.Game.Count(action) == 1 && h.Game.Get("loot.orb_pull_moved") == 2, "Partial movement with terminal failure never charges or repeats: " + outcome);
        }
        var zero = new Harness(features); zero.Game.OrbPullMoveLimit = 0; await zero.Start(); await zero.Tick();
        check(!zero.Sink.IsFulfilled("a") && zero.Game.Count(action) == 1, "No movement does not charge");
        var lost = new Harness(features); lost.Game.NativeLoseNextAck = true; await lost.Start(); await lost.Tick(2);
        check(lost.Game.Count(action) == 1 && !lost.Sink.IsFulfilled("a"), "Lost ACK does not retry or charge even after native movement");
        var queued = new Harness(features); queued.Game.NativeQueueWithoutAck = true; await queued.Start(); queued.Game.CompleteQueuedExpansion(); await queued.Tick(2);
        check(queued.Game.Count(action) == 1 && !queued.Sink.IsFulfilled("a"), "Late queued movement after lost ACK does not create a second dispatch");
        var foreign = new Harness(features); foreign.Game.NativeAutoComplete = false; await foreign.Start(); var own = foreign.Game.NativeRequest(NativeRequestKind.OrbPull);
        foreign.Game.SetNativeResult(NativeRequestKind.OrbPull, own.Serial, 2, own.Nonce == uint.MaxValue ? 1 : own.Nonce + 1); await foreign.Tick();
        check(!foreign.Sink.IsFulfilled("a"), "Another nonce cannot confirm orb movement");
        var bridge = new Harness(features); bridge.Game.NativeAutoComplete = false; await bridge.Start(); bridge.Game.ExpansionBridge++; await bridge.Tick();
        check(!bridge.Sink.IsFulfilled("a") && bridge.Game.Count(action) == 1, "Changed bridge cannot relabel a prior movement receipt");
        var busy = new Harness(features); busy.Game.SetNativeResult(NativeRequestKind.OrbPull, 4, 1, 7); await busy.Start();
        check(busy.Game.Count(action) == 0, "Pending foreign native request blocks another orb dispatch");
        var wrap = new Harness(features); wrap.Game.SetNativeResult(NativeRequestKind.OrbPull, uint.MaxValue, 2, 7); await wrap.Start(); await wrap.Tick();
        check(wrap.Game.NativeRequest(NativeRequestKind.OrbPull).Serial == 1 && wrap.Sink.IsFulfilled("a"), "Orb serial wraps to one and remains nonce-correlated");
        var noScene = new Harness(features); noScene.Game.SceneReady = false; await noScene.Start();
        check(noScene.Game.Count(action) == 0, "Field scene is required for orb movement");
        var stop = new Harness(features); stop.Game.NativeAutoComplete = false; await stop.Start();
        await stop.Engine.StopAllAsync("stop", stop.Now); stop.Game.CompleteOrbPull(); await stop.Tick();
        check(stop.Game.Commands.Count == 1 && !stop.Sink.IsFulfilled("a") && stop.Engine.PendingCleanupCount == 0,
            "StopAll never rolls back native-owned orb positions or grants a late completion");
    }
}
