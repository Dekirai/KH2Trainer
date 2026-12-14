using KH2Trainer.Core;
using KH2Trainer.Twitch;

internal static class PartyLevelRewardTests
{
    internal static PartyGrowth Sample() => Observation()
        ?? throw new InvalidDataException("Party level test publication rejected.");

    private static PartyGrowth? Observation(int exp = 99, int[]? team = null, int world = 8,
        bool critical = false, bool mapBlocked = false, bool noExp = false,
        uint age = 0, int missing = -1, PlayerRole? observedRole = null, int? memberWorld = null)
    {
        const uint tick = 84000;
        team ??= [1, 2, 3, 6];
        bool roxas = team.Contains(14), ping = team.Contains(15);
        var frame = new TrainerSnapshot { Connected = true, Status = 1, SceneReady = true, ProtocolVersion = BridgeProtocol.Version };
        void Put(int slot, double value)
        {
            if (slot == missing) return;
            frame.Values[slot] = value;
            frame.Valid[slot / 64] |= 1UL << (slot % 64);
            frame.Supported[slot / 64] |= 1UL << (slot % 64);
        }
        Put(GameplayState.PublicationTickSlot, unchecked(tick - age));
        Put(GameplayState.KnownSlot, 1);
        Put(GameplayState.RoleSlot, (int)(observedRole ?? (roxas ? PlayerRole.Roxas : PlayerRole.Sora)));
        Put(GameplayState.BlockersSlot, 0);
        Put(GameplayState.ControllableSlot, 1);
        Put(66, world);
        Put(81, exp);
        ulong low = 0, high = (critical ? 1UL << 42 : 0) | (roxas ? 1UL << 45 : 0) | (ping ? 1UL << 46 : 0);
        for (int id = 1; id <= 13; ++id)
        {
            int rank = 1;
            while (rank < 99 && PartyLevels.Total(id, rank + 1) <= exp) rank++;
            ulong bits = (ulong)rank << (7 * ((id - 1) % 7));
            if (id <= 7) low |= bits;
            else high |= bits;
        }
        ulong group = ((ulong)(memberWorld ?? world) << 18) | (mapBlocked ? 1UL << 16 : 0) | (noExp ? 1UL << 17 : 0);
        for (int i = 0; i < team.Length; ++i) group |= (ulong)team[i] << (4 * i);
        Put(363, low); Put(364, high); Put(365, group);
        return PartyGrowth.FromSnapshot(frame, tick);
    }

    public static async Task RunAsync(IReadOnlyList<FeatureDefinition> features, Action<bool, string> check)
    {
        const string key = "party-levels";
        var now = DateTimeOffset.UnixEpoch;
        var map = new FeatureMap(features);
        var definition = EffectCatalog.Find(key)!;
        check(definition is { Cost: 300, MaxWaitSeconds: 15, Category: RewardCategory.Help, Group: key } &&
            !definition.IsTimed && !definition.ChangesSaveData && definition.Features.Contains("party.next_levels") &&
            definition.AllowedRoles == (EffectPlayerRoles.Sora | EffectPlayerRoles.Roxas),
            "party levels: read-only help for Sora and Roxas");
        check(Observation(age: 1001) == null && Observation(missing: 363) == null && Observation(missing: 364) == null &&
            Observation(missing: 365) == null && Observation(observedRole: PlayerRole.Mickey) == null &&
            Observation(team: [14], observedRole: PlayerRole.Sora) == null && Observation(memberWorld: 7) == null &&
            Observation(team: [1, 15], world: 4) == null && Observation(team: [1, 6, 15]) == null,
            "party levels: stale, partial, duplicated, mismatched and out-of-world observations withheld");

        (FakeGame game, FakeSink sink, EffectEngine engine, TwitchSettings settings) Plan(
            PartyGrowth? progress, RewardLanguage language, PlayerRole role = PlayerRole.Sora)
        {
            var game = new FakeGame(features) { PartyProgress = progress, Gameplay = new(true, role, GameplayBlockers.None) };
            var settings = new TwitchSettings { Language = language };
            var sink = new FakeSink();
            var engine = new EffectEngine(game, map, EffectCatalog.All, k => RewardResolver.Options(EffectCatalog.Find(k)!, settings),
                () => RewardResolver.Engine(settings), sink, _ => { }, _ => Task.CompletedTask);
            engine.Submit(new("party", key, "Viewer", "", now));
            return (game, sink, engine, settings);
        }

        foreach (var language in new[] { RewardLanguage.German, RewardLanguage.English })
        {
            bool de = language == RewardLanguage.German;
            string title = de ? "Gruppenaufstieg" : "Party Level Up";
            var examples = new[] {
                (Sample(), PlayerRole.Sora, de
                    ? "Sora · Lv. 3 · noch 1 EXP · Angriff +2 · AP +2"
                    : "Sora · Lv. 3 · 1 EXP left · STR +2 · AP +2"),
                (Observation(39)!, PlayerRole.Sora, de
                    ? "Sora (+3 weitere) · Lv. 2 · noch 1 EXP · Abwehr +1"
                    : "Sora (+3 more) · Lv. 2 · 1 EXP left · DEF +1"),
                (Observation(81, [1, 2, 3, 15])!, PlayerRole.Sora, de
                    ? "Ping · Lv. 3 · noch 1 EXP · Angriff +1"
                    : "Ping · Lv. 3 · 1 EXP left · STR +1"),
                (Observation(99, [14], world: 2, critical: true)!, PlayerRole.Roxas, de
                    ? "Roxas · Lv. 3 · noch 1 EXP · Angriff +2 · AP +3"
                    : "Roxas · Lv. 3 · 1 EXP left · STR +2 · AP +3"),
                (Observation(100_000)!, PlayerRole.Sora, de
                    ? "Donald · Lv. 36 · noch 1.780 EXP · Magie +1"
                    : "Donald · Lv. 36 · 1,780 EXP left · MAG +1")
            };
            foreach (var (progress, role, expected) in examples)
            {
                var h = Plan(progress, language, role);
                await h.engine.TickAsync(now.AddSeconds(1));
                var done = h.engine.RecentEvents.Single(e => e.Kind == EffectEventKind.Done);
                check(h.sink.IsFulfilled("party") && h.sink.Fulfilled.Count == 1 && !h.sink.IsRefunded("party") &&
                    done.Detail == expected && h.game.Commands.Count == 0, "party levels: correct member, tie and gain without writes");
                var toast = RewardResolver.Overlay(h.engine, h.settings).Events.Single();
                check(toast.Key == key && toast.WrapText && toast.Text == $"Viewer: {title} · {expected}",
                    "party levels: localized overlay contains the complete forecast");
            }

            foreach (var progress in new[] { Observation(mapBlocked: true)!, Observation(noExp: true)!, Observation(2_875_578)! })
            {
                var h = Plan(progress, language);
                await h.engine.TickAsync(now.AddSeconds(1));
                check(progress.Tip(de) == null && h.sink.IsRefunded("party") && !h.sink.IsFulfilled("party") &&
                    h.sink.Refunded.Single().Reason == progress.Reason(de) && h.engine.PendingEffects.Count == 0 &&
                    h.game.Commands.Count == 0 && !RewardResolver.Overlay(h.engine, h.settings).Events.Any(),
                    "party levels: area restriction, No Experience and level 99 refund immediately");
            }

            var waiting = Plan(null, de ? RewardLanguage.English : RewardLanguage.German);
            await waiting.engine.TickAsync(now.AddSeconds(1));
            check(waiting.engine.PendingEffects.Count == 1 && waiting.sink.Refunded.Count == 0 &&
                waiting.sink.Fulfilled.Count == 0 && waiting.game.Commands.Count == 0, "party levels: missing data waits");
            waiting.settings.Language = language;
            waiting.game.PartyProgress = examples[2].Item1;
            await waiting.engine.TickAsync(now.AddSeconds(2));
            check(waiting.sink.IsFulfilled("party") && waiting.engine.PendingEffects.Count == 0 &&
                waiting.engine.RecentEvents.Single(e => e.Kind == EffectEventKind.Done).Detail == examples[2].Item3 &&
                waiting.game.Commands.Count == 0, "party levels: fresh data and changed language apply at fulfillment");

            var missing = Plan(Observation(age: 1001), language);
            await missing.engine.TickAsync(now.AddSeconds(1));
            await missing.engine.TickAsync(now.AddSeconds(18));
            check(missing.sink.IsRefunded("party") && missing.sink.Refunded.Count == 1 && !missing.sink.IsFulfilled("party") &&
                missing.game.Commands.Count == 0 && missing.engine.PendingEffects.Count == 0,
                "party levels: timeout refunds exactly once without sending commands");
        }
    }
}
