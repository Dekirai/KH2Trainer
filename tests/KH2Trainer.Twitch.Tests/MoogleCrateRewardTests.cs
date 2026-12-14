using KH2Trainer.Core;
using KH2Trainer.Twitch;

internal static class MoogleCrateRewardTests
{
    private const string Key = "moogle-equipment-crate", Action = "inventory.moogle_crate", Mask = "inventory.moogle_crate_mask";

    public static async Task RunAsync(IReadOnlyList<FeatureDefinition> features, Action<bool, string> check)
    {
        var reward = EffectCatalog.Find(Key)!;
        var settings = new TwitchSettings();
        var initial = DateTimeOffset.UnixEpoch;
        (FakeGame game, FakeSink sink, EffectEngine engine) Create(double mask)
        {
            var game = new FakeGame(features);
            game.Set(Mask, mask);
            var sink = new FakeSink();
            var engine = new EffectEngine(game, new(features), EffectCatalog.All, k => RewardResolver.Options(EffectCatalog.Find(k)!, settings),
                () => RewardResolver.Engine(settings), sink, _ => { }, _ => Task.CompletedTask, new Random(2));
            engine.Submit(new("box", Key, "Viewer", "", initial));
            return (game, sink, engine);
        }

        check(reward is { IsTimed: false, ChangesSaveData: true, AllowedRoles: EffectPlayerRoles.Sora }, "equipment crate is a one-shot bag grant for Sora");
        for (int mask = 1; mask <= 15; ++mask)
        {
            var h = Create(mask);
            await h.engine.TickAsync(initial.AddSeconds(1));
            await h.engine.TickAsync(initial.AddSeconds(10));
            check(h.sink.IsFulfilled("box") && h.game.Count(Action) == 1 && h.game.Calls(Action).Single().SequenceEqual(new double[]{0}),
                "every nonempty bag mask issues one game-thread random choice");
        }
        var full = Create(0);
        await full.engine.TickAsync(initial.AddSeconds(1));
        check(full.sink.IsRefunded("box") && full.game.Count(Action) == 0, "all full stacks refund without dispatch");
        foreach (double mask in new[] {-1d, 16d, 2.5d, double.NaN, double.PositiveInfinity})
        {
            var h = Create(mask);
            await h.engine.TickAsync(initial.AddSeconds(1));
            check(h.game.Count(Action) == 0 && !h.sink.IsFulfilled("box"), "invalid stock publications do not dispatch");
        }
        var refused = Create(1);
        refused.game.Reject = (id, _) => id == Action;
        await refused.engine.TickAsync(initial.AddSeconds(1));
        await refused.engine.TickAsync(initial.AddSeconds(8));
        check(refused.sink.IsRefunded("box") && refused.game.Count(Action) == 1, "refused equipment grant is never retried");
        var uncertain = Create(15);
        uncertain.game.AfterExecute = (id, _) => { if (id == Action) throw new TimeoutException("Lost acknowledgement"); };
        await uncertain.engine.TickAsync(initial.AddSeconds(1));
        await uncertain.engine.TickAsync(initial.AddSeconds(10));
        check(uncertain.sink.IsRefunded("box") && uncertain.game.Count(Action) == 1, "an ambiguous successful grant never triggers a second item");
    }
}
