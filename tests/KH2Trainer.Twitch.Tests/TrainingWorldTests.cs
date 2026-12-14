using KH2Trainer.Core;
using KH2Trainer.Twitch;

internal static class TrainingWorldTests
{
    internal static WorldLevelField? Field(int world = 8, int room = 2, int active = 9, bool fixedLevel = false,
        uint flags = 1, int sora = 9, int evidence = 0, Action<TrainerSnapshot>? change = null)
    {
        const uint now = 10000;
        var s = new TrainerSnapshot { Connected = true, Status = 1, ProtocolVersion = BridgeProtocol.Version, SceneReady = true };
        void Set(int slot, double value)
        {
            s.Values[slot] = value;
            s.Valid[slot / 64] |= 1UL << (slot % 64);
            s.Supported[slot / 64] |= 1UL << (slot % 64);
        }
        Set(GameplayState.PublicationTickSlot, now);
        Set(GameplayState.KnownSlot, 1); Set(GameplayState.RoleSlot, (int)PlayerRole.Sora);
        Set(GameplayState.BlockersSlot, 0); Set(GameplayState.ControllableSlot, 1);
        Set(40, sora); Set(47, 0); Set(81, LevelRoutes.Steps[sora - 1].Total);
        Set(66, world); Set(67, room);
        Set(1015, flags | ((ulong)active << 21) | (fixedLevel ? 1UL << 28 : 0)
            | ((ulong)world << 29) | ((ulong)room << 34));
        if (evidence > 0)
        {
            int k = MaterialChestChecklist.Rooms(evidence)[0].Chests[0].MaskIndex;
            int[] slots = [367,374,375,419];
            for (int i = 0; i < slots.Length; ++i) Set(slots[i], i == k / 40 ? 1UL << (k % 40) : 0);
        }
        change?.Invoke(s);
        return WorldLevelField.FromSnapshot(s, now);
    }

    public static async Task RunAsync(IReadOnlyList<FeatureDefinition> features, Action<bool, string> check)
    {
        var now = DateTimeOffset.UnixEpoch;
        var map = new FeatureMap(features);
        var def = EffectCatalog.Find("training-world")!;
        check(def is {Cost: 300, Category: RewardCategory.Help, AllowedRoles: EffectPlayerRoles.Sora} && !def.IsTimed,
            "read-only world suggestion for Sora");
        check(WorldLevels.Places.Count == 13 && WorldLevels.Places.All(p => p.World is not (0 or 1 or 3 or 9 or 11 or 15)),
            "training worlds exclude minigames, map and non-field entries");
        check(WorldLevels.BaseXp(1)==4 && WorldLevels.BaseXp(49)==381 && Enumerable.Range(50,50).All(i => WorldLevels.BaseXp(i) == 400),
            "LVPM starts at four and plateaus at 400");
        var rows = Field()!.Compare().ToArray();
        check(rows.Select(r => r.Level).SequenceEqual([1,7,12,15,21,9,25,17,18,23,19,27,49]),
            "first BTLV row includes fallback in Twilight Town");
        var raised = Field(active:34, flags:0x11, sora:34)!;
        check(raised.Compare().Select(r => r.Level).SequenceEqual([6,11,35,38,37,34,40,33,33,38,36,33,49]),
            "row four raises regular levels additively");
        check(Field(world:2, active:1, flags:1U<<20, sora:1)!.Nearest()?.Place.World == 2, "highest BTLV bit works");
        check(Field(world:2, active:1, flags:0, sora:1)!.Nearest() == null, "forced fallback one is no training evidence");
        check(Field(world:8, active:99, fixedLevel:true) is {Active:99, Regular:9, Fixed:true} fixedStage && fixedStage.Nearest()==null,
            "fixed stage stays distinct from ordinary world and cannot recommend itself");
        check(Field(active:9, flags:0x11, sora:34) is {Active:9, Regular:34} pending && pending.Nearest()==null,
            "changed flag can precede a level refresh and excludes same-world advice");
        check(Field(world:8,active:99,fixedLevel:true,sora:12,evidence:5)!.Nearest()?.Place.World==5,
            "another world with an opened original material chest remains a conditional candidate");
        check(Field(sora:12)!.Nearest()?.Place.World==8 && Field(sora:12,evidence:5)!.Nearest()?.Place.World==5,
            "an exact level alone cannot imply access");
        check(Field(sora:8,evidence:4)!.Nearest()?.Place.World==8, "current world wins equal distance");
        check(Field(sora:14)!.Nearest()!=null && Field(sora:15)!.Nearest()==null, "five-level training boundary");
        check(Field(sora:12,evidence:5,change:s=>s.Valid[419/64]&=~(1UL<<(419%64)))!.Nearest()?.Place.World==8,
            "incomplete chest evidence cannot add a candidate");
        check(Field(world:11,active:1,sora:12,evidence:5)!.Nearest()==null && Field(world:9,active:1,sora:12,evidence:5)!.Nearest()==null,
            "Atlantica and Hundred Acre Wood cannot start a recommendation");
        check(Field(flags:0x1ffdff)==null && Field(flags:1u<<9)==null && Field(world:15)==null &&
            Field(active:100)==null && Field(active:0)==null, "bad projected level, unknown row and invalid source rejected");
        foreach (var invalid in new Action<TrainerSnapshot>[]
        {
            s=>s.Values[GameplayState.PublicationTickSlot]-=1001, s=>s.Values[1015]+=0.5, s=>s.Values[1015]=-1,
            s=>s.Values[1015]=1UL<<40, s=>s.Values[1015]=double.NaN, s=>s.Values[1015]=double.PositiveInfinity,
            s=>s.Values[66]=4, s=>s.Values[67]=7, s=>s.Valid[1015/64]&=~(1UL<<(1015%64)),
            s=>s.Supported[1015/64]&=~(1UL<<(1015%64)),s=>s.Values[GameplayState.RoleSlot]=(int)PlayerRole.Mickey
        }) check(Field(change:invalid)==null, "incomplete, stale or inconsistent observation withheld");

        (FakeGame game, FakeSink sink, EffectEngine engine, TwitchSettings settings) Plan(WorldLevelField? data, RewardLanguage lang)
        {
            var game = new FakeGame(features) { WorldLevels = data };
            var settings = new TwitchSettings { Language = lang };
            var sink = new FakeSink();
            var engine = new EffectEngine(game, map, EffectCatalog.All, k => RewardResolver.Options(EffectCatalog.Find(k)!, settings),
                () => RewardResolver.Engine(settings), sink, _ => {}, _ => Task.CompletedTask);
            engine.Submit(new("w", "training-world", "Viewer", "", now));
            return (game, sink, engine, settings);
        }
        foreach (var entry in rows)
        foreach (var lang in new[] { RewardLanguage.German, RewardLanguage.English })
        {
            var p=entry.Place;
            var data=Field(p.World,p.Room,entry.Level,flags:p.World==2 ? 1U<<20 : 1U, sora:entry.Level);
            var h=Plan(data,lang);
            await h.engine.TickAsync(now.AddSeconds(1));
            var detail=h.engine.RecentEvents.Single(e=>e.Kind==EffectEventKind.Done).Detail!;
            var toast=RewardResolver.Overlay(h.engine,h.settings).Events.Single();
            bool de=lang==RewardLanguage.German;
            check(h.sink.IsFulfilled("w") && h.game.Commands.Count==0 && detail==entry.Tip(de) &&
                detail.Contains(de?"Zugang":"Access") && detail.Contains(p.Name(de)) && toast.WrapText && toast.Text.EndsWith(detail,StringComparison.Ordinal),
                "conditional room, level and access warning on both overlays, no warp");
        }
        foreach (var invalid in new[] { null, Field(sora:99), Field(sora:31), Field(active:99,fixedLevel:true),
            Field(world:11,active:1), Field(change:s=>s.Values[81]=0) })
        {
            var h=Plan(invalid,RewardLanguage.English);
            await h.engine.TickAsync(now.AddSeconds(1));
            await h.engine.TickAsync(now.AddSeconds(17));
            check(h.sink.IsRefunded("w") && h.game.Commands.Count==0,"no trustworthy nearby field returns points");
        }
        var fresh=Plan(null,RewardLanguage.German);
        await fresh.engine.TickAsync(now.AddSeconds(1));
        fresh.game.WorldLevels=Field(sora:12,evidence:5);
        await fresh.engine.TickAsync(now.AddSeconds(3));
        check(fresh.sink.IsFulfilled("w") && fresh.engine.RecentEvents.Single(e=>e.Kind==EffectEventKind.Done).Detail!.Contains("Biestes"),
            "pending suggestion uses the refreshed observation");
    }
}
