using KH2Trainer.Core;
using KH2Trainer.Twitch;

internal static class EnemyExpRewardTests
{
    // Synthetic manual lock. A 150% enemy at battle level 50 yields 600 EXP,
    // reduced to 450 on Critical before an eligible low-HP multiplier.
    internal static EnemyExperience Sample() => Observation()
        ?? throw new InvalidDataException("Enemy EXP test publication rejected.");

    private static EnemyExperience? Observation(int total = 619, int param = 1, int rate = 150,
        bool critical = true, bool low = true, int factor = 3, int blockedBit = 0,
        int id = 301, uint age = 0, PlayerRole role = PlayerRole.Sora)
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
        Put(GameplayState.PublicationTickSlot, tick - age);
        Put(GameplayState.KnownSlot, 1);
        Put(GameplayState.RoleSlot, (int)role);
        Put(GameplayState.BlockersSlot, 0);
        Put(GameplayState.ControllableSlot, 1);
        Put(40, 6);
        Put(LevelRoutes.RouteSlot, 0);
        Put(81, total);
        Put(294, param);
        ulong flags = (critical ? 1UL << 41 : 0) | (low ? 1UL << 42 : 0) |
                      (blockedBit == 0 ? 0 : 1UL << blockedBit);
        Put(EnemyExperience.Slot, (uint)id | (50UL << 16) | ((ulong)rate << 23) |
                                  ((ulong)factor << 33) | flags);
        return EnemyExperience.FromSnapshot(frame, tick);
    }

    public static async Task RunAsync(IReadOnlyList<FeatureDefinition> features, Action<bool, string> check)
    {
        var now = DateTimeOffset.UnixEpoch;
        var map = new FeatureMap(features);
        const string key = "enemy-exp";
        var definition = EffectCatalog.Find(key)!;
        check(definition is { Cost: 300, MaxWaitSeconds: 15, Category: RewardCategory.Help } && !definition.IsTimed &&
            definition.AllowedRoles == (EffectPlayerRoles.Sora | EffectPlayerRoles.Roxas), "enemy EXP: help reward and role contract");
        check(Observation(age: 1001) == null && Observation(param: 15) == null &&
            Observation(role: PlayerRole.Mickey) == null, "enemy EXP: stale, inconsistent and rescue data are unavailable");

        (FakeGame game, FakeSink sink, EffectEngine engine, TwitchSettings settings) Plan(
            EnemyExperience? xp, RewardLanguage lang, PlayerRole role = PlayerRole.Sora)
        {
            var game = new FakeGame(features) { EnemyForecast = xp, Gameplay = new(true, role, GameplayBlockers.None) };
            var settings = new TwitchSettings { Language = lang };
            var sink = new FakeSink();
            var engine = new EffectEngine(game, map, EffectCatalog.All, k => RewardResolver.Options(EffectCatalog.Find(k)!, settings),
                () => RewardResolver.Engine(settings), sink, _ => { }, _ => Task.CompletedTask);
            engine.Submit(new("xp", key, "Viewer", "", now));
            return (game, sink, engine, settings);
        }

        foreach (var lang in new[] { RewardLanguage.German, RewardLanguage.English })
        {
            bool de = lang == RewardLanguage.German;
            string title = de ? "EXP-Check" : "EXP Check";
            string target = de ? "Klappersoldat" : "Soldier";
            var examples = new[] {
                (Sample(), PlayerRole.Sora, de
                    ? "Klappersoldat · 450 EXP · 1.350 EXP bei gewertetem Spielertreffer"
                    : "Soldier · 450 EXP · 1,350 EXP for a qualifying player finish"),
                (Observation(critical: false, low: false)!, PlayerRole.Sora, target + (de
                    ? " · 600 EXP · ca. 1× bis Lv. 7"
                    : " · 600 EXP · about 1× to Lv. 7")),
                (Observation(total: 9_999_899, id: 65535, role: PlayerRole.Roxas)!, PlayerRole.Roxas,
                    de ? "Anvisiertes Ziel · 100 EXP" : "Locked target · 100 EXP")
            };
            foreach (var (xp, role, detail) in examples)
            {
                var h = Plan(xp, lang, role);
                await h.engine.TickAsync(now.AddSeconds(1));
                var done = h.engine.RecentEvents.Single(e => e.Kind == EffectEventKind.Done);
                check(h.sink.IsFulfilled("xp") && !h.sink.IsRefunded("xp") && done.Detail == detail &&
                    h.game.Commands.Count == 0, "enemy EXP: correct localized award with no writes");
                var toast = RewardResolver.Overlay(h.engine, h.settings).Events.Single();
                check(toast.Key == key && toast.WrapText && toast.Text == $"Viewer: {title} · {detail}",
                    "enemy EXP: full localized forecast reaches the overlay");
            }

            var blocked = new[] {
                Observation(param: 15, rate: 0), Observation(total: 9_999_999),
                Observation(blockedBit: 43), Observation(blockedBit: 44), Observation(blockedBit: 45)
            };
            foreach (var xp in blocked)
            {
                var h = Plan(xp, lang);
                await h.engine.TickAsync(now.AddSeconds(1));
                check(xp is { HasAward: false } && h.sink.IsRefunded("xp") && !h.sink.IsFulfilled("xp") &&
                    h.sink.Refunded.Single().Reason == xp.Reason(de) && h.engine.PendingEffects.Count == 0 &&
                    h.game.Commands.Count == 0 && !RewardResolver.Overlay(h.engine, h.settings).Events.Any(),
                    "enemy EXP: zero, limit, area, No Experience or role mismatch refunds immediately");
            }

            var waiting = Plan(null, lang);
            await waiting.engine.TickAsync(now.AddSeconds(1));
            check(waiting.engine.PendingEffects.Count == 1 && !waiting.sink.IsRefunded("xp") &&
                !waiting.sink.IsFulfilled("xp") && waiting.game.Commands.Count == 0,
                "enemy EXP: waits for verified manual lock");
            waiting.game.EnemyForecast = Sample();
            await waiting.engine.TickAsync(now.AddSeconds(2));
            check(waiting.sink.IsFulfilled("xp") && waiting.engine.PendingEffects.Count == 0 &&
                waiting.engine.RecentEvents.Single(e => e.Kind == EffectEventKind.Done).Detail == examples[0].Item3 &&
                waiting.game.Commands.Count == 0, "enemy EXP: a fresh lock fulfills the pending request");

            var missing = Plan(null, lang);
            await missing.engine.TickAsync(now.AddSeconds(1));
            await missing.engine.TickAsync(now.AddSeconds(18));
            check(missing.sink.IsRefunded("xp") && !missing.sink.IsFulfilled("xp") && missing.game.Commands.Count == 0 &&
                missing.engine.PendingEffects.Count == 0, "enemy EXP: expired request refunds without commands");
        }
    }
}
