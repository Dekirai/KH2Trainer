using KH2Trainer.Core;
using KH2Trainer.Twitch;

internal static class ReinforcementRewardTests
{
    private const string Key = "enemy-reinforcements", Start = "combat.reinforcements", Stop = "combat.reinforcements_stop";
    private sealed class Harness
    {
        public readonly FakeGame Game; public readonly FakeSink Sink = new(); public readonly TwitchSettings Settings = new();
        public readonly EffectEngine Engine; public DateTimeOffset Now = new(2026, 11, 2, 20, 0, 0, TimeSpan.Zero);
        public Harness(IReadOnlyList<FeatureDefinition> features)
        {
            Game = new(features); Settings.For(Key).DurationSeconds = 4;
            Engine = new(Game, new(features), EffectCatalog.All, key => RewardResolver.Options(EffectCatalog.Find(key)!, Settings),
                () => RewardResolver.Engine(Settings), Sink, _ => { }, _ => Task.CompletedTask);
        }
        public void Redeem(string id = "a") => Engine.Submit(new(id, Key, "Viewer", "", Now));
        public Task Tick(double seconds = .25) { Now = Now.AddSeconds(seconds); return Engine.TickAsync(Now); }
        public async Task StartAsync() { Redeem(); await Tick(); }
    }
    public static async Task RunAsync(IReadOnlyList<FeatureDefinition> features, Action<bool, string> check)
    {
        var d = EffectCatalog.Find(Key)!;
        check(d.IsTimed && !d.CanExtend && d.MaxDurationSeconds == 120 && d.Group == Key && d.ChangesSaveData &&
            d.Prompt.Contains("EXP") && d.PromptDe.Contains("EXP"),
            "reinforcements: bounded reward never extends and discloses possible native EXP and drops");
        {
            var h = new Harness(features); h.Game.AddManualReinforcement(); h.Game.AddManualReinforcement(); await h.StartAsync();
            var args = h.Game.Calls(Start).Single(); var owned = h.Game.ReinforcementEntries.Single(e => e.Owner != 0);
            check(h.Sink.IsFulfilled("a") && h.Engine.ActiveEffects.Count == 1 && args.Length == 5 && args[0] == 4 &&
                owned.Owner == ((uint)args[1] | ((ulong)(uint)args[2] << 32)) && h.Game.ExpansionBridge == ((uint)args[3] | ((ulong)(uint)args[4] << 32)),
                "reinforcements: charges only its initialized owner and passes exact five-argument native contract");
            await h.Engine.StopAllAsync("stop", h.Now);
            check(h.Game.ReinforcementEntries.Count == 2 && h.Game.ReinforcementEntries.All(e => e.Owner == 0) && h.Engine.PendingCleanupCount == 0,
                "reinforcements: StopAll releases only Twitch owner and preserves both manual leases");
        }
        foreach (string unavailable in new[] { "full", "native", "snapshot", "unsupported", "control" })
        {
            var h = new Harness(features);
            if (unavailable == "full") for (int i = 0; i < 3; ++i) h.Game.AddManualReinforcement();
            if (unavailable == "native") h.Game.ReinforcementReady = false;
            if (unavailable == "snapshot") h.Game.ReinforcementSnapshotAvailable = false;
            if (unavailable == "unsupported") h.Game.Unsupported.Add(714);
            if (unavailable == "control") h.Game.Gameplay = new(true, PlayerRole.Sora, GameplayBlockers.Loading);
            await h.StartAsync();
            check(h.Game.Count(Start) == 0 && !h.Sink.IsFulfilled("a"), "reinforcements: admission waits without writes for " + unavailable);
        }
        foreach (string unproven in new[] { "accepted only", "initializing" })
        {
            var h = new Harness(features); h.Game.ReinforcementAcceptWithoutApplying = unproven == "accepted only"; h.Game.ReinforcementAutoInitialize = false;
            await h.StartAsync(); await h.Tick(1);
            check(h.Sink.IsRefunded("a") && !h.Sink.IsFulfilled("a") && h.Game.Count(Start) == 1 && h.Game.ReinforcementEntries.Count == 0,
                "reinforcements: " + unproven + " does not charge, retry spawn, or leave an owner behind");
        }
        foreach (bool queued in new[] { false, true })
        {
            var h = new Harness(features); h.Game.ReinforcementQueueWithoutAck = queued; h.Game.ReinforcementLoseNextAck = !queued;
            await h.StartAsync();
            check(h.Sink.IsRefunded("a") && h.Game.Count(Start) == 1, "reinforcements: ambiguous acquire ACK refunds with no reacquisition");
            if (queued)
            {
                check(h.Engine.PendingCleanupCount == 1, "reinforcements: invisible queued acquire retains durable ordered-stop intent");
                await h.Engine.StopAllAsync("stop", h.Now); h.Game.CompleteQueuedExpansion(); await h.Tick(1);
            }
            check(h.Game.ReinforcementEntries.Count == 0 && h.Engine.PendingCleanupCount == 0,
                "reinforcements: lost or late ACK is cleaned by its ordered owner stop");
        }
        {
            var h = new Harness(features); await h.StartAsync(); h.Game.ReinforcementReleasePending = true;
            await h.Engine.StopAllAsync("stop", h.Now);
            check(h.Game.ReinforcementEntries.Single().State == 3 && h.Engine.PendingCleanupCount == 1, "reinforcements: retiring state remains owned after stop rejection");
            h.Game.Gameplay = new(true, PlayerRole.Sora, GameplayBlockers.Loading);
            for (int i = 0; i < 35; ++i) await h.Tick(2);
            check(h.Engine.PendingCleanupCount == 1 && h.Game.Count(Start) == 1 && h.Game.Count(Stop) > 1,
                "reinforcements: cleanup remains durable beyond normal timeout and during loading");
            h.Game.FinishReinforcementRetirement(); await h.Tick(1);
            check(h.Engine.PendingCleanupCount == 0, "reinforcements: exact owner absence after acknowledged stop completes retirement");
        }
        {
            var h = new Harness(features); await h.StartAsync(); h.Game.ReinforcementSnapshotAvailable = false;
            double time = h.Engine.ActiveEffects.Single().RemainingSeconds; await h.Tick(2);
            check(h.Engine.ActiveEffects.Single().RemainingSeconds == time && h.Game.Count(Start) == 1, "reinforcements: observation gap pauses useful time without respawning");
            h.Game.ReinforcementSnapshotAvailable = true; h.Game.ReinforcementEntries.Clear(); await h.Tick();
            check(h.Engine.ActiveEffects.Count == 0 && h.Engine.PendingCleanupCount == 0, "reinforcements: native expiry ends the owner after observation resumes");
        }
        foreach (string replacement in new[] { "bridge", "generation" })
        {
            var h = new Harness(features); await h.StartAsync();
            if (replacement == "bridge") h.Game.ExpansionBridge++;
            else h.Game.ReinforcementEntries[0] = h.Game.ReinforcementEntries[0] with { Generation = 999 };
            await h.Tick();
            check(h.Engine.ActiveEffects.Count == 0 && h.Engine.PendingCleanupCount == 0 && h.Game.Count(Stop) == 0 && h.Game.ReinforcementEntries.Count == 1,
                "reinforcements: proven new " + replacement + " retires old intent without stopping replacement");
        }
        {
            var h = new Harness(features); await h.StartAsync(); h.Game.IsConnected = false; await h.Engine.StopAllAsync("disconnect", h.Now);
            check(h.Engine.PendingCleanupCount == 1, "reinforcements: disconnect retains cleanup ownership");
            h.Game.ExpansionBridge++; h.Game.IsConnected = true; h.Game.ReinforcementSnapshotAvailable = false; await h.Tick(1);
            check(h.Engine.PendingCleanupCount == 1, "reinforcements: missing observation cannot prove a bridge change");
            int stops = h.Game.Count(Stop); h.Game.ReinforcementSnapshotAvailable = true; await h.Tick(1);
            check(h.Engine.PendingCleanupCount == 0 && h.Game.Count(Stop) == stops, "reinforcements: fresh different bridge retires disconnected intent without foreign writes");
        }
        {
            var h = new Harness(features); await h.StartAsync(); h.Redeem("b"); await h.Tick();
            check(h.Game.Count(Start) == 1 && !h.Sink.IsFulfilled("b"), "reinforcements: same group queues another reward instead of extending native TTL");
            await h.Engine.StopAllAsync("stop", h.Now);
            check(h.Sink.IsRefunded("b") && h.Game.ReinforcementEntries.Count == 0, "reinforcements: StopAll cancels queued redemption and releases active owner");
        }
        {
            var h = new Harness(features); h.Game.BeforeExpansionDispatch = (command, _) => { if (command == 1680) h.Game.ReinforcementReady = false; };
            await h.StartAsync();
            check(h.Sink.IsRefunded("a") && h.Game.Count(Start) == 1 && h.Game.ReinforcementEntries.Count == 0, "reinforcements: native admission changes refund without retrying factory");
        }
    }
}
