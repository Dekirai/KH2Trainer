using KH2Trainer.Core;
using KH2Trainer.Twitch;

internal static class SidecarRouteRewardTests
{
    private const string Move = "sidecar.route_move";
    private const NativeRequestKind Kind = NativeRequestKind.SidecarRoute;

    private sealed class Harness
    {
        private DateTimeOffset now = DateTimeOffset.UnixEpoch;
        public FakeGame Game { get; }
        public FakeSink Sink { get; } = new();
        public EffectEngine Engine { get; }

        public Harness(IReadOnlyList<FeatureDefinition> features)
        {
            Game = new(features) { SceneReady = false, Gameplay = new(true, PlayerRole.Unknown, GameplayBlockers.NoPlayer) };
            var settings = new TwitchSettings();
            Engine = new(Game, new(features), EffectCatalog.All, key => RewardResolver.Options(EffectCatalog.Find(key)!, settings),
                () => RewardResolver.Engine(settings), Sink, _ => { }, _ => Task.CompletedTask, new Random(31));
        }
        public Task Redeem(string key)
        {
            Engine.Submit(new("flight", key, "Viewer", "", now));
            return Tick();
        }
        public Task Tick(double seconds = .25) => Engine.TickAsync(now = now.AddSeconds(seconds));
    }

    public static async Task RunAsync(IReadOnlyList<FeatureDefinition> features, Action<bool, string> check)
    {
        foreach (var (key, direction, mask) in new[] { ("xemnas-flight-forward", 1, 1), ("xemnas-flight-backward", -1, 2) })
        {
            var normal = new Harness(features);
            normal.Game.NativeAutoComplete = false;
            await normal.Redeem(key);
            var args = normal.Game.Calls(Move).Single();
            var received = normal.Game.NativeRequest(Kind);
            await normal.Tick();
            check(args.Length == 2 && args[0] == direction && args[1] == received.Nonce && received.Nonce != 0 &&
                  received.RouteDirection == direction && !normal.Sink.IsFulfilled("flight"), $"{key} sends one signed step and waits for a confirmed start");
            normal.Game.FinishNative(Kind);
            await normal.Tick();
            check(normal.Sink.IsFulfilled("flight") && normal.Game.Count(Move) == 1, $"{key} fulfills once in the flight encounter without field control");

            var deferred = new Harness(features);
            deferred.Game.SidecarRoute = deferred.Game.SidecarRoute with { ReadyMask = 3 ^ mask };
            await deferred.Redeem(key);
            check(deferred.Game.Count(Move) == 0 && !deferred.Sink.IsFulfilled("flight"), $"{key} waits while only the opposite section is reachable");
            deferred.Game.SidecarRoute = deferred.Game.SidecarRoute with { ReadyMask = mask };
            await deferred.Tick(1);
            await deferred.Tick();
            check(deferred.Sink.IsFulfilled("flight") && deferred.Game.Count(Move) == 1, $"{key} uses the newly available section exactly once");

            foreach (var replace in new Action<FakeGame, NativeRequestSnapshot>[] {
                (g, r) => g.SetNativeResult(Kind, r.Serial, 2, r.Nonce, 1, -direction),
                (g, r) => g.SetNativeResult(Kind, r.Serial, 2, 0, 1, direction),
                (g, r) => g.SetNativeResult(Kind, r.Serial, 6, r.Nonce, 1, direction),
                (g, _) => g.ExpansionBridge++ })
            {
                var rejected = new Harness(features);
                rejected.Game.NativeAutoComplete = false;
                await rejected.Redeem(key);
                replace(rejected.Game, rejected.Game.NativeRequest(Kind));
                await rejected.Tick();
                check(rejected.Sink.IsRefunded("flight") && !rejected.Sink.IsFulfilled("flight") && rejected.Game.Count(Move) == 1,
                      $"{key} refunds a mismatched, rejected or replaced request without replaying it");
            }
            var raced = new Harness(features);
            raced.Game.BeforeExpansionDispatch = (_, _) =>
                raced.Game.SidecarRoute = raced.Game.SidecarRoute with { Phase = 2, ReadyMask = 0 };
            await raced.Redeem(key);
            await raced.Tick();
            check(raced.Sink.IsRefunded("flight") && raced.Game.Count(Move) == 1, $"{key} refunds when a transition takes the route before dispatch");

            var lost = new Harness(features);
            lost.Game.NativeLoseNextAck = true;
            await lost.Redeem(key);
            await lost.Tick(2);
            check(lost.Sink.IsRefunded("flight") && !lost.Sink.IsFulfilled("flight") && lost.Game.Count(Move) == 1,
                $"{key} does not duplicate a transition after a lost acknowledgement");
        }
    }
}
