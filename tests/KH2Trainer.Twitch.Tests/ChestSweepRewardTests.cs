using KH2Trainer.Core;
using KH2Trainer.Twitch;

internal static class ChestSweepRewardTests
{
    private static readonly int[] ChestSlots = [367, 374, 375, 419];
    private const ulong FullWord = (1UL << 40) - 1;

    internal static MaterialField Field(int world = 8, int room = 0, IEnumerable<int>? opened = null,
        int missingSlot = -1, bool stale = false, bool full = false)
    {
        const uint tick = 10000;
        var snapshot = new TrainerSnapshot { Connected = true, Status = 1, ProtocolVersion = BridgeProtocol.Version, SceneReady = true };
        void Set(int slot, double value)
        {
            snapshot.Values[slot] = value;
            snapshot.Valid[slot / 64] |= 1UL << (slot % 64);
            snapshot.Supported[slot / 64] |= 1UL << (slot % 64);
        }
        Set(GameplayState.PublicationTickSlot, stale ? tick - 3000 : tick);
        Set(66, world);
        Set(67, room);
        var masks = new ulong[4];
        if (full) Array.Fill(masks, FullWord);
        foreach (var index in opened ?? []) masks[index / 40] |= 1UL << (index % 40);
        for (int i = 0; i < ChestSlots.Length; ++i)
            if (ChestSlots[i] != missingSlot) Set(ChestSlots[i], masks[i]);
        return MaterialField.FromSnapshot(snapshot, tick);
    }

    public static async Task RunAsync(IReadOnlyList<FeatureDefinition> features, Action<bool, string> check)
    {
        var now = DateTimeOffset.UnixEpoch;
        var map = new FeatureMap(features);
        var def = EffectCatalog.Find("chest-sweep")!;
        check(def is { Cost: 400, Category: RewardCategory.Help } && !def.IsTimed
            && def.AllowedRoles == (EffectPlayerRoles.Sora | EffectPlayerRoles.Roxas), "read-only material chest assignment for Sora and Roxas");

        (FakeGame game, FakeSink sink, EffectEngine engine, TwitchSettings settings) Plan(MaterialField field, RewardLanguage language)
        {
            var game = new FakeGame(features) { MaterialField = field };
            var settings = new TwitchSettings { Language = language };
            var sink = new FakeSink();
            var engine = new EffectEngine(game, map, EffectCatalog.All, k => RewardResolver.Options(EffectCatalog.Find(k)!, settings),
                () => RewardResolver.Engine(settings), sink, _ => {}, _ => Task.CompletedTask);
            engine.Submit(new("sweep", "chest-sweep", "Viewer", "", now));
            return (game, sink, engine, settings);
        }

        foreach (var language in new[] { RewardLanguage.German, RewardLanguage.English })
        {
            bool de = language == RewardLanguage.German;
            var h = Plan(Field(opened: [136]), language);
            h.game.Gameplay = new(true, de ? PlayerRole.Sora : PlayerRole.Roxas, GameplayBlockers.None);
            await h.engine.TickAsync(now.AddSeconds(1));
            var detail = h.engine.RecentEvents.Single(e => e.Kind == EffectEventKind.Done).Detail!;
            var expected = de ? "Bambus-Hain · Öffne 1 Materialtruhe · Finstersplitter" : "Bamboo Grove · Open 1 material chest · Dark Shard";
            check(detail.EndsWith(expected, StringComparison.Ordinal) && h.sink.IsFulfilled("sweep") && h.game.Commands.Count == 0,
                "assignment uses only the unopened original item in the current room");
            var toast = RewardResolver.Overlay(h.engine, h.settings).Events.Single();
            check(toast.WrapText && toast.Text.EndsWith(detail, StringComparison.Ordinal), "completion details reach the wrapped overlay");
        }
        var elsewhere = Field(opened: [0, 136]);
        var otherRooms = MaterialChestChecklist.Targets(elsewhere);
        check(otherRooms.Count == 5 && otherRooms.All(r => r.Place.World == 8 && r.Place.Room != 0),
            "completed current room considers only remaining rooms in its own world");
        var grouped = MaterialChestChecklist.Targets(Field(world: 7))[0];
        check(grouped.Place.Key == "al00" && grouped.Assignment(default, true).Contains("2× Mithrilsplitter") &&
              grouped.Assignment(default, true).Contains("Öffne 5 Materialtruhen"), "duplicate contents are counted per room");
        foreach (var field in new[] { Field(full: true), Field(world: 11) })
        {
            var h = Plan(field, RewardLanguage.English);
            await h.engine.TickAsync(now.AddSeconds(1));
            check(h.sink.IsRefunded("sweep") && h.game.Commands.Count == 0, "verified empty or completed world refunds points");
        }
        foreach (var field in new[] { MaterialField.Offline, Field(stale: true), Field(missingSlot: 419), Field(world: 0) })
        {
            var h = Plan(field, RewardLanguage.German);
            await h.engine.TickAsync(now.AddSeconds(1));
            check(h.engine.PendingEffects.Count == 1, "incomplete or stale publication pauses assignment");
            await h.engine.TickAsync(now.AddSeconds(18));
            check(h.sink.IsRefunded("sweep") && h.game.Commands.Count == 0, "missing observation expires without a gameplay write");
        }
        var refreshed = Plan(Field(stale: true), RewardLanguage.German);
        await refreshed.engine.TickAsync(now.AddSeconds(1));
        refreshed.game.MaterialField = Field(world: 12, room: 3);
        await refreshed.engine.TickAsync(now.AddSeconds(4));
        check(refreshed.sink.IsFulfilled("sweep") && refreshed.engine.RecentEvents.Single(e => e.Kind == EffectEventKind.Done)
            .Detail!.Contains("Innenhof"), "latest world and room resolve a pending redemption");
    }
}
