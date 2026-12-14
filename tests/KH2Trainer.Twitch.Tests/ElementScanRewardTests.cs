using KH2Trainer.Core;
using KH2Trainer.Twitch;

internal static class ElementScanRewardTests
{
    internal static ElementScan Sample(bool zero=false)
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
        Put(294,121); Put(296,1); Put(109,120UL | (100UL<<16) | (100UL<<32));
        int[] factors = [100,0,44,100,50,50,zero ? 0 : 125];
        for (int i=0; i<7; ++i) Put(279+i,factors[i]);
        return ElementScan.FromSnapshot(frame,tick) ?? throw new InvalidDataException("Invalid element scan fixture.");
    }

    public static async Task RunAsync(IReadOnlyList<FeatureDefinition> features, Action<bool, string> check)
    {
        var now = DateTimeOffset.UnixEpoch;
        var map = new FeatureMap(features);
        const string key = "element-scan";
        var definition = EffectCatalog.Find(key)!;
        check(definition is { Cost: 300, MaxWaitSeconds: 15, Category: RewardCategory.Help } && !definition.IsTimed &&
            definition.AllowedRoles == (EffectPlayerRoles.Sora | EffectPlayerRoles.Roxas), "element scan: help reward and role contract");
        (FakeGame game, FakeSink sink, EffectEngine engine, TwitchSettings settings) Plan(
            ElementScan? scan, RewardLanguage lang, PlayerRole role = PlayerRole.Sora)
        {
            var game = new FakeGame(features) { Elements = scan, Gameplay = new(true, role, GameplayBlockers.None) };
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
            string title = de ? "Element-Scan" : "Element Scan";
            foreach (var role in new[]{ PlayerRole.Sora, PlayerRole.Roxas })
            foreach (var zero in new[]{true,false})
            {
                var h = Plan(Sample(!zero),lang,role);
                h.game.Elements = Sample(zero);
                string detail = zero
                    ? de ? "Standardtreffer · Alle sechs Zielfaktoren 0 %" : "Standard hits · All six target factors 0%"
                    : de ? "Höchster Zielfaktor · Physisch, Blitz 125 % · 0 % Feuer" :
                           "Highest target factor · Physical, Thunder 125% · 0% Fire";
                await h.engine.TickAsync(now.AddSeconds(1));
                var done = h.engine.RecentEvents.Single(e => e.Kind == EffectEventKind.Done);
                check(h.sink.IsFulfilled("scan") && !h.sink.IsRefunded("scan") && done.Detail == detail &&
                    h.game.Commands.Count == 0, "element scan: correct localized factors with no writes");
                var toast = RewardResolver.Overlay(h.engine, h.settings).Events.Single();
                check(toast.Key == key && toast.WrapText && toast.Text == $"Viewer: {title} · {detail}",
                    "element scan: full localized scan reaches the overlay");
            }

            var waiting = Plan(null, lang);
            await waiting.engine.TickAsync(now.AddSeconds(1));
            check(waiting.engine.PendingEffects.Count == 1 && !waiting.sink.IsRefunded("scan") &&
                !waiting.sink.IsFulfilled("scan") && waiting.game.Commands.Count == 0,
                "element scan: waits for verified manual lock");
            waiting.game.Elements = Sample();
            await waiting.engine.TickAsync(now.AddSeconds(2));
            check(waiting.sink.IsFulfilled("scan") && waiting.engine.PendingEffects.Count == 0 &&
                waiting.engine.RecentEvents.Single(e => e.Kind == EffectEventKind.Done).Detail == Sample().Tip(de) &&
                waiting.game.Commands.Count == 0, "element scan: a fresh lock fulfills the pending request");

            var missing = Plan(null, lang);
            await missing.engine.TickAsync(now.AddSeconds(1));
            await missing.engine.TickAsync(now.AddSeconds(18));
            check(missing.sink.IsRefunded("scan") && !missing.sink.IsFulfilled("scan") && missing.game.Commands.Count == 0 &&
                missing.engine.PendingEffects.Count == 0, "element scan: expired request refunds without commands");
        }
    }
}
