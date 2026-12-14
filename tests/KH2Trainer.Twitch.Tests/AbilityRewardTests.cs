using KH2Trainer.Core;
using KH2Trainer.Twitch;

internal static class AbilityRewardTests
{
    // Negative IDs in this fixture denote enabled copies.
    private static AbilityLoadout Frame(int ap, bool roxas, int form, ulong ticket, params int[] ids)
    {
        const uint tick = 84000;
        var frame = new TrainerSnapshot { Connected = true, ProtocolVersion = BridgeProtocol.Version,
            Status = 1, SceneReady = true };
        void Put(int slot, double value)
        {
            frame.Supported[slot/64] |= 1UL<<(slot%64);
            frame.Valid[slot/64] |= 1UL<<(slot%64);
            frame.Values[slot] = value;
        }
        Put(GameplayState.PublicationTickSlot,tick);
        Put(GameplayState.KnownSlot,1); Put(GameplayState.RoleSlot,(int)(roxas ? PlayerRole.Roxas : PlayerRole.Sora));
        Put(GameplayState.BlockersSlot,0); Put(GameplayState.ControllableSlot,1);
        var words = new ulong[16];
        int used = 0;
        for (int i=0; i<ids.Length; i++)
        {
            if (ids[i]==0) continue;
            var ability = AbilityCatalog.ById(Math.Abs(ids[i]));
            if (ids[i]<0) used += ability.Cost;
            uint code = (uint)(ability.Code | (ids[i]<0 ? 256 : 0));
            words[i/5] |= (ulong)code << (9*(i%5));
        }
        ulong header = (uint)ap | ((ulong)(uint)Math.Min(ap,199) << 16) | ((ulong)(uint)used << 32)
            | ((ulong)(uint)form << 41) | (roxas ? 1UL<<44 : 0);
        Put(AbilityLoadout.Slot,header);
        for (int i=0;i<16;i++) Put(AbilityLoadout.Slot+1+i,words[i]);
        Put(AbilityLoadout.ActionSlot,ticket);
        return AbilityLoadout.FromSnapshot(frame,tick) ?? throw new InvalidDataException("Invalid ability reward fixture.");
    }
    internal static AbilityLoadout Sample() => Frame(10,false,0,1234,407);

    internal static async Task RunAsync(IReadOnlyList<FeatureDefinition> features, Action<bool,string> check)
    {
        const string inspect="ap-check", draw="support-draw", remote="support-id";
        var now = DateTimeOffset.UnixEpoch;
        var map = new FeatureMap(features);
        var read = EffectCatalog.Find(inspect)!;
        var write = EffectCatalog.Find(draw)!;
        check(read is { Cost:300, MaxWaitSeconds:15, IsTimed:false, ChangesSaveData:false, Category:RewardCategory.Help } &&
            read.AllowedRoles == (EffectPlayerRoles.Sora | EffectPlayerRoles.Roxas), "AP check: role and read-only contract");
        check(write is { Cost:2000, MaxWaitSeconds:5, Amount:0, IsTimed:false, ChangesSaveData:true,
            Category:RewardCategory.Help, AllowedRoles:EffectPlayerRoles.Sora }, "support draw: unscaled action contract");
        var old = new TwitchSettings();
        old.For("form-level-gift").Enabled = old.For("summon-level-gift").Enabled = old.For(inspect).Enabled = true;
        check(!RewardResolver.Options(write, old).AllowSupportDraw &&
              !RewardResolver.Options(read, old).AllowSupportDraw, "support draw: no implicit consent from other switches");
        old.For(draw).Enabled = true;
        check(RewardResolver.Options(write, old).AllowSupportDraw &&
            !RewardResolver.Options(EffectCatalog.Find("form-level-gift")!, old).AllowSupportDraw,
            "support draw: opt-in belongs to exactly one effect");

        (FakeGame game, FakeSink sink, EffectEngine engine, TwitchSettings settings, Redemption request) Plan(
            string key, AbilityLoadout? frame, RewardLanguage lang=RewardLanguage.English, bool enabled=true,
            bool local=false, string source=remote)
        {
            var game = new FakeGame(features) { PublishedAbilities=frame, Abilities=frame,
                Gameplay=new(true,frame?.Roxas == true ? PlayerRole.Roxas : PlayerRole.Sora,GameplayBlockers.None) };
            var settings = new TwitchSettings { Language = lang };
            settings.For(key).Enabled = enabled;
            settings.For(key).TwitchRewardId = local ? null : remote;
            var sink = new FakeSink();
            var engine = new EffectEngine(game,map,EffectCatalog.All,k=>RewardResolver.Options(EffectCatalog.Find(k)!,settings),
                ()=>RewardResolver.Engine(settings),sink,_=>{},_=>Task.CompletedTask);
            var request = new Redemption("reward",key,"Viewer","999999",now,local ? "" : source,IsTest:local);
            engine.Submit(request);
            return (game,sink,engine,settings,request);
        }

        foreach (var lang in new[] { RewardLanguage.German, RewardLanguage.English })
        {
            bool de = lang==RewardLanguage.German;
            foreach (bool roxas in new[] {false,true})
            foreach (bool full in new[] {false,true})
            {
                var state = full ? Frame(0,roxas,roxas ? 7 : 0,1,Enumerable.Repeat(-407,80).ToArray())
                    : Frame(21,roxas,0,1,-407,408,407);
                var h = Plan(inspect,state,lang);
                await h.engine.TickAsync(now.AddSeconds(1));
                string name = roxas ? "Roxas" : "Sora";
                string detail = full ? $"{name} · 400/0 AP · 80/80 {(de ? "voll" : "full")}"
                    : $"{name} · 5/21 AP · 3/80 {(de ? "Plätze" : "slots")}";
                check(h.sink.IsFulfilled("reward") && h.game.Commands.Count==0 &&
                    h.engine.RecentEvents.Single(e=>e.Kind==EffectEventKind.Done).Detail == detail,
                    "AP check: Sora and Roxas budgets without writes");
                var overlay = RewardResolver.Overlay(h.engine,h.settings).Events.Single();
                check(overlay.Key==inspect && overlay.WrapText && overlay.Text==$"Viewer: {(de ? "AP-Check" : "AP Check")} · {detail}",
                    "AP check: full localized forecast in OBS");
            }
            var waiting=Plan(inspect,null,lang);
            await waiting.engine.TickAsync(now.AddSeconds(1));
            check(waiting.engine.PendingEffects.Count==1 && waiting.game.Commands.Count==0, "AP check: wait for a valid observation");
            waiting.game.Abilities=Sample();
            await waiting.engine.TickAsync(now.AddSeconds(2));
            check(waiting.sink.IsFulfilled("reward") && waiting.game.Commands.Count==0, "AP check: a fresh observation fulfills");
            var timeout=Plan(inspect,null,lang);
            await timeout.engine.TickAsync(now.AddSeconds(1));
            await timeout.engine.TickAsync(now.AddSeconds(20));
            check(timeout.sink.IsRefunded("reward") && timeout.game.Commands.Count==0, "AP check: unresolved request refunded");

            foreach (var ability in AbilityCatalog.All.Where(x=>x.Support))
            {
                int[] ids = new int[80];
                ids[0] = 82; ids[40] = -ability.Id; ids[79] = ability.Id;
                var state = Frame(ability.Cost*2,false,0,(1UL<<52)-1,ids);
                var h = Plan(draw,state,lang);
                h.engine.Submit(h.request);
                await h.engine.TickAsync(now.AddSeconds(1));
                h.engine.Submit(h.request);
                await h.engine.TickAsync(now.AddSeconds(2));
                check(h.sink.Fulfilled.Count==1 && h.sink.Refunded.Count==0 && h.game.Commands.Count==1 &&
                    h.game.Calls(AbilityLoadout.Action).Single().SequenceEqual(new double[]{(1UL<<52)-1,79,ability.Id}),
                    "support draw: exact learned copy and single-use ticket for each passive");
                string detail = $"{ability.Name(de)} · {ability.Cost} AP · 0 AP {(de ? "frei" : "left")}";
                var overlay = RewardResolver.Overlay(h.engine,h.settings).Events.Single();
                check(overlay.Key==draw && overlay.WrapText && overlay.Text==$"Viewer: {(de ? "Ability-Los" : "Support Draw")} · {detail}",
                    "support draw: localized result only after confirmation");
            }
        }

        var multiple = Frame(12,false,0,444,407,-405,407,82,408);
        check(multiple.Offers.Select(x=>x.Index).SequenceEqual(new[]{0,2,4}),"support draw: equal copies remain separate candidates");
        var selected=Plan(draw,multiple,local:true);
        await selected.engine.TickAsync(now.AddSeconds(1));
        check(selected.sink.IsFulfilled("reward") && selected.game.Commands.Count==1 &&
            multiple.Offers.Any(x=>x.Arguments().SequenceEqual(selected.game.Calls(AbilityLoadout.Action).Single())),
            "support draw: local simulation uses an eligible copy only");

        foreach(var frame in new AbilityLoadout?[] { null, Frame(10,true,0,1,407), Frame(10,false,1,1,407),
            Frame(10,false,0,0,407), Frame(4,false,0,1,407), Frame(10,false,0,1,82,94,-407), Frame(10,false,0,1) })
        {
            var h=Plan(draw,frame);
            h.game.Abilities=Sample();
            await h.engine.TickAsync(now.AddSeconds(1));
            check(h.sink.IsRefunded("reward") && h.game.Commands.Count==0,"support draw: missing or ineligible publication never binds later");
        }
        foreach(var frame in new AbilityLoadout?[] { null, Frame(10,true,0,1234,407), Frame(10,false,1,1234,407),
            Frame(10,false,0,1235,407), Frame(4,false,0,1234,407), Frame(10,false,0,1234,408),
            Frame(10,false,0,1234,0,407), Frame(10,false,0,1234,-407), Frame(11,false,0,1234,407) })
        {
            var h=Plan(draw,Sample());
            h.game.Abilities=frame;
            await h.engine.TickAsync(now.AddSeconds(1));
            check(h.sink.IsRefunded("reward") && h.game.Commands.Count==0,"support draw: ticket, target or AP changed");
        }
        foreach (string reason in new[]{"off","late enable","disable","wrong ID","rebinding","expired","role","local off"})
        {
            bool grant=reason is not ("off" or "late enable" or "local off");
            var h=Plan(draw,Sample(),enabled:grant,local:reason=="local off",source:reason=="wrong ID"?"old":remote);
            if (reason=="late enable") h.settings.For(draw).Enabled=true;
            if (reason=="disable") h.settings.For(draw).Enabled=false;
            if (reason=="rebinding") h.settings.For(draw).TwitchRewardId="replacement";
            if (reason=="role") h.game.Gameplay=new(true,PlayerRole.Roxas,GameplayBlockers.None);
            await h.engine.TickAsync(now.AddSeconds(reason=="expired"?8:1));
            check(h.sink.IsRefunded("reward") && h.game.Commands.Count==0 && h.engine.PendingEffects.Count==0,
                "support draw: consent, channel, age and live role checked");
        }
        foreach (bool lost in new[]{false,true})
        {
            var h=Plan(draw,Sample());
            if (lost) h.game.AfterExecute=(_,_)=>throw new TimeoutException("Acknowledgement lost");
            else h.game.Reject=(_,_)=>true;
            await h.engine.TickAsync(now.AddSeconds(1));
            h.engine.Submit(h.request);
            await h.engine.TickAsync(now.AddSeconds(12));
            check(h.sink.Refunded.Count==1 && h.sink.Fulfilled.Count==0 && h.game.Commands.Count==1 &&
                h.engine.PendingEffects.Count==0 && RewardResolver.Overlay(h.engine,h.settings).Events.Count==0,
                "support draw: rejected or unconfirmed activation never retries");
        }
    }
}
