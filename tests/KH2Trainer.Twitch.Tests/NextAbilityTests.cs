using KH2Trainer.Core;
using KH2Trainer.Twitch;

internal static class NextAbilityTests
{
    internal static SoraProgress? Progress(double route = 0, double level = 6, double exp = 619,
        int missing = -1, PlayerRole role = PlayerRole.Sora, uint age = 0, bool scene = true)
    {
        const uint now = 123;
        var frame = new TrainerSnapshot { Connected = true, Status = 1, ProtocolVersion = BridgeProtocol.Version, SceneReady = scene };
        void Set(int slot, double value)
        {
            if (missing == slot) return;
            frame.Values[slot] = value;
            frame.Valid[slot / 64] |= 1UL << (slot % 64);
            frame.Supported[slot / 64] |= 1UL << (slot % 64);
        }
        Set(GameplayState.PublicationTickSlot, unchecked(now - age));
        Set(GameplayState.KnownSlot, 1); Set(GameplayState.RoleSlot, (int)role);
        Set(GameplayState.BlockersSlot, 0); Set(GameplayState.ControllableSlot, 1);
        Set(40, level); Set(47, route); Set(81, exp);
        return SoraProgress.FromSnapshot(frame, now);
    }

    public static async Task RunAsync(IReadOnlyList<FeatureDefinition> features, Action<bool, string> check)
    {
        check(LevelRoutes.Steps.Count == 99 && LevelRoutes.Rewards.Count == 23 &&
            LevelRoutes.Steps[^1].Total == 2_875_578 && LevelRoutes.Rewards[0].Total == 620, "threshold on entry");
        foreach (var route in Enum.GetValues<DreamPath>())
        {
            var upcoming = LevelRoutes.Rewards;
            int Column(int id) => upcoming.Single(row => row.Abilities[(int)route].Id == id).Level;
            check(Column(416) == new[] { 47, 25, 28 }[(int)route] && Column(415) == new[] { 85, 49, 65 }[(int)route],
                "Once More and Second Chance follow each original dream choice");
            foreach (var step in LevelRoutes.Steps)
            {
                var progress = Progress((int)route, step.Level, step.Total);
                check(progress is not null && progress.Path == route &&
                    progress.Next?.Level == upcoming.FirstOrDefault(row => row.Level > step.Level)?.Level, "at each threshold choose the next reward");
            }
        }
        check(Progress(0, 7, 620)!.Next is { Level: 9, Total: 1128 } && Progress(1, 1, 0)!.Next?.Level == 7,
            "skip current ability and non-reward rows");
        foreach (var invalid in new[] { Progress(3), Progress(-1), Progress(0.5), Progress(double.NaN),
            Progress(level: 0), Progress(level: 100), Progress(exp: 620), Progress(exp: 439), Progress(exp: 500.5),
            Progress(exp: double.PositiveInfinity), Progress(age: 1001), Progress(missing: 47), Progress(missing: 40),
            Progress(missing: 81), Progress(role: PlayerRole.Roxas), Progress(scene: false) })
            check(invalid is null, "unsupported, aliased or inconsistent data withheld");
        check(Progress(age: 1000) is not null, "uptime wrap preserves the last valid tick");

        var now = DateTimeOffset.UnixEpoch;
        var map = new FeatureMap(features);
        (FakeGame game, FakeSink sink, EffectEngine engine, TwitchSettings settings) Plan(SoraProgress? progress, RewardLanguage language)
        {
            var game = new FakeGame(features) { LevelProgress = progress };
            var settings = new TwitchSettings { Language = language };
            var sink = new FakeSink();
            var engine = new EffectEngine(game, map, EffectCatalog.All, k => RewardResolver.Options(EffectCatalog.Find(k)!, settings),
                () => RewardResolver.Engine(settings), sink, _ => {}, _ => Task.CompletedTask);
            engine.Submit(new("tip", "next-ability", "Viewer", "", now));
            return (game, sink, engine, settings);
        }
        foreach (var lang in new[] { RewardLanguage.German, RewardLanguage.English })
        {
            bool de = lang == RewardLanguage.German;
            var h = Plan(Progress(de ? 2 : 1), lang);
            await h.engine.TickAsync(now.AddSeconds(1));
            var detail = h.engine.RecentEvents.Single(e => e.Kind == EffectEventKind.Done).Detail!;
            var expected = de ? "Stab · Erfahrungs-Boost auf Stufe 7 · Noch 1 EXP (620 gesamt)"
                : "Shield · Item Boost at level 7 · 1 EXP left (620 total)";
            check(h.sink.IsFulfilled("tip") && detail == expected && h.game.Commands.Count == 0,
                "localized tip follows observed path and never writes");
            var toast = RewardResolver.Overlay(h.engine, h.settings).Events.Single();
            check(toast.WrapText && toast.Text.EndsWith(detail, StringComparison.Ordinal), "tip reaches overlay");
        }
        var capped = Plan(Progress(2, 99, 2_875_578), RewardLanguage.German);
        await capped.engine.TickAsync(now.AddSeconds(1));
        check(capped.sink.IsRefunded("tip") && capped.game.Commands.Count == 0, "max level refunds");
        var missing = Plan(null, RewardLanguage.English);
        await missing.engine.TickAsync(now.AddSeconds(1));
        check(missing.engine.PendingEffects.Count == 1, "waits for complete observation");
        await missing.engine.TickAsync(now.AddSeconds(18));
        check(missing.sink.IsRefunded("tip") && missing.game.Commands.Count == 0, "missing data expires without writes");
    }
}
