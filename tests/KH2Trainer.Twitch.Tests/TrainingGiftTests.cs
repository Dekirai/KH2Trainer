using KH2Trainer.Core;
using KH2Trainer.Twitch;

internal static class TrainingGiftTests
{
    internal static async Task RunAsync(IReadOnlyList<FeatureDefinition> features, Action<bool,string> check)
    {
        var now = DateTimeOffset.UnixEpoch;
        var map = new FeatureMap(features);
        const string drive = "form-level-gift", summon = "summon-level-gift";
        var valor = new TrainingGift(42,1,2);
        (FakeGame game, FakeSink sink, EffectEngine engine, TwitchSettings settings) Plan(string key, TrainingGift? target,
            bool enable = true, RewardLanguage language = RewardLanguage.German)
        {
            var game = new FakeGame(features) { PublishedGift = target, CurrentGift = target };
            var settings = new TwitchSettings { Language = language };
            var definition = EffectCatalog.Find(key)!;
            check(!RewardResolver.Options(definition, settings).AllowTrainingGift && definition.ChangesSaveData &&
                !definition.IsTimed && definition.Amount == 0, "progression requires opt-in and accepts no amount");
            settings.For(key).Enabled = enable;
            var sink = new FakeSink();
            var engine = new EffectEngine(game, map, EffectCatalog.All, k => RewardResolver.Options(EffectCatalog.Find(k)!, settings),
                () => RewardResolver.Engine(settings), sink, _ => {}, _ => Task.CompletedTask);
            engine.Submit(new("reward",key,"Viewer","999999",now));
            return (game,sink,engine,settings);
        }

        foreach (var language in new[] { RewardLanguage.German, RewardLanguage.English })
        for (int form=0; form<=5; ++form)
        for (int level=1; level<=6; ++level)
        {
            string key = form == 0 ? summon : drive;
            var ticket = new TrainingGift((1ul<<52)-1,form,level);
            var h = Plan(key,ticket,language:language);
            h.engine.Submit(new("reward",key,"Viewer","",now));
            await h.engine.TickAsync(now.AddSeconds(1));
            h.game.PublishedGift = h.game.CurrentGift = new TrainingGift(111,form,level+1);
            h.engine.Submit(new("reward",key,"Viewer","",now));
            await h.engine.TickAsync(now.AddSeconds(2));
            check(h.sink.Fulfilled.Count==1 && h.sink.Refunded.Count==0 && h.game.Commands.Count==1 &&
                h.game.Calls(ticket.Feature).Single().SequenceEqual(ticket.Arguments),
                "redemption ID binds one ticket, not a viewer-specified EXP amount");
            var detail=h.engine.RecentEvents.Single(e=>e.Kind==EffectEventKind.Done).Detail;
            check(detail==ticket.Detail(language==RewardLanguage.German) &&
                RewardResolver.Overlay(h.engine,h.settings).Events.Single().Text.EndsWith(detail),
                "promoted form and level appear after confirmation");
        }
        foreach(var next in new TrainingGift?[]{null,new(41,1,2),new(42,2,2),new(42,1,3)})
        {
            var h=Plan(drive,valor);
            h.game.CurrentGift=next;
            await h.engine.TickAsync(now.AddSeconds(1));
            check(h.sink.IsRefunded("reward") && h.game.Commands.Count==0,"scene, form, level or availability changed");
        }
        foreach (var h in new[] { Plan(drive,valor,false), Plan(drive,null), Plan(summon,valor) })
        {
            h.game.CurrentGift=valor;
            await h.engine.TickAsync(now.AddSeconds(1));
            check(h.sink.IsRefunded("reward") && h.game.Commands.Count==0,"disabled or unmatched gifts never bind later");
        }
        var stale=Plan(drive,valor);
        await stale.engine.TickAsync(now.AddSeconds(10));
        check(stale.sink.IsRefunded("reward") && stale.game.Commands.Count==0,"late EventSub recovery cannot promote");
        var failed=Plan(drive,valor);
        failed.game.Reject=(_,_)=>true;
        await failed.engine.TickAsync(now.AddSeconds(1));
        await failed.engine.TickAsync(now.AddSeconds(4));
        check(failed.sink.Refunded.Count==1 && failed.game.Commands.Count==1 && failed.engine.PendingEffects.Count==0,
            "a rejected command is refunded exactly once without retry");
        var unknown=Plan(drive,valor);
        unknown.game.AfterExecute=(_,_)=>throw new TimeoutException("Acknowledgement lost");
        await unknown.engine.TickAsync(now.AddSeconds(1));
        await unknown.engine.TickAsync(now.AddSeconds(4));
        check(unknown.sink.Refunded.Count==1 && unknown.game.Commands.Count==1 && !unknown.sink.Fulfilled.Any(),
            "a lost acknowledgement is never replayed or charged");
    }
}
