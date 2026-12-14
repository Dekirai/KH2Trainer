using KH2Trainer.Core;
using KH2Trainer.Twitch;

internal static class AccessoryApRewardTests
{
    internal static AccessoryAp Sample(bool equipped=false)
    {
        const uint tick = 84000;
        var frame = new TrainerSnapshot { Connected = true, ProtocolVersion = BridgeProtocol.Version,
            Status = 1, SceneReady = true };
        void Put(int slot, double value)
        {
            frame.Supported[slot / 64] |= 1UL << (slot % 64);
            frame.Valid[slot / 64] |= 1UL << (slot % 64);
            frame.Values[slot] = value;
        }
        Put(GameplayState.PublicationTickSlot, tick);
        Put(GameplayState.KnownSlot, 1);
        Put(GameplayState.RoleSlot, 1);
        Put(GameplayState.BlockersSlot, 0);
        Put(GameplayState.ControllableSlot, 1);
        for(int i=641;i<=647;++i) Put(i,0);
        Put(642,128);
        Put(646,(1UL<<48) | (equipped ? 9UL : 1UL));
        Put(647,10UL | ((equipped ? 40UL : 11UL)<<16));
        return AccessoryAp.FromSnapshot(frame,tick) ?? throw new InvalidDataException("Invalid accessory AP fixture.");
    }

    public static async Task RunAsync(IReadOnlyList<FeatureDefinition> features, Action<bool, string> check)
    {
        var now = DateTimeOffset.UnixEpoch;
        var map = new FeatureMap(features);
        const string key = "accessory-ap";
        var definition = EffectCatalog.Find(key)!;
        check(definition is { Cost: 300, MaxWaitSeconds: 15, Category: RewardCategory.Help } && !definition.IsTimed &&
            definition.AllowedRoles == (EffectPlayerRoles.Sora | EffectPlayerRoles.Roxas), "accessory AP: help reward and role contract");
        (FakeGame game, FakeSink sink, EffectEngine engine, TwitchSettings settings) Plan(
            AccessoryAp? scan, RewardLanguage lang, PlayerRole role = PlayerRole.Sora)
        {
            var game = new FakeGame(features) { AccessoryGuide = scan, Gameplay = new(true, role, GameplayBlockers.None) };
            var settings = new TwitchSettings { Language = lang };
            var sink = new FakeSink();
            var engine = new EffectEngine(game, map, EffectCatalog.All, k => RewardResolver.Options(EffectCatalog.Find(k)!, settings),
                () => RewardResolver.Engine(settings), sink, _ => { }, _ => Task.CompletedTask);
            engine.Submit(new("scan", key, "Viewer", "", now));
            return (game, sink, engine, settings);
        }

        foreach (var lang in new[] { RewardLanguage.German, RewardLanguage.English })
        {
            bool de = lang == RewardLanguage.German;
            string title = de ? "AP-Accessoire" : "AP Accessory";
            foreach (var role in new[]{ PlayerRole.Sora, PlayerRole.Roxas })
            {
                var h = Plan(Sample(true),lang,role);
                h.game.AccessoryGuide = Sample();
                string detail = de ? "Platz 1 · Ability-Ring → Exekutivring · +29 AP" :
                    "Slot 1 · Ability Ring → Executive's Ring · +29 AP";
                await h.engine.TickAsync(now.AddSeconds(1));
                var done = h.engine.RecentEvents.Single(e => e.Kind == EffectEventKind.Done);
                check(h.sink.IsFulfilled("scan") && !h.sink.IsRefunded("scan") && done.Detail == detail &&
                    h.game.Commands.Count == 0, "accessory AP: correct localized deltas with no writes");
                var toast = RewardResolver.Overlay(h.engine, h.settings).Events.Single();
                check(toast.Key == key && toast.WrapText && toast.Text == $"Viewer: {title} · {detail}",
                    "accessory AP: full localized scan reaches the overlay");
            }

            var blocked=Plan(Sample(true),lang);
            await blocked.engine.TickAsync(now.AddSeconds(1));
            check(blocked.sink.IsRefunded("scan") && !blocked.sink.IsFulfilled("scan") && blocked.game.Commands.Count==0,
                "accessory AP: no single upgrade refunds immediately");
            var waiting = Plan(null, lang);
            await waiting.engine.TickAsync(now.AddSeconds(1));
            check(waiting.engine.PendingEffects.Count == 1 && !waiting.sink.IsRefunded("scan") &&
                !waiting.sink.IsFulfilled("scan") && waiting.game.Commands.Count == 0,
                "accessory AP: waits for verified equipment");
            waiting.game.AccessoryGuide = Sample();
            await waiting.engine.TickAsync(now.AddSeconds(2));
            check(waiting.sink.IsFulfilled("scan") && waiting.engine.PendingEffects.Count == 0 &&
                waiting.engine.RecentEvents.Single(e => e.Kind == EffectEventKind.Done).Detail == Sample().Best()!.Tip(de) &&
                waiting.game.Commands.Count == 0, "accessory AP: fresh equipment fulfills the pending request");

            var missing = Plan(null, lang);
            await missing.engine.TickAsync(now.AddSeconds(1));
            await missing.engine.TickAsync(now.AddSeconds(18));
            check(missing.sink.IsRefunded("scan") && !missing.sink.IsFulfilled("scan") && missing.game.Commands.Count == 0 &&
                missing.engine.PendingEffects.Count == 0, "accessory AP: expired request refunds without commands");
        }
    }
}
