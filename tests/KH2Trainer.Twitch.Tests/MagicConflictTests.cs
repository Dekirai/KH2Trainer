using KH2Trainer.Core;
using KH2Trainer.Twitch;

internal static class MagicConflictTests
{
    internal static async Task RunAsync(IReadOnlyList<FeatureDefinition> features, Action<bool,string> check)
    {
        foreach (string key in new[] { "mp-gift", "mp-halving", "charge-boost" })
        {
            var now = DateTimeOffset.UnixEpoch;
            const string action = MagicPlanner.Pulse;
            var settings = new TwitchSettings();
            (EffectEngine engine, FakeGame game, FakeSink sink) Session()
            {
                var host = new FakeGame(features);
                var receipts = new FakeSink();
                MagicRewardTests.SetUp(host,key=="charge-boost");
                return (new EffectEngine(host,new(features),EffectCatalog.All,
                    k => RewardResolver.Options(EffectCatalog.Find(k)!,settings), () => RewardResolver.Engine(settings),
                    receipts,_=>{},_=>Task.CompletedTask),host,receipts);
            }
            foreach (var age in new[] {-16,16,600})
            {
                var (e,g,s) = Session();
                e.Submit(new("old",key,"Viewer","",now.AddSeconds(-age)));
                await e.TickAsync(now);
                check(s.IsRefunded("old") && !s.IsFulfilled("old") && !g.Calls(action).Any(),key+" late arrival or future timestamp refused");
            }
            {
                var (e,g,s) = Session();
                var gift = new Redemption("once",key,"Viewer","",now);
                e.Submit(gift); e.Submit(gift);
                await e.TickAsync(now);
                e.Submit(gift); await e.TickAsync(now.AddSeconds(1));
                check(g.Count(action)==1 && s.Fulfilled.Count==1 && !s.IsRefunded("once"),key+" delivered once after retransmit");
            }
            foreach (var running in new[]{"magic-lock","infinite-mp"})
            foreach (ConflictBehavior behavior in Enum.GetValues<ConflictBehavior>())
            {
                settings.For(key).Conflict = behavior;
                var (e,g,s) = Session();
                e.Submit(new("running",running,"Viewer","",now));
                await e.TickAsync(now);
                check(s.IsFulfilled("running") && e.ActiveEffects.Any(a=>a.Key==running),running+" active before "+key);
                e.Submit(new("pending",key,"Viewer","",now));
                await e.TickAsync(now.AddSeconds(1));
                check(g.Count(action)==0 && !s.IsFulfilled("pending") && e.ActiveEffects.Any(a=>a.Key==running),
                    key+" never displaces "+running+" even with "+behavior);
                bool refund = running=="infinite-mp" && behavior==ConflictBehavior.Refund;
                check(s.IsRefunded("pending")==refund,key+" respects MP-group conflict policy "+behavior);
                await e.EndEffectAsync(running,now.AddSeconds(2));
                MagicRewardTests.SetUp(g,key=="charge-boost");
                await e.TickAsync(now.AddSeconds(3));
                check(g.Count(action)==(refund?0:1) && s.IsFulfilled("pending")==!refund,
                    key+" only starts after prior effect is released");
            }
        }
    }
}
