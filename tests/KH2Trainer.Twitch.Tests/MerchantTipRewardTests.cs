using KH2Trainer.Core;
using KH2Trainer.Twitch;

internal static class MerchantTipRewardTests
{
    public static async Task RunAsync(IReadOnlyList<FeatureDefinition> features,Action<bool,string> check)
    {
        var map=new FeatureMap(features);var now=DateTimeOffset.UnixEpoch;
        (FakeGame game,FakeSink sink,EffectEngine engine,TwitchSettings settings) Create(RewardLanguage language,double? flags)
        {
            var game=new FakeGame(features);
            if(flags is double value)game.Set("shops.guide",value);
            else game.Values.Remove(map.Get("shops.guide").ValueSlot);
            var settings=new TwitchSettings {Language=language};
            var sink=new FakeSink();
            var engine=new EffectEngine(game,map,EffectCatalog.All,k=>RewardResolver.Options(EffectCatalog.Find(k)!,settings),
                ()=>RewardResolver.Engine(settings),sink,_=>{},_=>Task.CompletedTask);
            engine.Submit(new("tip","merchant-tip","Viewer","",now));
            return (game,sink,engine,settings);
        }
        foreach(var language in new[]{RewardLanguage.English,RewardLanguage.German})
        {
            var h=Create(language,4); // Only Jessie visited, only the Ability Ring qualifies.
            await h.engine.TickAsync(now.AddSeconds(1));await h.engine.TickAsync(now.AddSeconds(5));
            string expected=language==RewardLanguage.German
                ? "Ability-Ring · 80 Taler · Jessies Accessoire-Laden · Twilight Town · Einkaufspromenade: Tram-Forum"
                : "Ability Ring · 80 Munny · Jessie´s Accessory Shop · Twilight Town · Market Street: Tram Common";
            check(h.sink.IsFulfilled("tip") && h.game.Commands.Count==0,"shopping tip fulfills without buying or granting anything");
            check(h.engine.RecentEvents.Single(e=>e.Kind==EffectEventKind.Done).Detail==expected,"shopping tip reports a visited merchant, genuine item, room and unit price");
            var toast=RewardResolver.Overlay(h.engine,h.settings).Events.Single();
            check(toast.WrapText&&toast.Text.EndsWith(expected,StringComparison.Ordinal),"shopping advice reaches the stream overlay in full in the selected language");
        }
        foreach(ulong flags in new[]{0UL,1UL<<20,1UL<<44})
        {
            var h=Create(RewardLanguage.English,flags);await h.engine.TickAsync(now.AddSeconds(1));
            check(h.sink.IsRefunded("tip") && !h.game.Commands.Any(),"an unvisited or empty shop list refunds the tip");
        }
        foreach(double? flags in new double?[]{null,double.NaN,-1,0.5,(double)(1UL<<45)})
        {
            var h=Create(RewardLanguage.German,flags);await h.engine.TickAsync(now.AddSeconds(1));
            check(h.engine.PendingEffects.Count==1 && !h.sink.IsFulfilled("tip"),"unpublished shop information waits");
            await h.engine.TickAsync(now.AddSeconds(17));
            check(h.sink.IsRefunded("tip") && !h.game.Commands.Any(),"unavailable shop information times out without a game command");
        }
    }
}
