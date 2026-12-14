using KH2Trainer.Core;
using KH2Trainer.Twitch;

internal static class MagicRewardTests
{
    private const uint Tick = 84000;
    private const long Token = 12345;
    private const long LargestToken = (1L << 52) - 1;
    private const int AllSpells = 0xfff;

    private static MagicPlanner Read(int mp = 50, int max = 100, int spells = AllSpells, int blocked = 0,
        int form = 0, bool roxas = false, bool map = false, float total = 0, float left = 0, long token = Token)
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
        Put(2,mp); Put(3,max); Put(23,left); Put(19,0); Put(501,0);
        long header = (uint)spells | ((long)blocked<<12) | ((long)mp<<18) | ((long)max<<26) |
            (total > 0 ? 1L<<34 : 0) | ((long)form<<35) | (roxas ? 1L<<39 : 0) | (map ? 1L<<40 : 0);
        Put(662,header); Put(663,total); Put(665,left);
        if (!roxas && form == 0 && !map && token != 0 && max != 0) Put(666,token);
        return MagicPlanner.FromSnapshot(frame, Tick) ??
            throw new InvalidDataException($"Invalid magic sample ({mp}/{max}, {left}/{total}, {form}, {roxas}, {spells}, {blocked}, {map}, {token}).");
    }

    internal static MagicPlanner Sample(bool charging = false) => charging
        ? Read(mp:0,total:3600,left:1800) : Read();

    private static void Publish(FakeGame game, MagicPlanner state)
    {
        game.Magic = state;
        game.Set("player.mp",state.Mp); game.Set("player.mp.max",state.Maximum);
        game.Set("player.mp.recharge",state.Remaining); game.Set("player.form.id",state.Form);
        game.Set("combat.command_challenge",0); game.Set("combat.fullmp",0);
    }

    internal static void SetUp(FakeGame game, bool charging = false) => Publish(game, Sample(charging));

    internal static async Task RunAsync(IReadOnlyList<FeatureDefinition> features, Action<bool,string> check)
    {
        var map = new FeatureMap(features);
        var now = DateTimeOffset.UnixEpoch;
        const string pulse = "magic.pulse";
        const string report = "spell-check";
        var languages = new[]{RewardLanguage.English, RewardLanguage.German};

        (FakeGame game, FakeSink sink, EffectEngine engine, TwitchSettings settings) Plan(
            string key, MagicPlanner? state, RewardLanguage lang, PlayerRole role = PlayerRole.Sora)
        {
            var game = new FakeGame(features) { Gameplay = new(true,role,GameplayBlockers.None) };
            if (state != null) Publish(game,state);
            var settings = new TwitchSettings { Language = lang };
            var sink = new FakeSink();
            var engine = new EffectEngine(game,map,EffectCatalog.All,k=>RewardResolver.Options(EffectCatalog.Find(k)!,settings),
                ()=>RewardResolver.Engine(settings),sink,_=>{},_=>Task.CompletedTask);
            // Viewer input must never choose the pulse, amount, spell or token.
            engine.Submit(new Redemption("magic", key, "Viewer", "2 9999999 -12", now));
            return (game,sink,engine,settings);
        }

        bool Paid(FakeSink sink) => sink.Fulfilled.Count==1 && sink.IsFulfilled("magic") && sink.Refunded.Count==0;
        bool Refunded(FakeSink sink) => sink.Refunded.Count==1 && sink.IsRefunded("magic") && sink.Fulfilled.Count==0;
        bool Pending(FakeSink sink, EffectEngine engine) => engine.PendingEffects.Count==1 && sink.Fulfilled.Count==0 && sink.Refunded.Count==0;
        bool Detail(EffectEngine engine,TwitchSettings settings,string key,string title,string text)
        {
            var toast = RewardResolver.Overlay(engine,settings).Events.Single();
            return engine.RecentEvents.Single(e=>e.Kind==EffectEventKind.Done).Detail == text &&
                toast.Key==key && toast.WrapText && toast.Text==$"Viewer: {title} · {text}";
        }
        foreach (var (key,action,en,de) in new[] {
            ("mp-gift",0,"MP Gift","MP-Spende"), ("mp-halving",1,"Half MP","Halbe MP"),
            ("charge-boost",2,"Charge Boost","Schnellladung") })
        {
            var d = EffectCatalog.Find(key)!;
            var expectedFeatures = new[]{"magic.planner",pulse,"combat.fullmp","combat.command_challenge"};
            string prefix = key+" pulse: ";
            check(d is { Group:"mp", MaxWaitSeconds:15, IsTimed:false, Amount:0, ChangesSaveData:false,
                AllowedRoles:EffectPlayerRoles.Sora } && d.Cost == (action==1 ? 500 : 200) &&
                d.Category == (action==1 ? RewardCategory.Harm : RewardCategory.Help) &&
                d.Features.Count == expectedFeatures.Length && expectedFeatures.All(d.Features.Contains),
                prefix+"temporary Sora command and dependency contract");
            bool charging = action==2;
            foreach (var lang in languages)
            {
                bool german = lang==RewardLanguage.German;
                var cases = action switch
                {
                    0 => new[] { Read(mp:0,max:1,token:1),Read(mp:1),Read(mp:50),Read(mp:69),Read(mp:70),Read(mp:71),Read(mp:99),Read(mp:254,max:255,token:LargestToken) },
                    1 => new[] { Read(mp:2),Read(mp:3),Read(mp:50),Read(mp:99),Read(mp:100),Read(mp:255,max:255,token:LargestToken) },
                    _ => new[] { Read(mp:0,total:3600,left:360),Read(mp:0,total:3600,left:360.25f),Sample(true),Read(mp:0,total:3600,left:3600,token:LargestToken) }
                };
                foreach (var state in cases)
                {
                    var h = Plan(key,state,lang);
                    await h.engine.TickAsync(now.AddSeconds(1));
                    var expected = action switch
                    {
                        0 => $"{state.Mp} → {Math.Min(state.Mp+30,state.Maximum)} MP",
                        1 => $"{state.Mp} → {state.Mp/2} MP",
                        _ => german ? "Restzeit halbiert" : "Remaining time halved"
                    };
                    check(Paid(h.sink) && h.game.Commands.Count==1 && h.game.Calls(pulse).Single()
                        .SequenceEqual(new double[]{state.PulseToken,action}), prefix+"single command uses observed token and fixed action");
                    check(state.PulseTip(action,german)==expected && Detail(h.engine,h.settings,key,german?de:en,expected),
                        prefix+"localized result and full wrapped overlay");
                }
                var refunds = action switch
                {
                    0 => new[]{Read(mp:100),Sample(true)},
                    1 => new[]{Read(mp:0),Read(mp:1),Sample(true)},
                    _ => new[]{Sample(),Read(mp:0,total:3600,left:0),Read(mp:0,total:3600,left:359.75f)}
                };
                foreach (var state in refunds.Append(Read(mp:0,max:0)))
                {
                    var h = Plan(key,state,lang);
                    await h.engine.TickAsync(now.AddSeconds(1));
                    check(Refunded(h.sink) && h.engine.PendingEffects.Count==0 && h.game.Commands.Count==0,
                        prefix+"unusable gauge or ineffectual request refunds immediately");
                }
                foreach (var gate in new[]{"unavailable","form","map","missing token","keep full","magic lock","menu"})
                {
                    var initial = gate switch
                    {
                        "unavailable" => null,
                        "form" => Read(form:1,token:0),
                        "map" => Read(map:true,token:0),
                        "missing token" => charging ? Read(mp:0,total:3600,left:1800,token:0) : Read(token:0),
                        _ => Sample(charging)
                    };
                    var h = Plan(key,initial,lang);
                    if (gate=="keep full") h.game.Set("combat.fullmp",1);
                    if (gate=="magic lock")
                    {
                        h.game.Set("combat.command_challenge",2);
                        h.game.SetManualChallenge(CommandChallengeMode.Magic);
                    }
                    if (gate=="menu") h.game.Gameplay = new(true,PlayerRole.Sora,GameplayBlockers.Menu);
                    await h.engine.TickAsync(now.AddSeconds(1));
                    check(Pending(h.sink,h.engine) && h.game.Commands.Count==0, prefix+"wait without writing during "+gate);
                    var current = charging ? Read(mp:0,total:3600,left:1200,token:91) : Read(mp:43,token:91);
                    h.game.Gameplay = new(true,PlayerRole.Sora,GameplayBlockers.None);
                    h.game.SetManualChallenge(CommandChallengeMode.Off);
                    Publish(h.game,current);
                    h.settings.Language = german ? RewardLanguage.English : RewardLanguage.German;
                    await h.engine.TickAsync(now.AddSeconds(2));
                    check(Paid(h.sink) && h.game.Commands.Count==1 &&
                        h.game.Calls(pulse).Single().SequenceEqual(new double[]{91,action}) &&
                        Detail(h.engine,h.settings,key,german?en:de,current.PulseTip(action,!german)),
                        prefix+"use fresh observed token, amount and language once ready");
                }
                foreach (var role in new[]{PlayerRole.Sora,PlayerRole.Roxas,PlayerRole.Mickey})
                {
                    var h = Plan(key,role == PlayerRole.Sora ? null : Sample(charging),lang,role);
                    await h.engine.TickAsync(now.AddSeconds(1));
                    await h.engine.TickAsync(now.AddSeconds(17));
                    check(Refunded(h.sink) && h.game.Commands.Count==0 && h.engine.PendingEffects.Count==0,
                        prefix+"timeout and other roles do not pulse");
                }
                foreach (bool rejected in new[]{false,true})
                {
                    var h = Plan(key,Sample(charging),lang);
                    if (rejected) h.game.Reject = (id,_)=>id==pulse;
                    else h.game.AfterExecute = (id,_)=>{ if (id==pulse) throw new IOException("Acknowledgment lost"); };
                    await h.engine.TickAsync(now.AddSeconds(1));
                    h.game.Reject = null;
                    h.game.AfterExecute = null;
                    await h.engine.TickAsync(now.AddSeconds(2));
                    await h.engine.TickAsync(now.AddSeconds(17));
                    check(Refunded(h.sink) && h.game.Commands.Count==1 && h.game.Count(pulse)==1 &&
                        h.engine.PendingEffects.Count==0 && h.engine.RecentEvents.All(e=>e.Kind!=EffectEventKind.Done),
                        prefix+"a rejection or ambiguous delivery never replays");
                }
            }
        }

        string label = "spell-check report: ";
        var definition = EffectCatalog.Find(report)!;
        check(definition is { Cost:300, MaxWaitSeconds:15, IsTimed:false, Amount:0, ChangesSaveData:false,
            Category:RewardCategory.Help } && definition.AllowedRoles == (EffectPlayerRoles.Sora | EffectPlayerRoles.Roxas)
            && definition.Features.SequenceEqual(new[]{"magic.planner"}), label+"read-only Sora and Roxas help");
        foreach (var lang in languages)
        {
            bool de = lang==RewardLanguage.German;
            foreach (var (roxas,form) in new[]{(false,0),(false,1),(false,2),(false,3),(false,4),(false,5),(false,6),(true,0),(true,10)})
            foreach (int spells in new[]{1,2<<2,3<<4,1<<6,2<<8,3<<10,AllSpells})
            {
                bool charging = spells == AllSpells;
                var state = Read(mp:charging ? 0 : 50, spells:spells, form:form, roxas:roxas, blocked:charging?55:0,
                    total:charging?3600:0, left:charging?1234.5f:0, token:0);
                var h = Plan(report,state,lang,roxas?PlayerRole.Roxas:PlayerRole.Sora);
                await h.engine.TickAsync(now.AddSeconds(1));
                check(Paid(h.sink) && h.game.Commands.Count==0 && h.engine.PendingEffects.Count==0,
                    label+"report learned spells across forms without any commands");
                check(Detail(h.engine,h.settings,report,de?"Magie-Check":"Spell Check",state.Tip(de)),
                    label+"localized spell names and MP state reach OBS");
            }
            foreach (var (state,status) in new[]{
                (Read(map:true,spells:1,token:0), de?"Magie hier gesperrt":"Magic blocked here"),
                (Read(mp:0,max:0,spells:1,token:0), de?"Keine MP-Leiste":"No MP gauge"),
                (Read(mp:0,total:3600,left:0,spells:1,token:0), de?"Aufladung · 0% übrig":"Charging · 0% left"),
                (Read(mp:0,total:3600,left:359.75f,spells:1,token:0), de?"Aufladung · 9% übrig":"Charging · 9% left") })
            {
                var h = Plan(report,state,lang);
                await h.engine.TickAsync(now.AddSeconds(1));
                string expected = status + (de ? " · Feuer" : " · Fire");
                check(Paid(h.sink) && h.game.Commands.Count==0 &&
                    Detail(h.engine,h.settings,report,de?"Magie-Check":"Spell Check",expected),
                    label+"report blocked areas, absent gauge and exact charge percentage without a token");
            }
            foreach (bool roxas in new[]{false,true})
            {
                var h = Plan(report,Read(spells:0,roxas:roxas,token:0),lang,roxas?PlayerRole.Roxas:PlayerRole.Sora);
                await h.engine.TickAsync(now.AddSeconds(1));
                check(Refunded(h.sink) && h.game.Commands.Count==0,
                    label+"no learned spells refunds immediately");
            }
            foreach (bool mismatch in new[]{false,true})
            {
                var h = Plan(report,mismatch ? Read(roxas:true,token:0) : null,lang);
                await h.engine.TickAsync(now.AddSeconds(1));
                check(Pending(h.sink,h.engine) && h.game.Commands.Count==0,
                    label+"missing or mismatched observation waits");
                Publish(h.game,Sample());
                h.settings.Language = de ? RewardLanguage.English : RewardLanguage.German;
                await h.engine.TickAsync(now.AddSeconds(2));
                check(Paid(h.sink) && h.game.Commands.Count==0 &&
                    Detail(h.engine,h.settings,report,de?"Spell Check":"Magie-Check",Sample().Tip(!de)),
                    label+"matching observation and current language on fulfillment");
            }
            foreach (var role in new[]{PlayerRole.Sora,PlayerRole.Mickey})
            {
                var h = Plan(report,role==PlayerRole.Sora ? null : Sample(),lang,role);
                await h.engine.TickAsync(now.AddSeconds(1));
                await h.engine.TickAsync(now.AddSeconds(17));
                check(Refunded(h.sink) && h.game.Commands.Count==0 && h.engine.PendingEffects.Count==0,
                    label+"timeout or rescue role refunds");
            }
        }
    }
}
