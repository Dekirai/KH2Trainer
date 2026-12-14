using KH2Trainer.Core;
using KH2Trainer.Twitch;

internal static class MaterialHuntRewardTests
{
    internal static MaterialField CatalogField() => Field(world:4, room:9);

    private static MaterialField Field(int world=8, int room=1, int dark=3, int bright=7, int rest=998,
        bool publishWorld=true, bool publishStock=true, bool stale=false, double? luck=null, double? rolls=null)
    {
        const uint tick = 10000;
        var s = new TrainerSnapshot { Connected=true, Status=1, ProtocolVersion=BridgeProtocol.Version, SceneReady=true };
        void Set(int slot, double value)
        {
            s.Values[slot]=value;
            s.Valid[slot/64] |= 1UL<<(slot%64);
            s.Supported[slot/64] |= 1UL<<(slot%64);
        }
        Set(GameplayState.PublicationTickSlot,stale ? tick-2000 : tick);
        if(luck.HasValue) Set(PartyDropOdds.FactorSlot,luck.Value);
        if(rolls.HasValue) Set(PartyDropOdds.EnabledSlot,rolls.Value);
        if(publishWorld) { Set(66,world); Set(67,room); }
        if(publishStock)
        {
            Set(307,0);
            ulong[] packed = new ulong[12];
            foreach(var m in MaterialSources.Materials)
            {
                int count=m.Id switch { 280 => dark, 349 => bright, _ => rest };
                packed[m.StockIndex/5] |= (ulong)count << (10*(m.StockIndex%5));
            }
            for(int i=0;i<packed.Length;i++) Set(308+i,packed[i]);
        }
        return MaterialField.FromSnapshot(s,tick);
    }

    public static async Task RunAsync(IReadOnlyList<FeatureDefinition> features, Action<bool,string> check)
    {
        var now=DateTimeOffset.UnixEpoch;
        var map=new FeatureMap(features);
        var def=EffectCatalog.Find("material-hunt")!;
        check(def is {Cost:350, Category:RewardCategory.Help, AllowedRoles:EffectPlayerRoles.Sora}
            && def.Features.SequenceEqual(new[]{"synthesis.planner","world.current_world"}),"material hunt uses only warehouse and location features");
        (FakeGame game, FakeSink sink, EffectEngine engine, TwitchSettings settings) Plan(MaterialField field, RewardLanguage language, string key="material-hunt")
        {
            var game=new FakeGame(features){MaterialField=field};
            var settings=new TwitchSettings{Language=language};
            var sink=new FakeSink();
            var engine=new EffectEngine(game,map,EffectCatalog.All,k=>RewardResolver.Options(EffectCatalog.Find(k)!,settings),
                ()=>RewardResolver.Engine(settings),sink,_=>{},_=>Task.CompletedTask);
            engine.Submit(new("hunt",key,"Viewer","",now));
            return (game,sink,engine,settings);
        }
        foreach(var lang in new[] {RewardLanguage.German,RewardLanguage.English})
        {
            bool de=lang==RewardLanguage.German;
            var local=Field();
            var choices=MaterialSources.LocalHunts(local);
            check(choices.Count>0 && choices.All(h=>h.Material.Id==280 && h.Room.Key=="mu01" && h.Stock==3),
                "low stock chooses Dark Shard and prefers the current Encampment");
            check(choices.Any(h=>h.Enemy.En=="Soldier" && h.Enemy.De=="Klappersoldat" && h.Enemy.Rates.SequenceEqual(new[]{8})),
                "the local Soldier is backed by the 8% Dark Shard roll");
            var h=Plan(local,lang);
            await h.engine.TickAsync(now.AddSeconds(1));
            await h.engine.TickAsync(now.AddSeconds(3));
            var detail=h.engine.RecentEvents.Single(e=>e.Kind==EffectEventKind.Done).Detail;
            check(h.sink.IsFulfilled("hunt") && !h.game.Commands.Any() && choices.Any(c=>c.Hint(de)==detail),
                "material hint names one documented enemy and base chance, never writes game state");
            var toast=RewardResolver.Overlay(h.engine,h.settings).Events.Single();
            check(toast.WrapText && toast.Text==$"Viewer: {(de?"Materialjagd":"Material Hunt")} · {detail}"
                 && detail!.Contains(de?"Rekrutenlager":"Encampment",StringComparison.Ordinal)
                 && detail.Contains(de?"Finstersplitter":"Dark Shard",StringComparison.Ordinal),
                "German and English material hunt details reach the overlay intact");
        }
        foreach(var world in new[]{Field(world:11),Field(dark:999,bright:999,rest:999)})
        {
            var h=Plan(world,RewardLanguage.German);
            await h.engine.TickAsync(now.AddSeconds(1));
            check(h.sink.IsRefunded("hunt") && !h.game.Commands.Any(),"no local source or full stock refunds without writes");
        }
        var tied=MaterialSources.LocalHunts(Field(dark:2,bright:2)).ToArray();
        check(tied.Select(h=>h.Material.Id).ToHashSet().SetEquals(new[]{280,349}) && tied.All(h=>h.Room.Key=="mu01" && h.Stock==2),
            "equal minimum stocks keep both documented local materials eligible");
        var otherRooms=MaterialSources.LocalHunts(Field(room:63,dark:2,bright:2)).ToArray();
        check(otherRooms.Length>tied.Length && otherRooms.All(h=>h.Room.World==8 && h.Stock==2),
            "a room without an encounter falls back to the same world's lowest stocked materials");
        foreach(var bad in new[]{MaterialField.Offline,Field(publishStock:false),Field(publishWorld:false),Field(stale:true),Field(dark:1000)})
        {
            var h=Plan(bad,RewardLanguage.German);
            await h.engine.TickAsync(now.AddSeconds(1));
            check(h.engine.PendingEffects.Count==1 && !h.sink.IsFulfilled("hunt"),"missing, expired or invalid material observations wait");
            await h.engine.TickAsync(now.AddSeconds(18));
            check(h.sink.IsRefunded("hunt") && !h.game.Commands.Any(),"missing observation times out without a write");
        }
        var waiting=Plan(MaterialField.Offline,RewardLanguage.English);
        await waiting.engine.TickAsync(now.AddSeconds(1));
        waiting.game.MaterialField=Field(world:5,room:6,dark:20,bright:1);
        await waiting.engine.TickAsync(now.AddSeconds(4));
        var updated=waiting.engine.RecentEvents.Single(e=>e.Kind==EffectEventKind.Done).Detail!;
        check(waiting.sink.IsFulfilled("hunt") && updated.Contains("Bright Shard",StringComparison.Ordinal)
            && updated.Contains("Courtyard",StringComparison.Ordinal) && !waiting.game.Commands.Any(),
            "a newly verified field resolves a wait using the current stock and room");
        foreach (bool german in new[] {true,false})
        {
            var boosted=Field(luck:1.5,rolls:1);
            var soldier=MaterialSources.LocalHunts(boosted).First(h=>h.Enemy.En=="Soldier");
            check(soldier.Hint(german).Contains(german?"Mit Gruppe 12 %":"With party 12%"),"group factor reaches material reward text");
            var run=Plan(Field(world:4,room:9,publishStock:false,luck:1.5,rolls:1),
                german?RewardLanguage.German:RewardLanguage.English,"rare-gear-hunt");
            await run.engine.TickAsync(now.AddSeconds(1));
            await run.engine.TickAsync(now.AddSeconds(3));
            string gearText=run.engine.RecentEvents.Single(e=>e.Kind==EffectEventKind.Done).Detail;
            check(run.sink.IsFulfilled("hunt") && gearText.Contains(german?"Mit Gruppe":"With party") && !run.game.Commands.Any(),
                "rare gear redemption publishes localized party odds without issuing a game command");
        }
        var rareDef=EffectCatalog.Find("rare-gear-hunt")!;
        check(rareDef is {Cost:450, Category:RewardCategory.Help, AllowedRoles:EffectPlayerRoles.Sora}
            && rareDef.Features.SequenceEqual(new[]{"world.current_world"}), "rare gear hunt requires location only");
        foreach(var lang in new[] {RewardLanguage.German,RewardLanguage.English})
        {
            bool de=lang==RewardLanguage.German;
            var borough=Field(world:4,room:9,publishStock:false);
            var choices=MaterialSources.LocalRareGear(borough).Select(h=>h.Hint(de)).ToArray();
            var name=de?"Akasha-Chronik":"Akashic Record";
            var enemy=de?"Magus Magnus":"Bookmaster";
            var room=de?"Wohnviertel":"Borough";
            check(choices.Any(h=>h.Contains(name,StringComparison.Ordinal) && h.Contains(enemy,StringComparison.Ordinal)
                && h.Contains(de?"1 %":"1%",StringComparison.Ordinal)) && choices.All(h=>h.Contains(room,StringComparison.Ordinal)),
                "rare gear choices contain the original Akashic Record roll and prioritize the Borough");
            var h=Plan(borough,lang,"rare-gear-hunt");
            await h.engine.TickAsync(now.AddSeconds(1));
            var detail=h.engine.RecentEvents.Single(e=>e.Kind==EffectEventKind.Done).Detail!;
            var toast=RewardResolver.Overlay(h.engine,h.settings).Events.Single();
            check(h.sink.IsFulfilled("hunt") && choices.Contains(detail) && toast.WrapText
                && toast.Text==$"Viewer: {(de?"Raritätenjagd":"Rare Gear Hunt")} · {detail}" && !h.game.Commands.Any(),
                "rare item advice reaches viewers in their language while workshop publication is absent");
        }
        var noRare=Plan(Field(world:11,publishStock:false),RewardLanguage.English,"rare-gear-hunt");
        await noRare.engine.TickAsync(now.AddSeconds(1));
        check(noRare.sink.IsRefunded("hunt") && !noRare.game.Commands.Any(),"rare gear in a world with no documented encounters refunds");
        foreach(var bad in new[]{Field(publishWorld:false),Field(stale:true)})
        {
            var h=Plan(bad,RewardLanguage.English,"rare-gear-hunt");
            await h.engine.TickAsync(now.AddSeconds(1));
            check(h.engine.PendingEffects.Count==1 && !h.sink.IsFulfilled("hunt"),"rare gear waits for a verified current world");
            await h.engine.TickAsync(now.AddSeconds(18));
            check(h.sink.IsRefunded("hunt") && !h.game.Commands.Any(),"stale world advice expires without a game command");
        }
    }
}
