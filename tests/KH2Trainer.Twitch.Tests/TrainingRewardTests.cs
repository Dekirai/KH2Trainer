using KH2Trainer.Core;
using KH2Trainer.Twitch;

internal static class TrainingRewardTests
{
    internal static TrainingState? Frame(int mask = 511, int active = 5, int level = 2, int exp = 3,
        bool blocked = false, bool held = false, int broken = -1, bool stale = false)
    {
        const uint tick = 13000;
        var s = new TrainerSnapshot { Connected = true, Status = 1, ProtocolVersion = BridgeProtocol.Version, SceneReady = true };
        void Put(int slot, double value)
        {
            if (slot == broken) return;
            s.Valid[slot/64] |= 1UL<<(slot%64);
            s.Supported[slot/64] |= 1UL<<(slot%64);
            s.Values[slot] = value;
        }
        Put(463, stale ? tick-1001 : tick);
        Put(22, held ? 1 : 0);
        ulong header = (ulong)(mask | active<<9 | (blocked?0:4096))<<39;
        ulong[] words = [header,header];
        for (int i=0;i<6;i++) if ((mask & (i==0 ? 15 : 1<<(i+3)))!=0)
            words[i/3] |= (ulong)(level | ((i==active?exp:0)<<3)) << (13*(i%3));
        Put(171,words[0]); Put(172,words[1]);
        if (broken == 1) s.Values[171] = double.NaN;
        if (broken == 2) s.Values[172] += 1UL<<39;
        if (broken == 3) s.Values[172] += 0.5;
        if (broken == 4) s.Values[22] = 2;
        return TrainingState.FromSnapshot(s, tick);
    }
    public static async Task RunAsync(IReadOnlyList<FeatureDefinition> features, Action<bool,string> check)
    {
        var now = DateTimeOffset.UnixEpoch;
        var map = new FeatureMap(features);
        for (int mask=0;mask<=511;mask++)
        {
            var value = Frame(mask)!.Value;
            int forms = Enumerable.Range(4,5).Count(i => (mask & 1<<i)!=0);
            int charms = Enumerable.Range(0,4).Count(i => (mask & 1<<i)!=0);
            check(value.DriveCap == forms+2 && value.SummonCap == (charms == 4 ? 7 : charms+2), "form and summon level limits");
        }
        for (int i=0;i<6;i++) for (int level=1;level<7;level++)
        {
            var value = Frame(active:i,level:level,exp:FormTraining.Requirement(i,level)-1)!.Value;
            check(value.Get(i).Remaining == 1 && Frame(active:i,level:level,exp:FormTraining.Requirement(i,level)) == null,
                "every exact EXP transition rejects ambiguous progress");
        }
        foreach(int slot in new[]{1,2,3,4,22,171,172,463})
            check(Frame(broken:slot)==null, "invalid, missing or mismatched word");
        check(Frame(stale:true)==null && Frame(active:7)==null,"stale or invalid route");
        (FakeGame game, FakeSink sink, EffectEngine engine, TwitchSettings settings) Plan(TrainingState? state, bool de=true)
        {
            var game = new FakeGame(features) { Training=state };
            var settings = new TwitchSettings { Language = de ? RewardLanguage.German : RewardLanguage.English };
            var sink = new FakeSink();
            var engine = new EffectEngine(game,map,EffectCatalog.All,k=>RewardResolver.Options(EffectCatalog.Find(k)!,settings),
                ()=>RewardResolver.Engine(settings),sink,_=>{},_=>Task.CompletedTask);
            engine.Submit(new("train","drive-training","Viewer","",now));
            return (game,sink,engine,settings);
        }
        foreach(bool de in new[]{true,false})
        for(int i=0;i<6;++i)
        {
            var h = Plan(Frame(active:i),de);
            await h.engine.TickAsync(now.AddSeconds(1));
            var detail = h.engine.RecentEvents.Single(e=>e.Kind==EffectEventKind.Done).Detail!;
            var toast = RewardResolver.Overlay(h.engine,h.settings).Events.Single();
            check(h.sink.IsFulfilled("train") && detail.Contains(h.game.Training!.Value.Get(i).Assignment(de)) &&
                toast.WrapText && toast.Text.EndsWith(detail,StringComparison.Ordinal) && h.game.Commands.Count==0,
                "prefer active route and show localized next ability without executing a command");
        }
        foreach(var state in new[]{Frame(mask:0),Frame(mask:1,held:true,active:0),Frame(mask:16,level:3),Frame(level:7,exp:0)})
        {
            var h=Plan(state);
            await h.engine.TickAsync(now.AddSeconds(1));
            check(h.sink.IsRefunded("train") && h.game.Commands.Count==0,"no available training route refunds");
        }
        foreach(var state in new[]{Frame(mask:17,held:true,active:0),Frame(mask:16,active:5)})
        {
            var h=Plan(state);
            await h.engine.TickAsync(now.AddSeconds(1));
            check(h.sink.IsFulfilled("train") && h.engine.RecentEvents.Last(e=>e.Kind==EffectEventKind.Done).Detail!.Contains("Helden-Form"),
                "skip locked Final and frozen summon timer");
        }
        foreach(var state in new[]{Frame(stale:true),Frame(blocked:true)})
        {
            var h=Plan(state);
            await h.engine.TickAsync(now.AddSeconds(1));
            check(h.engine.PendingEffects.Count==1,"wait for verified experience eligibility");
            await h.engine.TickAsync(now.AddSeconds(18));
            check(h.sink.IsRefunded("train") && h.game.Commands.Count==0,"timeout refunds pending challenge");
        }
    }
}
