using KH2Trainer.Core;
using KH2Trainer.Twitch;

internal static class JournalHintRewardTests
{
    private const int BambooGroveDarkShard = 65536 + 280;

    public static async Task RunAsync(IReadOnlyList<FeatureDefinition> features, Action<bool, string> check)
    {
        const string treasure = "treasure-hint", puzzle = "puzzle-hint";
        var now = DateTimeOffset.UnixEpoch;
        var map = new FeatureMap(features);

        (FakeGame game, FakeSink sink, EffectEngine engine, TwitchSettings settings) Create(string key, RewardLanguage language, double? hint)
        {
            var game = new FakeGame(features);
            string feature = key == puzzle ? "journal.puzzle_hint" : "journal.treasure_hint";
            if (hint.HasValue) game.Set(feature, hint.Value);
            else game.Values.Remove(map.Get(feature).ValueSlot);
            var sink = new FakeSink();
            var settings = new TwitchSettings { Language = language };
            var engine = new EffectEngine(game, map, EffectCatalog.All, k => RewardResolver.Options(EffectCatalog.Find(k)!, settings),
                () => RewardResolver.Engine(settings), sink, _ => { }, _ => Task.CompletedTask);
            engine.Submit(new("hint", key, "Viewer", "", now));
            return (game, sink, engine, settings);
        }

        foreach (var sample in new[]
        {
            (treasure, RewardLanguage.English, BambooGroveDarkShard, "Treasure Map", "The Land Of Dragons · Bamboo Grove · Dark Shard"),
            (treasure, RewardLanguage.German, BambooGroveDarkShard, "Schatzkarte", "Das Land der Drachen · Bambus-Hain · Finstersplitter"),
            (puzzle, RewardLanguage.English, 1, "Puzzle Compass", "Duality, piece 5 · Agrabah"),
            (puzzle, RewardLanguage.German, 1, "Puzzle-Kompass", "Zwiespalt, Teil 5 · Agrabah"),
        })
        {
            var (key, language, value, title, detail) = sample;
            var h = Create(key, language, value);
            await h.engine.TickAsync(now.AddSeconds(1));
            await h.engine.TickAsync(now.AddSeconds(5));
            check(h.sink.IsFulfilled("hint") && h.game.Commands.Count == 0, "journal hint fulfills without a game command");
            var done = h.engine.RecentEvents.Single(e => e.Kind == EffectEventKind.Done);
            check(done.Detail == detail && done.Title == title, "journal history preserves the chosen language and actual location");
            var toast = RewardResolver.Overlay(h.engine, h.settings).Events.Single();
            check(toast.WrapText && toast.Text == $"Viewer: {title} · {detail}", "journal reward displays the full location in the stream overlay");
        }
        foreach (string key in new[] { treasure, puzzle })
        {
            foreach (var role in new[] { PlayerRole.Roxas, PlayerRole.Mickey })
            {
                var playable = Create(key, RewardLanguage.German, key == puzzle ? 1 : BambooGroveDarkShard);
                playable.game.Gameplay = new(true, role, GameplayBlockers.None);
                await playable.engine.TickAsync(now.AddSeconds(1));
                check(playable.sink.IsFulfilled("hint") && playable.game.Commands.Count == 0, $"Read-only {key} works for {role}");
            }
            var complete = Create(key, RewardLanguage.German, 0);
            await complete.engine.TickAsync(now.AddSeconds(1));
            check(complete.sink.IsRefunded("hint") && complete.game.Commands.Count == 0 &&
                  RewardResolver.Overlay(complete.engine, complete.settings).Events.Count == 0,
                "empty journal refunds without a hint toast or game command");
            foreach (double? bad in new double?[] { null, double.NaN, -1, 0.1, 1e13 })
            {
                var h = Create(key, RewardLanguage.English, bad);
                await h.engine.TickAsync(now.AddSeconds(1));
                check(!h.sink.IsFulfilled("hint") && h.engine.PendingEffects.Count == 1, "unpublished or malformed journal snapshot waits");
                await h.engine.TickAsync(now.AddSeconds(17));
                check(h.sink.IsRefunded("hint") && h.game.Commands.Count == 0, "unavailable journal hint expires and refunds");
            }
        }
        foreach (double gap in new double[] { 0, 1, 65536, 2 * 65536 + 280, 412 * 65536 + 1, double.PositiveInfinity })
            check(!TreasureHints.TryDescribe(gap, false, out _), "undefined chest or item cannot produce a room label");
        check(TreasureHints.TryDescribe(65536 + 65535, false, out var custom) && custom.EndsWith(" · Item #65535", StringComparison.Ordinal),
            "unknown randomizer item preserves the live numeric ID");
        check(TreasureHints.TryDescribe(46 * 65536 + 578, false, out var cavern) &&
              cavern == "Agrabah · The Cave of Wonders: Chasm of Challenges · Remembrance Gem",
            "retail glyph-width commands disappear from both the English room and item");
        check(TreasureHints.TryDescribe(411 * 65536 + 594, true, out var proof) &&
              proof.EndsWith(" · Zeugnis der Nichtexistenz", StringComparison.Ordinal) && !proof.Contains('{'),
            "the German original item name reaches journal hints as plain text");
        check(TreasureHints.WorldName(4, false) == "Hollow Bastion / Radiant Garden" &&
              TreasureHints.HintValue(0, true) == "Keine ungeöffnete Truhe gelistet" && TreasureHints.HintValue(-1, false) == "—",
            "local user receives the world aliases, empty state and unavailable state");
    }
}
