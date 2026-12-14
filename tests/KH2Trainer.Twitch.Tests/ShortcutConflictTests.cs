using KH2Trainer.Core;
using KH2Trainer.Twitch;

internal static class ShortcutConflictTests
{
    internal static async Task RunAsync(IReadOnlyList<FeatureDefinition> features, Action<bool,string> check)
    {
        foreach (var shortcut in new[] {"shortcut-swap","shortcut-lock"})
        foreach (var other in new[] {"final","magic-lock","attack-lock","item-lock",shortcut=="shortcut-swap"?"shortcut-lock":"shortcut-swap"})
        foreach (bool reverse in new[] {false,true})
        {
            string first=reverse?other:shortcut, second=reverse?shortcut:other;
            var game=new FakeGame(features);
            ShortcutRewardTests.SetUp(game);
            var sink=new FakeSink();
            var settings=new TwitchSettings();
            var engine=new EffectEngine(game,new(features),EffectCatalog.All,
                k=>RewardResolver.Options(EffectCatalog.Find(k)!,settings),()=>RewardResolver.Engine(settings),
                sink,_=>{},_=>Task.CompletedTask);
            var now=DateTimeOffset.UnixEpoch;
            Task Tick() => engine.TickAsync(now=now.AddSeconds(.5));
            engine.Submit(new("a",first,"Viewer","",now));
            await Tick();
            engine.Submit(new("b",second,"Viewer","",now));
            await Tick();
            check(engine.ActiveEffects.Any(x=>x.Key==first) && engine.PendingEffects.Any(x=>x.Key==second) &&
                !sink.IsFulfilled("b"),$"shortcuts: {second} waits for {first}");
            game.ShortcutReleasePending=first.StartsWith("shortcut-");
            game.ChallengeReleasePending=first.EndsWith("-lock") && !game.ShortcutReleasePending;
            await engine.EndEffectAsync(first,now);
            await Tick();
            if(game.ShortcutReleasePending || game.ChallengeReleasePending)
            {
                check(!sink.IsFulfilled("b"),$"shortcuts: {first} cleanup precedes {second}");
                game.ShortcutReleasePending=game.ChallengeReleasePending=false;
            }
            for(int i=0;i<14 && !sink.IsFulfilled("b");++i) await Tick();
            check(sink.IsFulfilled("b"),$"shortcuts: {second} starts after {first}");
        }
    }
}
