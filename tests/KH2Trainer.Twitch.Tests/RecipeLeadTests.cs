using KH2Trainer.Core;
using KH2Trainer.Twitch;

internal static class RecipeLeadTests
{
    private static MaterialField Field(double? packed, int? world = null, int room = 0, bool stale = false, bool scene = true)
    {
        const uint now = 20000;
        var s = new TrainerSnapshot { Connected = true, Status = 1, ProtocolVersion = BridgeProtocol.Version, SceneReady = scene };
        void Set(int slot, double value)
        {
            s.Values[slot] = value;
            s.Valid[slot / 64] |= 1UL << (slot % 64);
            s.Supported[slot / 64] |= 1UL << (slot % 64);
        }
        Set(GameplayState.PublicationTickSlot, stale ? now - 10000 : now);
        if (world is int w) { Set(66, w); Set(67, room); }
        if (packed is double value) Set(307, value);
        return MaterialField.FromSnapshot(s, now);
    }

    public static async Task RunAsync(IReadOnlyList<FeatureDefinition> features, Action<bool, string> check)
    {
        const string key = "recipe-lead";
        var def = EffectCatalog.Find(key)!;
        var map = new FeatureMap(features);
        uint registeredAll = RecipeSources.All.Aggregate(0u,(mask,r) => mask | (1u << r.Ordinal));
        var now = DateTimeOffset.UnixEpoch;
        (FakeGame game, FakeSink sink, EffectEngine engine, TwitchSettings settings) Plan(MaterialField field, RewardLanguage language)
        {
            var game = new FakeGame(features) { MaterialField = field };
            var settings = new TwitchSettings { Language = language };
            var sink = new FakeSink();
            var engine = new EffectEngine(game, map, EffectCatalog.All, id => RewardResolver.Options(EffectCatalog.Find(id)!,settings),
                () => RewardResolver.Engine(settings), sink, _ => { }, _ => Task.CompletedTask);
            engine.Submit(new("tip",key,"Viewer","",now));
            return (game,sink,engine,settings);
        }

        check(RecipeSources.All.Count(r => r.Kind == "chest") == 10 && RecipeSources.All.Count(r => r.Kind == "silhouette") == 5 &&
            RecipeSources.All.Count(r => r.Kind == "puzzle") == 1, "all 16 original recipe items have their specific source");
        foreach (var r in RecipeSources.All)
        {
            var field = Field(((ulong)(registeredAll & ~(1u << r.Ordinal)) << 10) | 1023);
            check(!field.HasWarehouse && RecipeSources.Unregistered(field).Single() == r, "registration chooses the correct original recipe ordinal independently of warehouse counts");
            foreach (var language in new[] { RewardLanguage.German, RewardLanguage.English })
            {
                bool german = language == RewardLanguage.German;
                var h = Plan(field,language);
                await h.engine.TickAsync(now.AddSeconds(1));
                var toast = RewardResolver.Overlay(h.engine,h.settings).Events.Single();
                check(h.sink.IsFulfilled("tip") && h.game.Commands.Count == 0 && toast.WrapText &&
                    toast.Text == $"Viewer: {(german ? "Rezeptspur" : "Recipe Trail")} · {r.Hint(german)}",
                    "recipe lead emits the original localized source through the OBS toast with zero gameplay commands");
            }
        }
        var puzzle = RecipeSources.ForRecipe(22)!;
        check(puzzle.Origin(false).Contains("12-piece “Duality”") && puzzle.Origin(true).Contains("12-teilige Puzzle „Zwiespalt“"),
            "Duality is a solved puzzle reward in both languages");
        var larxene = RecipeSources.ForRecipe(15)!;
        foreach (var room in new[] {8,16}) check(RecipeSources.Unregistered(Field(0,16,room)).Single()==larxene,"both original Port Royal maps qualify");
        check(larxene.Origin(true).Split("Felsweg").Length==2,"shared localized room label is shown once");
        check(RecipeSources.Unregistered(Field(0,4,0)).All(r => r.Places.Any(p => p.World==4)) &&
            RecipeSources.Unregistered(Field(0)).Count==16,"optional location favors the world when known and retains all original sources otherwise");
        var done = Plan(Field((ulong)registeredAll<<10),RewardLanguage.English);
        await done.engine.TickAsync(now.AddSeconds(1));
        check(done.sink.IsRefunded("tip") && !done.game.Commands.Any() && !RewardResolver.Overlay(done.engine,done.settings).Events.Any(),
            "fully registered workshop refunds points without announcing a source");
        foreach (var bad in new[] {Field(null),Field(-1),Field(0.5),Field(double.NaN),Field(1UL<<40),Field(0,stale:true),Field(0,scene:false)})
        {
            var h = Plan(bad,RewardLanguage.German);
            await h.engine.TickAsync(now.AddSeconds(1));
            check(h.engine.PendingEffects.Count==1 && !h.sink.IsFulfilled("tip"),"missing or stale registration waits");
            await h.engine.TickAsync(now.AddSeconds(17));
            check(h.sink.IsRefunded("tip") && h.game.Commands.Count==0,"missing registration refunds after timeout");
        }
        var changed = new FakeGame(features) { MaterialField = Field(0) };
        var ctx = new EffectContext(def,new("tip",key,"Viewer","",now),0,0,changed,map,new Random(1),_=>Task.CompletedTask);
        check(def.Check!(ctx).Kind==ReadinessKind.Ready,"recipe was initially eligible");
        changed.MaterialField = Field((ulong)registeredAll<<10);
        bool rejected=false;
        try { await def.Start(ctx); } catch (EffectRejectedException) { rejected=true; }
        check(rejected && string.IsNullOrEmpty(ctx.Detail) && changed.Commands.Count==0,"dispatch rechecks a registration changed since queuing");
    }
}
