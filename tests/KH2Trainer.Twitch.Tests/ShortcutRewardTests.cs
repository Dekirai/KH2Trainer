using KH2Trainer.Core;
using KH2Trainer.Twitch;

internal static class ShortcutRewardTests
{
    private const string Owned = "shortcuts.owned", Report = "shortcut-check";
    private const uint Tick = 84000;
    private static readonly (string Key, ShortcutMode Mode, string En, string De)[] Modes =
    [
        ("shortcut-swap",ShortcutMode.Swap,"Shortcut Swap","Kurzbefehle tauschen"),
        ("shortcut-lock",ShortcutMode.Lock,"Shortcut Lock","Kurzbefehle sperren")
    ];

    private static ShortcutLoadout Read(int[] commands, int[]? statuses=null, int form=0, bool roxas=false, int stock=0x1111111)
    {
        var frame = new TrainerSnapshot
        {
            Connected=true, Status=1, SceneReady=true, ProtocolVersion=BridgeProtocol.Version
        };
        void Put(int slot, double value)
        {
            frame.Supported[slot/64] |= 1UL<<(slot%64);
            frame.Valid[slot/64] |= 1UL<<(slot%64);
            frame.Values[slot] = value;
        }
        Put(GameplayState.PublicationTickSlot,Tick);
        Put(GameplayState.KnownSlot,1); Put(GameplayState.RoleSlot,(int)(roxas ? PlayerRole.Roxas : PlayerRole.Sora));
        Put(GameplayState.BlockersSlot,0); Put(GameplayState.ControllableSlot,1);
        Put(2,50); Put(3,100); Put(19,0); Put(23,0); Put(501,0);
        Put(662,0x555L | (50L<<18) | (100L<<26) | ((long)form<<35) | (roxas ? 1L<<39 : 0));
        Put(663,0); Put(665,0);
        long saved=0, active=0, flags=0;
        int[] limits=[698,701,704,683];
        for (int i=0;i<4;i++)
        {
            int id=commands[i];
            bool item=id is 20 or 21 or 22 or 23 or 242 or 243 or 244;
            saved |= (long)id<<(10*i);
            active |= (long)(form==3 && !item ? limits[i] : id)<<(10*i);
            if (statuses!=null) flags |= (long)statuses[i]<<(8*i);
        }
        Put(667,saved); Put(668,active); Put(669,(7<<28)|stock); Put(670,99);
        if (statuses!=null) Put(671,flags);
        return ShortcutLoadout.FromSnapshot(frame,Tick) ??
            throw new InvalidDataException($"Invalid shortcut fixture [{string.Join(',',commands)}] in form {form}.");
    }

    internal static ShortcutLoadout Sample() => Read([23,0,21,0],[0,5,0,5]);
    internal static void SetUp(FakeGame game)
    {
        game.Shortcuts=Sample();
        game.Set("player.form.id",0);
        game.Set("drive.phase",0);
        game.Set("combat.command_challenge",0);
    }

    private sealed class Harness
    {
        internal readonly FakeGame Game;
        internal readonly FakeSink Sink = new();
        internal readonly TwitchSettings Settings = new();
        internal readonly EffectEngine Engine;
        private DateTimeOffset now=DateTimeOffset.UnixEpoch;
        private readonly string key;
        internal Harness(IReadOnlyList<FeatureDefinition> features,string key,RewardLanguage lang=RewardLanguage.English)
        {
            this.key=key;
            Game=new(features);
            SetUp(Game);
            Settings.Language=lang;
            foreach (var m in Modes) Settings.For(m.Key).DurationSeconds=4;
            Engine=new(Game,new(features),EffectCatalog.All,k=>RewardResolver.Options(EffectCatalog.Find(k)!,Settings),
                ()=>RewardResolver.Engine(Settings),Sink,_=>{},_=>Task.CompletedTask);
        }
        internal void Submit(string id="a") => Engine.Submit(new(id,key,"Viewer","3 0 999",now));
        internal Task Tick(double seconds=.25) { now=now.AddSeconds(seconds); return Engine.TickAsync(now); }
        internal async Task Start() { Submit(); await Tick(); }
        internal Task End() => Engine.EndEffectAsync(key,now);
        internal Task Stop() => Engine.StopAllAsync("stop",now);
        internal int Acquires => Game.Calls(Owned).Count(a=>a[0]==1);
        internal bool Paid => Sink.IsFulfilled("a") && !Sink.IsRefunded("a");
        internal bool Refunded => Sink.IsRefunded("a") && !Sink.IsFulfilled("a");
        internal double Remaining => Engine.ActiveEffects.Single().RemainingSeconds;
        internal bool Pending => !Paid && !Refunded && Engine.PendingEffects.Count==1;
    }

    internal static async Task RunAsync(IReadOnlyList<FeatureDefinition> features, Action<bool,string> check)
    {
        var languages=new[]{RewardLanguage.English,RewardLanguage.German};
        const string prefix="shortcut-check report: ";
        var definition=EffectCatalog.Find(Report)!;
        check(definition is { Cost:300, MaxWaitSeconds:15, IsTimed:false, Amount:0, ChangesSaveData:false,
            Category:RewardCategory.Help } && definition.AllowedRoles==(EffectPlayerRoles.Sora|EffectPlayerRoles.Roxas) &&
            definition.Features.SequenceEqual(new[]{"shortcuts.loadout"}),prefix+"read-only Sora and Roxas help");
        foreach (var language in languages)
        {
            bool de=language==RewardLanguage.German;
            foreach (var (form,roxas) in new[]{(0,false),(1,false),(2,false),(3,false),(4,false),(5,false),(6,false),(0,true),(10,true)})
            foreach (bool statuses in new[]{false,true})
            {
                var h=new Harness(features,Report,language);
                h.Game.Gameplay=new(true,roxas?PlayerRole.Roxas:PlayerRole.Sora,GameplayBlockers.None);
                h.Game.Set("player.form.id",form);
                var state=Read([23,49,21,0],statuses?[0,1,3,form==3?0:5]:null,form,roxas);
                h.Game.Shortcuts=state;
                await h.Start();
                check(h.Paid && h.Game.Commands.Count==0 && h.Engine.ActiveEffects.Count==0,
                    prefix+"active slots available in all roles and forms with optional status bytes");
                var toast=RewardResolver.Overlay(h.Engine,h.Settings).Events.Single();
                var expected=state.Tip(de);
                string title=de?"Kurzbefehls-Check":"Shortcut Check";
                check(toast.Key==Report && toast.WrapText && toast.Text==$"Viewer: {title} · {expected}" &&
                    h.Engine.RecentEvents.Single(e=>e.Kind==EffectEventKind.Done).Detail==expected,
                    prefix+"localized active command names in OBS");
            }
            foreach (int form in new[]{0,3})
            {
                var h=new Harness(features,Report,language);
                h.Game.Shortcuts=Read([0,0,0,0],form:form);
                h.Game.Set("player.form.id",form);
                await h.Start();
                check(h.Game.Commands.Count==0 && (form==0 ? h.Refunded : h.Paid),
                    prefix+"empty saved row is usable only with Limit substitution");
            }
            foreach (bool mismatch in new[]{false,true})
            {
                var h=new Harness(features,Report,language);
                h.Game.Shortcuts=mismatch ? Read([23,21,0,0],roxas:true) : null;
                await h.Start();
                check(h.Pending && h.Game.Commands.Count==0,prefix+"missing or mismatched observation waits");
                h.Game.Shortcuts=Sample();
                h.Settings.Language=de?RewardLanguage.English:RewardLanguage.German;
                await h.Tick();
                check(h.Paid && h.Game.Commands.Count==0 && RewardResolver.Overlay(h.Engine,h.Settings).Events.Single().Text
                    .EndsWith(Sample().Tip(!de),StringComparison.Ordinal),prefix+"fresh observation and language at fulfillment");
            }
            foreach (var role in new[]{PlayerRole.Sora,PlayerRole.Mickey})
            {
                var h=new Harness(features,Report,language);
                h.Game.Gameplay=new(true,role,GameplayBlockers.None);
                if (role==PlayerRole.Sora) h.Game.Shortcuts=null;
                await h.Start(); await h.Tick(16);
                check(h.Refunded && h.Game.Commands.Count==0,prefix+"unavailable or rescue role refunds at deadline");
            }
        }

        foreach (var (key,mode,en,de) in Modes)
        {
            string label=key+" round: ";
            bool swap=mode==ShortcutMode.Swap;
            var d=EffectCatalog.Find(key)!;
            check(d is { Group:"shortcut-round", DurationSeconds:30, MaxWaitSeconds:60, Amount:0, ChangesSaveData:false,
                AllowedRoles:EffectPlayerRoles.Sora } && d.Cost==(swap?1500:2000) &&
                d.Category==(swap?RewardCategory.Funny:RewardCategory.Harm) && !d.Features.Contains("shortcuts.edit"),
                label+"time-bound Sora effect without save edits");
            foreach (var lang in languages)
            {
                var h=new Harness(features,key,lang);
                var initial=h.Game.Shortcuts!;
                var offer=h.Game.ShortcutRound;
                await h.Start();
                var published=h.Game.ShortcutRound;
                check(h.Paid && h.Acquires==1 && published.Source==2 && published.Owner!=0 && published.Mode==mode &&
                    published.Effective && h.Engine.ActiveEffects.Single().Established, label+"only effective native ownership can fulfill");
                var call=h.Game.Calls(Owned).Single();
                check(call.SequenceEqual(new double[]{1,(int)mode,(uint)published.Owner,(uint)(published.Owner>>32),
                    (uint)offer.BridgeInstance,(uint)(offer.BridgeInstance>>32),offer.Ticket,swap?2:0}),
                    label+"single-use ticket and full split bridge and owner identities");
                var overlay=RewardResolver.Overlay(h.Engine,h.Settings);
                var active=overlay.Active.Single();
                var title=lang==RewardLanguage.German?de:en;
                check(active.Key==key && active.Title==title && active.Viewers=="Viewer" && !active.Starting &&
                    (swap?active.Detail=="1 ↔ 3":string.IsNullOrEmpty(active.Detail)) &&
                    overlay.Events.Single().Text==$"Viewer: {title}"+(swap?" · 1 ↔ 3":""),
                    label+"localized title and one-based active slot detail in OBS");
                await h.End();
                var stop=h.Game.Calls(Owned).Last();
                check(h.Game.Commands.Count==2 && stop[0]==0 && stop[6]==0 && stop[7]==call[7] &&
                    stop[1..6].SequenceEqual(call[1..6]) && h.Game.ShortcutRoundMode==ShortcutMode.Off &&
                    h.Game.Shortcuts==initial && h.Engine.PendingCleanupCount==0,
                    label+"stop releases the same pair and identity with no save edit");
            }
            // Exercise all six unordered pairs, with no second valid pair for the random draw.
            for (int a=0;a<4;a++)
            for (int b=a+1;b<4;b++)
            {
                var h=new Harness(features,key);
                int[] ids=[0,0,0,0], status=[5,5,5,5];
                ids[a]=23; ids[b]=21; status[a]=0; status[b]=3;
                h.Game.Shortcuts=Read(ids,status);
                await h.Start();
                check(h.Paid && h.Acquires==1 && h.Game.Calls(Owned).Single()[7]==(swap?4*a+b:0),
                    label+"one legal pair across every slot permutation");
                await h.End();
            }
            foreach (var role in Enum.GetValues<PlayerRole>().Where(x=>x!=PlayerRole.Sora))
            {
                var h=new Harness(features,key);
                h.Game.Gameplay=new(true,role,GameplayBlockers.None);
                await h.Start(); await h.Tick(61);
                check(h.Refunded && h.Game.Commands.Count==0,label+"non-Sora role cannot acquire a shortcut lease");
            }
            foreach (var blocked in new[]{"no publication","no ticket","unknown","empty","blocked","bag only","form","menu"})
            {
                var h=new Harness(features,key);
                if (blocked=="no publication") h.Game.ShortcutSnapshotAvailable=false;
                if (blocked=="no ticket") h.Game.ShortcutTicket=0;
                if (blocked=="unknown") h.Game.Shortcuts=Read([23,21,0,0]);
                if (blocked=="empty") h.Game.Shortcuts=Read([0,0,0,0],[5,5,5,5]);
                if (blocked=="blocked") h.Game.Shortcuts=Read([23,21,0,0],[4,5,5,5]);
                if (blocked=="bag only") h.Game.Shortcuts=Read([23,21,0,0],[6,6,5,5],stock:0);
                if (blocked=="form") { h.Game.Set("player.form.id",3); h.Game.Shortcuts=Read([23,21,0,0],[0,0,0,0],3); }
                if (blocked=="menu") h.Game.Gameplay=new(true,PlayerRole.Sora,GameplayBlockers.Menu);
                await h.Start();
                check(h.Pending && h.Game.Commands.Count==0,label+"temporarily unavailable waits during "+blocked);
                await h.Tick(61);
                check(h.Refunded && h.Game.Commands.Count==0,label+"deadline refunds without a command");
            }
            foreach (var ids in new[]{new[]{23,0,0,0},new[]{23,23,0,0}})
            {
                var h=new Harness(features,key);
                h.Game.Shortcuts=Read(ids,[0,ids[1]==0?5:0,5,5]);
                await h.Start();
                check(swap?h.Pending && h.Acquires==0:h.Paid && h.Acquires==1,
                    label+"a single useful command is sufficient only for lock");
                if (swap)
                {
                    h.Game.Shortcuts=Sample();
                    await h.Tick();
                    check(h.Paid && h.Acquires==1,label+"a new usable distinct pair fulfills the pending swap");
                }
                await h.End();
            }
            foreach (var gap in new[]{"publication","effective","menu","form","scene","disconnect"})
            foreach (bool pause in new[]{true,false})
            {
                var h=new Harness(features,key);
                h.Settings.PauseTimersWhileNotReady=pause;
                await h.Start();
                double before=h.Remaining;
                if (gap=="publication") h.Game.ShortcutSnapshotAvailable=false;
                if (gap=="effective") h.Game.ShortcutEffective=false;
                if (gap=="menu") h.Game.Gameplay=new(true,PlayerRole.Sora,GameplayBlockers.Menu);
                if (gap=="form") h.Game.Set("player.form.id",5);
                if (gap=="scene") h.Game.SceneReady=false;
                if (gap=="disconnect") h.Game.IsConnected=false;
                for (int i=0;i<20;i++) await h.Tick();
                check(h.Remaining==before && h.Engine.ActiveEffects.Single().Paused && h.Acquires==1,
                    label+"lost usability pauses both timer modes during "+gap);
                h.Game.ShortcutSnapshotAvailable=h.Game.ShortcutEffective=h.Game.SceneReady=h.Game.IsConnected=true;
                h.Game.Gameplay=new(true,PlayerRole.Sora,GameplayBlockers.None);
                h.Game.Set("player.form.id",0);
                await h.Tick();
                check(h.Remaining==before && h.Acquires==1,label+"the returning tick cannot charge unavailable time");
                await h.Tick();
                check(h.Remaining==before-.25 && h.Acquires==1,label+"a new usable interval advances the original lease");
                await h.End();
            }
            {
                var h=new Harness(features,key);
                await h.Start();
                double before=h.Remaining;
                await h.Tick(5);
                check(h.Remaining==before && h.Acquires==1,label+"unobserved gap does not consume play time");
                for (int i=0;i<18;i++) await h.Tick();
                check(h.Game.ShortcutRoundMode==ShortcutMode.Off && h.Engine.ActiveEffects.Count==0 &&
                    h.Game.Commands.Count==2 && h.Engine.PendingCleanupCount==0,label+"duration expires into a single release");
            }
            foreach (var loss in new[]{"idle","manual","owner","bridge","mode"})
            {
                var h=new Harness(features,key);
                await h.Start();
                if (loss=="idle") h.Game.SetManualShortcut(ShortcutMode.Off);
                if (loss=="manual") h.Game.SetManualShortcut(swap?ShortcutMode.Lock:ShortcutMode.Swap);
                if (loss=="owner") h.Game.ShortcutOwner=77;
                if (loss=="bridge") { h.Game.ShortcutBridge++; h.Game.ShortcutOwner=77; }
                if (loss=="mode")
                {
                    h.Game.ShortcutRoundMode=swap?ShortcutMode.Lock:ShortcutMode.Swap;
                    h.Game.ShortcutSecond=swap?0:1;
                }
                var replacement=h.Game.ShortcutRound;
                await h.Tick(); await h.Tick(2);
                check(h.Engine.ActiveEffects.Count==0 && h.Acquires==1 && h.Game.ShortcutRound==replacement,
                    label+"fresh "+loss+" takeover ends without reacquiring or overwriting");
            }
            foreach (var blocker in new[]{GameplayBlockers.Menu,GameplayBlockers.Dead,GameplayBlockers.NoPlayer,GameplayBlockers.Loading})
            {
                var h=new Harness(features,key);
                await h.Start();
                h.Game.Gameplay=new(true,PlayerRole.Sora,blocker);
                h.Game.SceneReady=blocker!=GameplayBlockers.Loading;
                await h.End();
                check(h.Game.ShortcutRoundMode==ShortcutMode.Off && h.Engine.PendingCleanupCount==0 && h.Game.Commands.Count==2,
                    label+"token-only cleanup without a controllable character");
            }
            foreach (var loss in new[]{"no effective publication","lost acknowledgment","ticket changed","unconfirmed"})
            {
                var h=new Harness(features,key);
                if (loss=="no effective publication") h.Game.ShortcutAckWithoutApplying=true;
                if (loss=="lost acknowledgment") h.Game.ShortcutLoseNextAck=true;
                if (loss=="ticket changed") h.Game.BeforeShortcutDispatch=args=>{if (args[0]==1) h.Game.ShortcutTicket=31;};
                if (loss=="unconfirmed") h.Game.ShortcutEffective=false;
                await h.Start();
                check(!h.Paid && h.Engine.ActiveEffects.Count==0 && h.Game.ShortcutRoundMode==ShortcutMode.Off,
                    label+"uncertain acquisition is never billed after "+loss);
                await h.Stop();
                check(h.Refunded && h.Acquires==1 && h.Engine.PendingCleanupCount==0,
                    label+"stop refunds an uncertain acquisition without replay");
            }
            {
                var h=new Harness(features,key);
                h.Game.ShortcutQueueWithoutAck=true;
                await h.Start();
                check(!h.Paid && h.Engine.PendingCleanupCount==1 && h.Acquires==1,label+"unacknowledged queued work retains cleanup");
                await h.Stop(); await h.Tick(2);
                check(h.Refunded && h.Engine.PendingCleanupCount==1 && h.Acquires==1,label+"uncertain queued acquisition is not replayed");
                h.Game.CompleteQueuedShortcut();
                h.Game.ShortcutReleasePending=true;
                for (int i=0;i<35;i++) await h.Tick(1);
                check(h.Engine.PendingCleanupCount==1 && h.Game.ShortcutSource==2 && h.Acquires==1,
                    label+"cleanup survives the normal restore deadline");
                h.Game.ShortcutReleasePending=false; await h.Tick(1);
                check(h.Game.ShortcutSource==0 && h.Engine.PendingCleanupCount==0,label+"fresh idle publication completes release");
            }
            {
                var h=new Harness(features,key);
                await h.Start();
                h.Game.IsConnected=false; await h.End();
                check(h.Engine.PendingCleanupCount==1,label+"disconnect preserves cleanup intent");
                h.Game.ShortcutBridge++; h.Game.ShortcutOwner=77; h.Game.IsConnected=true;
                await h.Tick(1);
                check(h.Engine.PendingCleanupCount==0 && h.Game.ShortcutOwner==77 && h.Game.Commands.Count==1,
                    label+"new bridge cannot inherit an old release");
            }
        }
    }
}
