using KH2Trainer.Core;
using KH2Trainer.Twitch;

internal static class GummiAirSupportRewardTests
{
    private const string Key = "gummi-air-support", Request = "gummi.request_special_attack";

    private sealed class Harness
    {
        public readonly FakeGame Game;
        public readonly FakeSink Sink = new();
        public readonly EffectEngine Engine;
        public DateTimeOffset Now = new(2026, 11, 1, 18, 0, 0, TimeSpan.Zero);

        public Harness(IReadOnlyList<FeatureDefinition> features)
        {
            Game = new(features);
            Game.Set("gummi.hp", 50); Game.Set("gummi.special_stock", 2); Game.Set("gummi.special_phase", 0);
            // The native Gummi context is independent of field-character readiness.
            Game.SceneReady = false;
            Game.Gameplay = new(false, PlayerRole.Unknown, GameplayBlockers.NoPlayer);
            var settings = new TwitchSettings();
            Engine = new(Game, new(features), EffectCatalog.All,
                key => RewardResolver.Options(EffectCatalog.Find(key)!, settings), () => RewardResolver.Engine(settings),
                Sink, _ => { }, _ => Task.CompletedTask);
        }

        public void Redeem(string id = "a") => Engine.Submit(new(id, Key, "Viewer", "", Now));
        public Task Tick(double seconds = .25) { Now = Now.AddSeconds(seconds); return Engine.TickAsync(Now); }
    }

    public static async Task RunAsync(IReadOnlyList<FeatureDefinition> features, Action<bool, string> check)
    {
        var definition = EffectCatalog.Find(Key)!;
        var map = new FeatureMap(features);
        check(definition.Category == RewardCategory.Help && !definition.IsTimed && !definition.ChangesSaveData && !definition.RequiresPlayerControl,
            "Gummi air support: one-time help uses the independent Gummi context");
        check(map.Get(Request).CommandId == 1485 && map.Get(Request).CapabilitySlot == 485 &&
            map.Get("gummi.special_stock").ValueSlot == 324 && map.Get("gummi.special_phase").ValueSlot == 326,
            "Gummi air support: existing native request and combo observations are selected");

        foreach (int stock in new[] { 1, 2, 9 })
        {
            var h = new Harness(features); h.Game.Set("gummi.special_stock", stock);
            // Simulate only the later native consumer: the reward itself must not write stock or phase.
            h.Game.AfterExecute = (id, _) =>
            {
                if (id != Request) return;
                h.Game.Set("gummi.special_stock", stock - 1); h.Game.Set("gummi.special_phase", 2);
            };
            h.Redeem(); await h.Tick();
            check(h.Sink.IsFulfilled("a") && h.Game.Commands.Count == 1 && h.Game.Calls(Request).Single().Length == 0,
                $"Gummi air support: stock {stock} sends exactly one argument-free request without field Sora");
            check(h.Game.Get("gummi.special_stock") == stock - 1 && h.Game.Count("gummi.add_special_charge") == 0,
                $"Gummi air support: stock {stock} is consumed by the simulated native update without a refill");
            h.Game.Set("gummi.special_phase", 0);
            await h.Tick(10); await h.Engine.EndEffectAsync(Key, h.Now); await h.Tick(130);
            check(h.Game.Commands.Count == 1 && h.Sink.Fulfilled.Count == 1 && h.Engine.PendingCleanupCount == 0 && h.Engine.ActiveEffects.Count == 0,
                $"Gummi air support: stock {stock} creates no repeat or cleanup after acknowledgement");
        }
        {
            // ACK means a request, not a proven shot: no phase transition is required to complete it.
            var h = new Harness(features); h.Redeem(); await h.Tick();
            check(h.Sink.IsFulfilled("a") && h.Game.Get("gummi.special_phase") == 0 && h.Game.Get("gummi.special_stock") == 2,
                "Gummi air support: acknowledgement completes the request without inventing a fired shot");
        }
        foreach (int phase in new[] { 1, 2, 3, 4, 5 })
        {
            var h = new Harness(features); h.Game.Set("gummi.special_phase", phase); h.Redeem(); await h.Tick(); await h.Tick(1);
            check(h.Game.Commands.Count == 0 && h.Engine.PendingEffects.Count == 1 && !h.Sink.IsFulfilled("a"),
                $"Gummi air support: phase {phase} waits, including continuation and recovery");
            h.Game.Set("gummi.special_phase", 0); await h.Tick();
            check(h.Sink.IsFulfilled("a") && h.Game.Count(Request) == 1,
                $"Gummi air support: phase {phase} starts once the weapon returns to ready");
        }
        {
            var h = new Harness(features); h.Game.Set("gummi.special_stock", 0); h.Redeem(); await h.Tick();
            check(h.Game.Commands.Count == 0 && h.Engine.PendingEffects.Count == 1,
                "Gummi air support: empty stock waits without granting ammunition");
            h.Game.Set("gummi.special_stock", 1); await h.Tick();
            check(h.Sink.IsFulfilled("a") && h.Game.Count(Request) == 1,
                "Gummi air support: naturally replenished stock permits the waiting request");
        }
        foreach (var (feature, invalid) in new (string, double?[])[]
        {
            ("gummi.special_stock", [null, -1, 10, .5, double.NaN, double.PositiveInfinity]),
            ("gummi.special_phase", [null, -1, 6, .5, double.NaN, double.NegativeInfinity]),
            ("gummi.hp", [0, -1]),
        })
        {
            foreach (var value in invalid)
            {
                var h = new Harness(features);
                if (value.HasValue) h.Game.Set(feature, value.Value); else h.Game.Values.Remove(map.Get(feature).ValueSlot);
                h.Redeem(); await h.Tick();
                check(h.Game.Commands.Count == 0 && h.Engine.PendingEffects.Count == 1 && h.Sink.Refunded.Count == 0,
                    $"Gummi air support: unavailable or invalid {feature}={value} cannot dispatch");
            }
        }
        {
            var h = new Harness(features); h.Game.Values.Remove(map.Get("gummi.hp").ValueSlot); h.Redeem(); await h.Tick();
            check(h.Sink.IsRefunded("a") && h.Game.Commands.Count == 0 && h.Engine.PendingEffects.Count == 0,
                "Gummi air support: outside a Gummi mission refunds immediately");
        }
        foreach (string feature in definition.Features)
        {
            var h = new Harness(features); int capability = map.Get(feature).CapabilitySlot;
            h.Game.Unsupported.Add(capability); h.Redeem(); await h.Tick();
            check(h.Game.Commands.Count == 0 && h.Engine.PendingEffects.Count == 1,
                $"Gummi air support: missing capability {feature} waits without sending");
            h.Game.Unsupported.Remove(capability); await h.Tick();
            check(h.Sink.IsFulfilled("a") && h.Game.Count(Request) == 1,
                $"Gummi air support: restored capability {feature} permits one request");
        }
        {
            var h = new Harness(features); h.Game.IsConnected = false; h.Redeem(); await h.Tick();
            check(h.Game.Commands.Count == 0 && h.Engine.PendingEffects.Count == 1,
                "Gummi air support: disconnected trainer waits before dispatch");
            h.Game.IsConnected = true; await h.Tick();
            check(h.Sink.IsFulfilled("a") && h.Game.Count(Request) == 1,
                "Gummi air support: reconnect permits the unsent request");
        }
        foreach (string unavailable in new[] { "gummi.special_stock", "gummi.special_phase" })
        {
            var h = new Harness(features); h.Game.Values.Remove(map.Get(unavailable).ValueSlot); h.Redeem(); await h.Tick(); await h.Tick(121);
            check(h.Sink.IsRefunded("a") && h.Game.Commands.Count == 0 && h.Engine.PendingEffects.Count == 0,
                $"Gummi air support: permanently missing {unavailable} refunds at the bounded wait limit");
        }
        {
            var h = new Harness(features); h.Game.Reject = (id, _) => id == Request; h.Redeem(); await h.Tick();
            h.Game.Reject = null; await h.Tick(5); await h.Tick(130);
            check(h.Sink.IsRefunded("a") && h.Sink.Refunded.Count == 1 && h.Sink.Fulfilled.Count == 0 && h.Game.Count(Request) == 1 &&
                h.Engine.PendingEffects.Count == 0 && h.Engine.ActiveEffects.Count == 0,
                "Gummi air support: native rejection refunds once and never starts later");
        }
        foreach (Exception failure in new Exception[]
        {
            new TimeoutException("Lost acknowledgement"), new OperationCanceledException("Cancelled after dispatch"),
            new IOException("Connection lost after dispatch"), new BridgeCommandRejectedException(2, "Uncertain completion"),
        })
        {
            var h = new Harness(features);
            h.Game.AfterExecute = (id, _) => { if (id == Request) { h.Game.Set("gummi.special_stock", 1); throw failure; } };
            h.Redeem(); await h.Tick(); h.Game.AfterExecute = null;
            await h.Tick(5); await h.Tick(130);
            check(h.Sink.IsRefunded("a") && h.Sink.Refunded.Count == 1 && h.Sink.Fulfilled.Count == 0 && h.Game.Count(Request) == 1 &&
                h.Game.Get("gummi.special_stock") == 1 && h.Engine.PendingEffects.Count == 0 && h.Engine.PendingCleanupCount == 0,
                $"Gummi air support: {failure.GetType().Name} after dispatch is terminal and cannot replay the pulse");
        }
    }
}
