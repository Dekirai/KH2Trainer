using KH2Trainer.Core;
using KH2Trainer.Twitch;

internal static class BattleBonusRewardTests
{
    internal static BattleBonusField Field(int id = 239, int difficulty = 3, int received = -1,
        Action<TrainerSnapshot>? change = null)
    {
        const uint now = 10000;
        var s = new TrainerSnapshot { Connected = true, Status = 1, ProtocolVersion = BridgeProtocol.Version, SceneReady = true };
        void Set(int slot, ulong value)
        {
            s.Values[slot] = value;
            s.Valid[slot / 64] |= 1UL << (slot % 64);
            s.Supported[slot / 64] |= 1UL << (slot % 64);
        }
        Set(GameplayState.PublicationTickSlot, now);
        Set(208, (ulong)id);
        Set(209, 1);
        Set(1013, received is >= 0 and < 48 ? 1UL << received : 0);
        Set(1014, (received >= 48 ? 1UL << (received - 48) : 0UL) | ((ulong)difficulty << 26)
            | ((ulong)id << 28) | ((ulong)(BattleBonuses.Find(id)?.Bonus ?? 0) << 38));
        change?.Invoke(s);
        return BattleBonusField.FromSnapshot(s, now);
    }

    public static async Task RunAsync(IReadOnlyList<FeatureDefinition> features, Action<bool, string> check)
    {
        var now = DateTimeOffset.UnixEpoch;
        var map = new FeatureMap(features);
        var def = EffectCatalog.Find("battle-bonus")!;
        check(def is { Cost: 300, Category: RewardCategory.Help } && !def.IsTimed
            && def.AllowedRoles == (EffectPlayerRoles.Sora | EffectPlayerRoles.Roxas), "read-only battle preview for Sora and Roxas");
        var missions = BattleBonuses.Missions;
        check(missions.Count == 62 && missions.Select(m => m.Bonus).Distinct().Count() == 60 &&
            !missions.Any(m => m.Bonus is 51 or 52 or 53), "only original mission links are offered");
        foreach (var m in missions)
        {
            var received = Field(m.Mission, received: m.Bonus);
            check(received.Active == m && missions.All(other => received.Received(other) == (other.Bonus == m.Bonus)),
                "one-time bit marks only missions sharing this bonus");
            foreach (var r in m.Rewards)
            {
                var shift = r.Character is 1 or 2 or 3 or 14 ? 1 : 0;
                check(r.CriticalMaxHp == r.MaxHp >> shift && r.CriticalMaxMp == r.MaxMp >> shift
                    && !r.Description(true, true).EndsWith(" · ") && !r.Description(false, false).EndsWith(" · "),
                    "recipient and Critical rounding follow the original routine");
            }
        }
        check(Field(405, received:64).Received(BattleBonuses.Find(441)!) == true &&
              Field(273, received:71).Received(BattleBonuses.Find(442)!) == true, "Vexen and Xemnas repeats share their own original bits");
        check(Field(0).Difficulty == 3 && Field(0).Active == null, "field without mission still allows manual browsing");
        (FakeGame game, FakeSink sink, EffectEngine engine, TwitchSettings settings) Plan(BattleBonusField field, RewardLanguage language)
        {
            var game = new FakeGame(features) { BattleBonusField = field };
            var settings = new TwitchSettings { Language = language };
            var sink = new FakeSink();
            var engine = new EffectEngine(game, map, EffectCatalog.All, k => RewardResolver.Options(EffectCatalog.Find(k)!, settings),
                () => RewardResolver.Engine(settings), sink, _ => {}, _ => Task.CompletedTask);
            engine.Submit(new("b", "battle-bonus", "Viewer", "", now));
            return (game, sink, engine, settings);
        }

        foreach (var m in missions)
        foreach (var language in new[] { RewardLanguage.German, RewardLanguage.English })
        foreach (int d in new[] {1, 3})
        {
            var h = Plan(Field(m.Mission, d), language);
            h.game.Gameplay = new(true, m.Rewards.Any(r => r.Character == 14) ? PlayerRole.Roxas : PlayerRole.Sora, GameplayBlockers.None);
            await h.engine.TickAsync(now.AddSeconds(1));
            var detail = h.engine.RecentEvents.Single(e => e.Kind == EffectEventKind.Done).Detail!;
            var toast = RewardResolver.Overlay(h.engine, h.settings).Events.Single();
            check(h.sink.IsFulfilled("b") && h.game.Commands.Count == 0 && detail == m.Hint(d == 3, language == RewardLanguage.German)
                && toast.WrapText && toast.Text.EndsWith(detail, StringComparison.Ordinal), "current reward reaches the overlay without a game command");
            if (m.Mission == 239)
                check(detail.Contains(language == RewardLanguage.German ? "Combomeister" : "Combo Master") &&
                    detail.Contains(d == 3 ? "HP +2" : "HP +5"), "Roxas opponent grants Sora the verified correct HP and ability");
        }
        var done = Plan(Field(442, received:71), RewardLanguage.German);
        await done.engine.TickAsync(now.AddSeconds(1));
        check(done.sink.IsRefunded("b") && done.game.Commands.Count == 0, "claimed shared bonus is immediately refunded");
        foreach (var invalid in new Action<TrainerSnapshot>[]
        {
            s => s.Values[GameplayState.PublicationTickSlot] -= 2000, s => s.Values[1013] = 1UL << 48,
            s => s.Values[1014] = 1UL << 45, s => s.Values[1013] = double.NaN, s => s.Values[1014] = double.PositiveInfinity,
            s => s.Values[1014] += 0.5, s => s.Values[1013] = -1, s => s.Values[1014] += 1UL << 38,
            s => s.Values[208] = 240, s => s.Values[209] = 2,
            s => s.Valid[1013 / 64] &= ~(1UL << (1013 % 64)), s => s.Supported[1014 / 64] &= ~(1UL << (1014 % 64))
        })
        {
            var field = Field(change: invalid);
            check(field == default && field.Received(missions[0]) == null, "bad publication fails closed");
            var h = Plan(field, RewardLanguage.German);
            await h.engine.TickAsync(now.AddSeconds(1));
            await h.engine.TickAsync(now.AddSeconds(17));
            check(h.sink.IsRefunded("b") && h.game.Commands.Count == 0, "missing or stale observations time out cleanly");
        }
        var refreshed = Plan(Field(0), RewardLanguage.English);
        await refreshed.engine.TickAsync(now.AddSeconds(1));
        refreshed.game.BattleBonusField = Field(239);
        await refreshed.engine.TickAsync(now.AddSeconds(3));
        check(refreshed.sink.IsFulfilled("b") && refreshed.game.Commands.Count == 0, "new mission after waiting supplies current preview");
    }
}
