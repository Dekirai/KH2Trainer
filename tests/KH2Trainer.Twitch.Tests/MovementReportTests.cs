using KH2Trainer.Core;
using KH2Trainer.Twitch;

internal static class MovementReportTests
{
    private const uint Tick = 84000;

    private static TrainerSnapshot Frame(bool roxas, int jump, int special, int form,
        bool permitted, bool blocked, float basis)
    {
        var frame = new TrainerSnapshot
        {
            Connected = true, Status = 1, ProtocolVersion = BridgeProtocol.Version, SceneReady = true
        };
        void Put(int slot, double value)
        {
            frame.Supported[slot/64] |= 1UL<<(slot%64);
            frame.Valid[slot/64] |= 1UL<<(slot%64);
            frame.Values[slot] = value;
        }
        Put(GameplayState.PublicationTickSlot, Tick);
        Put(GameplayState.KnownSlot,1); Put(GameplayState.RoleSlot,(int)(roxas ? PlayerRole.Roxas : PlayerRole.Sora));
        Put(GameplayState.BlockersSlot,0); Put(GameplayState.ControllableSlot,1);
        int effectiveJump = special == 0 ? jump : 5;
        bool table = permitted && !blocked && effectiveJump > 0;
        int word = jump | (2<<3) | (3<<6) | (4<<9) | (1<<12) | (special<<15) | (form<<17)
            | (roxas ? 1<<21 : 0) | (table ? 3<<22 : 0) | (permitted ? 1<<24 : 0) | (blocked ? 1<<25 : 0);
        Put(597,word); Put(598,basis);
        int[] heights = [0,235,310,385,585,585];
        Put(599,table ? heights[effectiveJump] : basis);
        return frame;
    }

    private static MovementGrowth Read(TrainerSnapshot frame) => MovementGrowth.FromSnapshot(frame, Tick)
        ?? throw new InvalidDataException("Invalid movement report fixture.");
    internal static MovementGrowth Sample() => Read(Frame(false,1,0,0,true,false,160));

    private static MovementTraining? TrainingFrame(int form, int level, int exp, int mask=511, bool blocked=false,
        int? observedForm=null, bool roxas=false)
    {
        var frame = Frame(roxas,1,0,observedForm ?? form,true,false,160);
        void Put(int slot, ulong value)
        {
            frame.Supported[slot/64] |= 1UL<<(slot%64);
            frame.Valid[slot/64] |= 1UL<<(slot%64);
            frame.Values[slot] = value;
        }
        Put(22,0);
        ulong header = (ulong)(mask | form<<9 | (blocked ? 0 : 4096))<<39;
        ulong[] words = [header,header];
        for (int id=0; id<6; id++)
        {
            if ((mask & (id == 0 ? 15 : 1<<(id+3))) == 0) continue;
            ulong progress = id==form ? (ulong)(level | (exp<<3)) : 1UL;
            words[id/3] |= progress << (13*(id%3));
        }
        Put(171,words[0]); Put(172,words[1]);
        return MovementTraining.FromSnapshot(frame, Tick);
    }

    internal static MovementTraining Goal() => TrainingFrame(1,1,0)
        ?? throw new InvalidDataException("Missing synthetic Valor training observation.");

    internal static async Task RunAsync(IReadOnlyList<FeatureDefinition> features, Action<bool,string> check)
    {
        var map = new FeatureMap(features);
        var now = DateTimeOffset.UnixEpoch;
        foreach (var key in new[] { "movement-ranks", "jump-check" })
        {
            var definition = EffectCatalog.Find(key)!;
            check(definition is { Cost:300, MaxWaitSeconds:15, IsTimed:false, Amount:0, ChangesSaveData:false,
                Category:RewardCategory.Help } && definition.AllowedRoles == (EffectPlayerRoles.Sora | EffectPlayerRoles.Roxas)
                && definition.Features.SequenceEqual(new[]{"movement.growth"}),
                key+" report: read-only help for Sora and Roxas");

            (FakeGame game, FakeSink sink, EffectEngine engine, TwitchSettings settings) Plan(
                MovementGrowth? sample, PlayerRole role, RewardLanguage language)
            {
                var game = new FakeGame(features) { Growth = sample, Gameplay = new(true,role,GameplayBlockers.None) };
                var settings = new TwitchSettings { Language = language };
                var sink = new FakeSink();
                var engine = new EffectEngine(game,map,EffectCatalog.All,k=>RewardResolver.Options(EffectCatalog.Find(k)!,settings),
                    ()=>RewardResolver.Engine(settings),sink,_=>{},_=>Task.CompletedTask);
                engine.Submit(new Redemption("report",key,"Viewer","999999",now));
                return (game,sink,engine,settings);
            }

            foreach (var lang in new[] { RewardLanguage.German, RewardLanguage.English })
            {
                bool de = lang==RewardLanguage.German;
                string title = key=="jump-check" ? de ? "Sprung-Check" : "Jump Check" : de ? "Bewegungsstufen" : "Movement Ranks";
                foreach (bool roxas in new[] { false, true })
                foreach (var (jump,special,permit,block,basis) in new[]
                {
                    (0,0,true,false,0f), (1,0,true,false,160f), (2,0,true,false,1000f),
                    (3,0,false,false,177.5f), (4,0,true,true,234.5f),
                    (0,1,true,false,160f), (4,2,true,false,234.5f), (1,3,true,true,174f)
                })
                {
                    int form = special==0 ? 0 : roxas ? 10 : 6;
                    var state = Read(Frame(roxas,jump,special,form,permit,block,basis));
                    var h = Plan(null,roxas ? PlayerRole.Roxas : PlayerRole.Sora,lang);
                    h.game.Growth = state;
                    var effective = special==0 ? jump : 5;
                    string ranks = special==0 ? MovementGrowth.Describe(jump,2,3,4,1,false,de)
                        : MovementGrowth.Describe(5,5,5,5,5,true,de);
                    string target = MovementGrowth.DescribeJump(effective,permit && !block && effective>0,basis,de);
                    string expected = key=="jump-check" ? target : ranks;
                    await h.engine.TickAsync(now.AddSeconds(1));
                    check(h.sink.Fulfilled.Count==1 && h.sink.Refunded.Count==0 && h.game.Commands.Count==0 &&
                        h.engine.RecentEvents.Single(e=>e.Kind==EffectEventKind.Done).Detail == expected,
                        key+" report: role, special ranks and selected height without commands");
                    var toast = RewardResolver.Overlay(h.engine,h.settings).Events.Single();
                    check(toast.Key==key && toast.WrapText && toast.Text==$"Viewer: {title} · {expected}",
                        key+" report: full localized forecast in OBS");
                }

                foreach (bool mismatch in new[]{ false, true })
                {
                    var h = Plan(mismatch ? Read(Frame(true,1,0,0,true,false,160)) : null,PlayerRole.Sora,lang);
                    await h.engine.TickAsync(now.AddSeconds(1));
                    check(h.engine.PendingEffects.Count==1 && h.sink.Fulfilled.Count==0 && h.game.Commands.Count==0,
                        key+" report: missing or mismatched observation waits");
                    h.game.Growth = Sample();
                    h.settings.Language = de ? RewardLanguage.English : RewardLanguage.German;
                    await h.engine.TickAsync(now.AddSeconds(2));
                    var result = key=="jump-check" ? Sample().JumpTip(!de) : Sample().Tip(!de);
                    check(h.sink.IsFulfilled("report") && h.engine.PendingEffects.Count==0 && h.game.Commands.Count==0 &&
                        RewardResolver.Overlay(h.engine,h.settings).Events.Single().Text.EndsWith(result,StringComparison.Ordinal),
                        key+" report: fresh observation and current language at fulfillment");
                }
                foreach (var role in new[]{ PlayerRole.Sora,PlayerRole.Mickey })
                {
                    var h=Plan(role == PlayerRole.Mickey ? Sample() : null,role,lang);
                    await h.engine.TickAsync(now.AddSeconds(1));
                    await h.engine.TickAsync(now.AddSeconds(18));
                    check(h.sink.Refunded.Count==1 && h.sink.Fulfilled.Count==0 && h.engine.PendingEffects.Count==0 &&
                        h.game.Commands.Count==0 && RewardResolver.Overlay(h.engine,h.settings).Events.Count==0,
                        key+" report: timeout or rescue role refunds without announcing");
                }
            }
        }

        const string goalKey="growth-goal";
        var goal = EffectCatalog.Find(goalKey)!;
        check(goal is { Cost:300, MaxWaitSeconds:15, IsTimed:false, Amount:0, ChangesSaveData:false,
            Category:RewardCategory.Help, AllowedRoles:EffectPlayerRoles.Sora }
            && goal.Features.SequenceEqual(new[]{"movement.growth","form.training"}),
            "growth goal: Sora only with both observation families");
        (FakeGame game, FakeSink sink, EffectEngine engine, TwitchSettings settings) PlanGoal(
            MovementTraining? progress, RewardLanguage language, PlayerRole role=PlayerRole.Sora)
        {
            var game = new FakeGame(features) { GrowthGoal=progress, Gameplay=new(true,role,GameplayBlockers.None) };
            var settings = new TwitchSettings { Language = language };
            var sink = new FakeSink();
            var engine = new EffectEngine(game,map,EffectCatalog.All,k=>RewardResolver.Options(EffectCatalog.Find(k)!,settings),
                ()=>RewardResolver.Engine(settings),sink,_=>{},_=>Task.CompletedTask);
            engine.Submit(new Redemption("goal",goalKey,"Viewer","5",now));
            return (game,sink,engine,settings);
        }

        check(TrainingFrame(1,1,0,observedForm:2)==null && TrainingFrame(0,1,0,roxas:true)==null &&
            TrainingFrame(0,1,0,observedForm:6)==null,
            "growth goal: inconsistent active form or Roxas has no observation");
        foreach (var language in new[] { RewardLanguage.German, RewardLanguage.English })
        {
            bool de = language == RewardLanguage.German;
            for (int form=1; form<=5; form++)
            for (int level=1; level<=6; level++)
            foreach (int exp in new[]{0,FormTraining.Requirement(form,level)-1})
            {
                int target = level<=2 ? 3 : level<=4 ? 5 : 7;
                int left = FormTraining.Requirement(form,level)-exp;
                if (level%2==1) left += FormTraining.Requirement(form,level+1);
                var h = PlanGoal(TrainingFrame(form,level,exp),language);
                await h.engine.TickAsync(now.AddSeconds(1));
                string expected = MovementTraining.Describe(form,target,left,de);
                check(h.sink.Fulfilled.Count==1 && h.sink.Refunded.Count==0 && h.game.Commands.Count==0 &&
                    h.engine.RecentEvents.Single(e=>e.Kind==EffectEventKind.Done).Detail == expected,
                    "growth goal: active form and one or two EXP thresholds without writes");
                var toast = RewardResolver.Overlay(h.engine,h.settings).Events.Single();
                check(toast.Key==goalKey && toast.WrapText &&
                    toast.Text==$"Viewer: {(de ? "Bewegungsziel" : "Growth Goal")} · {expected}",
                    "growth goal: localized target and full movement reward in OBS");
            }
            foreach (var unavailable in new[] { TrainingFrame(0,1,0), TrainingFrame(6,1,0), TrainingFrame(6,1,0,observedForm:0),
                TrainingFrame(5,7,0), TrainingFrame(1,3,0,mask:31), TrainingFrame(1,1,0,blocked:true) })
            {
                var h = PlanGoal(unavailable,language);
                await h.engine.TickAsync(now.AddSeconds(1));
                check(h.sink.Refunded.Count==1 && h.sink.Fulfilled.Count==0 && h.engine.PendingEffects.Count==0 &&
                    h.game.Commands.Count==0 && RewardResolver.Overlay(h.engine,h.settings).Events.Count==0,
                    "growth goal: no normal active form, capped or blocked refunds with no fallback");
            }
            var waiting=PlanGoal(TrainingFrame(1,1,0,observedForm:3),language);
            await waiting.engine.TickAsync(now.AddSeconds(1));
            check(waiting.engine.PendingEffects.Count==1 && waiting.game.Commands.Count==0,
                "growth goal: wait for a consistent observation");
            waiting.game.GrowthGoal=Goal();
            await waiting.engine.TickAsync(now.AddSeconds(2));
            string detail = de ? "Helden-Form Lv. 3 · noch 240 EXP · Sportsfreund LV. 1" : "Valor Form Lv. 3 · 240 EXP left · High Jump LV1";
            check(waiting.sink.IsFulfilled("goal") && waiting.game.Commands.Count==0 &&
                waiting.engine.RecentEvents.Single(e=>e.Kind==EffectEventKind.Done).Detail==detail,
                "growth goal: a new matching active form fulfills the request");
            var unavailableRole=PlanGoal(Goal(),language,PlayerRole.Roxas);
            await unavailableRole.engine.TickAsync(now.AddSeconds(1));
            await unavailableRole.engine.TickAsync(now.AddSeconds(18));
            check(unavailableRole.sink.IsRefunded("goal") && unavailableRole.game.Commands.Count==0,
                "growth goal: Roxas never gets a Sora recommendation");
        }
    }
}
