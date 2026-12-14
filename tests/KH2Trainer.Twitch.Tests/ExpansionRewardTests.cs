using KH2Trainer.Core;
using KH2Trainer.Twitch;

internal static class ExpansionRewardTests
{
    private static readonly (string Key, NativeRequestKind Kind, string Feature)[] Requests =
    [ ("camera-close",NativeRequestKind.FollowCamera,"camera.follow_preset"),
      ("summon-chicken",NativeRequestKind.Combat,"combat.summon"),
      ("whiteout",NativeRequestKind.ScreenPulse,"screen.whiteout"),
      ("surprise-sound",NativeRequestKind.Sound,"sound.play"),
      ("repeat-enemy-action",NativeRequestKind.TargetAction,"target.replay_action"),
      ("enemy-push",NativeRequestKind.TargetImpulse,"target.push") ];
    private sealed class Harness
    {
        public FakeGame Game { get; }
        public readonly FakeSink Sink = new();
        public readonly TwitchSettings Settings = new();
        public EffectEngine Engine { get; }
        public DateTimeOffset Now = new(2026,11,1,20,0,0,TimeSpan.Zero);
        public Harness(IReadOnlyList<FeatureDefinition> features)
        {
            Game = new(features);
            Settings.For("orbit-left").DurationSeconds=Settings.For("orbit-right").DurationSeconds=4;
            Settings.For("screen-spin-left").DurationSeconds=Settings.For("screen-spin-right").DurationSeconds=4;
            Engine=new(Game,new(features),EffectCatalog.All,key=>RewardResolver.Options(EffectCatalog.Find(key)!,Settings),
                ()=>RewardResolver.Engine(Settings),Sink,_=>{},_=>Task.CompletedTask,new Random(17));
        }
        public void Redeem(string key,string id="a")=>Engine.Submit(new(id,key,"Viewer","",Now));
        public Task Tick(double seconds=.25){Now=Now.AddSeconds(seconds);return Engine.TickAsync(Now);}
        public async Task Start(string key){Redeem(key);await Tick();}
    }
    private static EffectContext Context(FakeGame game,IReadOnlyList<FeatureDefinition> features,string key)
    {
        var d=EffectCatalog.Find(key)!;
        return new(d,new("a",key,"Viewer","",DateTimeOffset.UtcNow),d.DurationSeconds,d.Amount,game,new(features),new Random(1),_=>Task.CompletedTask);
    }
    private static async Task<bool> Rejected(Func<Task> action)
    {try{await action();return false;}catch(EffectRejectedException){return true;}}

    public static async Task RunAsync(IReadOnlyList<FeatureDefinition> features,Action<bool,string> check)
    {
        foreach(string key in new[]{"orbit-left","orbit-right"})
        {
            var h=new Harness(features);await h.Start(key);
            var a=h.Game.Calls("camera.orbit").Single();
            check(h.Sink.IsFulfilled("a")&&h.Game.OrbitSource==2&&h.Game.OrbitOwner!=0&&a.Length==6&&a[1]==4&&
                ((uint)a[2]|((ulong)(uint)a[3]<<32))==h.Game.OrbitOwner&&((uint)a[4]|((ulong)(uint)a[5]<<32))==h.Game.ExpansionBridge,
                $"expansion {key}: auto-orbit charges only a confirmed nonce-bound owner");
            check(Math.Sign(a[0])==(key=="orbit-left"?-1:1)&&h.Game.Count("camera.free")==0,"expansion orbit: native capture uses no separate manual hold command");
            await h.Engine.StopAllAsync("stop",h.Now);
            check(h.Game.OrbitSource==0&&h.Engine.PendingCleanupCount==0&&h.Game.Count("camera.orbit_stop")==1,"expansion orbit: StopAll releases owned orbit once");
        }
        foreach(string takeover in new[]{"native end","scene","manual","foreign owner","bridge"})
        {
            var h=new Harness(features);await h.Start("orbit-left");
            if(takeover is "native end" or "scene")h.Game.EndNativeOrbit();
            if(takeover=="scene"){h.Game.SceneReady=false;h.Game.Gameplay=new(true,PlayerRole.Sora,GameplayBlockers.Loading);}
            if(takeover=="manual")h.Game.SetManualOrbit(true);
            if(takeover=="foreign owner")h.Game.OrbitOwner=77;
            if(takeover=="bridge"){h.Game.ExpansionBridge++;h.Game.OrbitOwner=77;}
            await h.Tick();await h.Tick(2);
            check(h.Engine.ActiveEffects.Count==0&&h.Engine.PendingCleanupCount==0&&h.Game.Count("camera.orbit")==1,
                $"expansion orbit: {takeover} ends without reacquiring or orphaning cleanup");
            if(takeover is "manual" or "foreign owner" or "bridge")check(h.Game.OrbitSource!=0&&(takeover=="manual"?h.Game.OrbitOwner==0:h.Game.OrbitOwner==77),$"expansion orbit: {takeover} survives cleanup");
        }
        {
            var h=new Harness(features);h.Game.SetManualOrbit(true);await h.Start("orbit-left");
            check(h.Game.Count("camera.orbit")==0&&!h.Sink.IsFulfilled("a")&&h.Game.OrbitSource==1,"expansion orbit: manual camera is preserved before admission");
        }
        {
            var h=new Harness(features);h.Game.OrbitAcceptWithoutApplying=true;await h.Start("orbit-left");
            check(h.Sink.IsRefunded("a")&&h.Game.Count("camera.orbit")==1&&h.Engine.ActiveEffects.Count==0,"expansion orbit: ACK without ownership never charges or reacquires");
        }
        foreach(bool queued in new[]{false,true})
        {
            var h=new Harness(features);h.Game.OrbitLoseNextAck=!queued;h.Game.OrbitQueueWithoutAck=queued;await h.Start("orbit-left");
            check(h.Sink.IsRefunded("a")&&h.Game.Count("camera.orbit")==1,"expansion orbit: ambiguous ACK refunds without retrying acquire");
            if(queued)
            {
                check(h.Engine.PendingCleanupCount==1,"expansion orbit: queued unacknowledged acquire retains cleanup intent");
                await h.Engine.StopAllAsync("stop",h.Now);h.Game.CompleteQueuedExpansion();await h.Tick(1);
            }
            check(h.Game.OrbitSource==0&&h.Engine.PendingCleanupCount==0,"expansion orbit: lost or late ACK is followed by ordered owned release");
        }
        {
            var h=new Harness(features);await h.Start("orbit-left");h.Game.IsConnected=false;await h.Engine.StopAllAsync("disconnect",h.Now);
            check(h.Engine.PendingCleanupCount==1,"expansion orbit: disconnected cleanup remains durable");
            h.Game.ExpansionBridge++;h.Game.OrbitOwner=77;h.Game.IsConnected=true;h.Game.OrbitSnapshotAvailable=false;await h.Tick(1);
            int stops=h.Game.Count("camera.orbit_stop");h.Game.OrbitSnapshotAvailable=true;await h.Tick(1);
            check(h.Engine.PendingCleanupCount==0&&h.Game.OrbitOwner==77&&h.Game.Count("camera.orbit_stop")==stops,"expansion orbit: fresh different bridge retires old intent without touching new session");
        }
        {
            var h=new Harness(features);await h.Start("orbit-left");h.Game.OrbitSnapshotAvailable=false;
            double before=h.Engine.ActiveEffects.Single().RemainingSeconds;await h.Tick(2);
            check(h.Engine.ActiveEffects.Single().RemainingSeconds==before&&h.Game.Count("camera.orbit")==1,"expansion orbit: observation gap pauses host useful time without reacquire");
            h.Game.OrbitSnapshotAvailable=true;h.Game.EndNativeOrbit();await h.Tick();
            check(h.Engine.ActiveEffects.Count==0,"expansion orbit: native expiry ends timer even after publication gap");
        }
        {
            var h=new Harness(features);await h.Start("orbit-left");h.Game.OrbitReleasePending=true;
            await h.Engine.StopAllAsync("stop",h.Now);for(int i=0;i<200;++i)await h.Tick(1);
            check(h.Engine.PendingCleanupCount==1&&h.Game.OrbitSource==2&&h.Game.Count("camera.orbit")==1,"expansion orbit: unconfirmed release survives ordinary cleanup timeout without reacquire");
            h.Game.OrbitReleasePending=false;await h.Tick(1);
            check(h.Engine.PendingCleanupCount==0&&h.Game.OrbitSource==0,"expansion orbit: durable cleanup retires after confirmed release");
        }
        foreach(var (key,kind,feature) in Requests)
        {
            var h=new Harness(features);await h.Start(key);
            check(!h.Sink.IsFulfilled("a")&&h.Game.Count(feature)==1,"expansion "+key+": command ACK alone does not charge before receipt observation");
            await h.Tick();check(h.Sink.IsFulfilled("a")&&h.Engine.ActiveEffects.Count==0&&h.Game.Count(feature)==1,"expansion "+key+": matching terminal receipt charges exactly once");
            var pending=new Harness(features);pending.Game.NativeAutoComplete=false;await pending.Start(key);
            if(kind!=NativeRequestKind.Sound)
            {
                await pending.Tick();check(!pending.Sink.IsFulfilled("a"),"expansion "+key+": pending receipt waits");
                pending.Game.FinishNative(kind,3);await pending.Tick();
                check(pending.Sink.IsRefunded("a")&&pending.Game.Count(feature)==1,"expansion "+key+": scene cancellation refunds without replay");
            }
            foreach(string changed in new[]{"bridge","serial"})
            {
                var wrong=new Harness(features);wrong.Game.NativeAutoComplete=false;await wrong.Start(key);
                var receipt=wrong.Game.NativeRequest(kind);
                if(changed=="bridge")wrong.Game.ExpansionBridge++;
                else wrong.Game.SetNativeResult(kind,receipt.Serial+1,2,receipt.Nonce+1,receipt.Kind);
                await wrong.Tick();check(wrong.Sink.IsRefunded("a")&&!wrong.Sink.IsFulfilled("a")&&wrong.Game.Count(feature)==1,"expansion "+key+": changed "+changed+" cannot fulfill old request");
            }
            var wrap=new Harness(features);wrap.Game.SetNativeResult(kind,uint.MaxValue,2,17,kind==NativeRequestKind.Combat?1:0);await wrap.Start(key);await wrap.Tick();
            check(wrap.Sink.IsFulfilled("a")&&wrap.Game.NativeRequest(kind).Serial==1,"expansion "+key+": serial wrap skips zero and correlates correctly");
            var lost=new Harness(features);lost.Game.NativeLoseNextAck=true;await lost.Start(key);await lost.Tick(2);
            check(lost.Sink.IsRefunded("a")&&!lost.Sink.IsFulfilled("a")&&lost.Game.Count(feature)==1,"expansion "+key+": ambiguous one-shot ACK never causes an automatic retry");
            var manual=new Harness(features);manual.Game.NativeAcceptWithoutApplying=true;
            manual.Game.BeforeExpansionDispatch=(command,args)=>{if(command!=1565)manual.Game.SetNativeResult(kind,1,2,0,kind==NativeRequestKind.Combat?1:0);};
            await manual.Start(key);await manual.Tick();
            check(manual.Sink.IsRefunded("a")&&!manual.Sink.IsFulfilled("a")&&manual.Game.Count(feature)==1,"expansion "+key+": intervening manual result with expected serial and wrong nonce cannot fulfill");
            var receiptGap=new Harness(features);receiptGap.Game.NativeAutoComplete=false;await receiptGap.Start(key);
            receiptGap.Game.NativeSnapshotsAvailable=false;await receiptGap.Tick(1);
            check(!receiptGap.Sink.IsFulfilled("a")&&!receiptGap.Sink.IsRefunded("a"),"expansion "+key+": unavailable receipt waits without guessing");
            receiptGap.Game.NativeSnapshotsAvailable=true;receiptGap.Game.FinishNative(kind);await receiptGap.Tick();
            check(receiptGap.Sink.IsFulfilled("a")&&receiptGap.Game.Count(feature)==1,"expansion "+key+": returning matching nonce receipt confirms without replay");
        }
        {
            var h=new Harness(features);h.Game.NativeAutoComplete=false;await h.Start("summon-chicken");
            var request=h.Game.Calls("combat.summon").Single();uint nonce=(uint)request[1];
            check(nonce!=0&&request.Length==3&&request[2]==10,"expansion combat: bounded native TTL and fresh nonce are transmitted");
            h.Game.SceneReady=false;await h.Engine.StopAllAsync("stop",h.Now);
            var cancel=h.Game.Calls("combat.cancel_request").Last();
            check(cancel.SequenceEqual(new double[]{nonce,0})&&h.Game.NativeRequest(NativeRequestKind.Combat).Outcome==3&&h.Engine.PendingCleanupCount==0&&h.Sink.IsRefunded("a"),"expansion combat: StopAll cancels only own nonce even during loading");
        }
        {
            var h=new Harness(features);h.Game.NativeQueueWithoutAck=true;h.Game.NativeAutoComplete=false;await h.Start("summon-chicken");
            check(h.Engine.PendingCleanupCount==1&&h.Sink.IsRefunded("a"),"expansion combat: unacknowledged request keeps nonce cancellation intent");
            await h.Engine.StopAllAsync("stop",h.Now);h.Game.CompleteQueuedExpansion();await h.Tick(1);
            check(h.Game.NativeRequest(NativeRequestKind.Combat).Outcome==3&&h.Engine.PendingCleanupCount==0&&h.Game.Count("combat.summon")==1,"expansion combat: late accepted request is canceled after channel settles");
        }
        {
            var h=new Harness(features);h.Game.NativeAutoComplete=false;h.Game.NativeCancelPending=true;await h.Start("summon-chicken");
            await h.Engine.StopAllAsync("stop",h.Now);for(int i=0;i<200;++i)await h.Tick(1);
            check(h.Engine.PendingCleanupCount==1&&h.Game.NativeRequest(NativeRequestKind.Combat).Outcome==1&&h.Game.Count("combat.summon")==1,"expansion combat: uncertain cancel retains nonce beyond ordinary cleanup window");
            h.Game.NativeCancelPending=false;h.Game.NativeSnapshotsAvailable=false;await h.Tick(1);
            check(h.Engine.PendingCleanupCount==1,"expansion combat: cancellation ACK without fresh publication retains intent");
            h.Game.NativeSnapshotsAvailable=true;await h.Tick(1);
            check(h.Engine.PendingCleanupCount==0&&h.Game.NativeRequest(NativeRequestKind.Combat).Outcome==3,"expansion combat: fresh canceled receipt retires durable intent");
        }
        {
            var game=new FakeGame(features){NativeAutoComplete=false};var ctx=Context(game,features,"summon-chicken");
            await ctx.StartNativeRequestAsync(NativeRequestKind.Combat,"combat.summon",1);
            var own=game.NativeRequest(NativeRequestKind.Combat);game.SetNativeResult(NativeRequestKind.Combat,own.Serial+1,1,own.Nonce+1,1);
            await ctx.CancelNativeRequestAsync();
            check(!ctx.HasNativeRequestCleanup&&game.NativeRequest(NativeRequestKind.Combat).Outcome==1&&game.NativeRequest(NativeRequestKind.Combat).Nonce==own.Nonce+1,"expansion combat: ordered cancellation does not cancel a foreign nonce");
            check(await Rejected(()=>ctx.StartNativeRequestAsync(NativeRequestKind.Combat,"combat.summon",1)),"expansion combat: an EffectContext never sends the same intent twice");
        }
        {
            var game=new FakeGame(features){NativeAutoComplete=false};var ctx=Context(game,features,"summon-chicken");
            await ctx.StartNativeRequestAsync(NativeRequestKind.Combat,"combat.summon",1);
            var receipt=game.NativeRequest(NativeRequestKind.Combat);game.SetNativeResult(NativeRequestKind.Combat,receipt.Serial,2,receipt.Nonce,2);
            check(ctx.ObserveNativeRequest().Status==EffectStatus.Failed&&!ctx.Established,"expansion combat: same nonce with wrong action kind never fulfills");
        }
        foreach(string key in new[]{"combo-boost","combo-break","gummi-turbulence","summon-genie","summon-stitch","summon-peter-pan","partner-limit","reaction-assist","enemy-distraction","cancel-enemy-attack","blackout","camera-wide","enemy-pull"})
        {
            var h=new Harness(features);await h.Start(key);await h.Tick();
            check(h.Sink.IsFulfilled("a")&&h.Sink.Refunded.Count==0,"expansion "+key+": actual catalog reward completes with available native context");
        }
        await ImpulseCancellationChecks(features,check);
        await BusyReceiptChecks(features,check);
        await ScreenSpinChecks(features,check);
        {
            var h=new Harness(features);h.Game.Set("mission.combo.current",998);h.Game.Set("mission.combo.maximum",1000);await h.Start("combo-boost");
            check(h.Sink.IsFulfilled("a")&&h.Game.Calls("mission.combo.add").Single().SequenceEqual(new double[]{2})&&h.Game.Get("mission.combo.current")==1000,
                "expansion combo: reward clamps to remaining native capacity instead of rejecting a partial bonus");
            h.Redeem("combo-boost","b");await h.Tick();
            check(h.Sink.IsRefunded("b")&&h.Game.Count("mission.combo.add")==1,"expansion combo: a full native counter receives no duplicate add");
        }
        DecoderChecks(check);
    }
    private static async Task ScreenSpinChecks(IReadOnlyList<FeatureDefinition> features,Action<bool,string> check)
    {
        foreach(string key in new[]{"screen-spin-left","screen-spin-right"})
        {
            var h=new Harness(features);await h.Start(key);var args=h.Game.Calls("screen.spin").Single();
            check(h.Sink.IsFulfilled("a")&&h.Game.SpinSource==2&&h.Game.SpinDrawCount>0&&args.Length==6&&args[1]==4&&
                Math.Sign(args[0])==(key.EndsWith("left")?-1:1)&&((uint)args[2]|((ulong)(uint)args[3]<<32))==h.Game.SpinOwner&&
                ((uint)args[4]|((ulong)(uint)args[5]<<32))==h.Game.ExpansionBridge,"expansion "+key+": charges a confirmed rendered owner with exact bridge identity");
            await h.Engine.StopAllAsync("stop",h.Now);
            check(h.Game.SpinSource==0&&h.Engine.PendingCleanupCount==0&&h.Game.Count("screen.spin_stop")==1,"expansion spin: StopAll releases owned draw effect once");
        }
        foreach(bool applied in new[]{false,true})
        {
            var h=new Harness(features);h.Game.SpinAutoDraw=false;h.Game.SpinAcceptWithoutApplying=!applied;await h.Start("screen-spin-left");
            check(h.Sink.IsRefunded("a")&&!h.Sink.IsFulfilled("a")&&h.Game.Count("screen.spin")==1&&h.Game.SpinSource==0&&h.Engine.PendingCleanupCount==0,
                "expansion spin: "+(applied?"owned state without a completed native draw":"ACK without ownership")+" never charges and is cleaned up");
        }
        foreach(string takeover in new[]{"native end","scene","manual","foreign owner","bridge"})
        {
            var h=new Harness(features);await h.Start("screen-spin-left");
            if(takeover is "native end" or "scene")h.Game.EndNativeSpin();
            if(takeover=="scene"){h.Game.SceneReady=false;h.Game.Gameplay=new(true,PlayerRole.Sora,GameplayBlockers.Loading);}
            if(takeover=="manual")h.Game.SetManualSpin();
            if(takeover=="foreign owner")h.Game.SpinOwner=77;
            if(takeover=="bridge"){h.Game.ExpansionBridge++;h.Game.SpinOwner=77;}
            await h.Tick();await h.Tick(2);
            check(h.Engine.ActiveEffects.Count==0&&h.Engine.PendingCleanupCount==0&&h.Game.Count("screen.spin")==1,
                "expansion spin: "+takeover+" ends without reacquisition or orphaned cleanup");
            if(takeover is "manual" or "foreign owner" or "bridge")check(h.Game.SpinSource!=0&&(takeover=="manual"?h.Game.SpinOwner==0:h.Game.SpinOwner==77),
                "expansion spin: "+takeover+" survives old reward cleanup");
        }
        foreach(bool queued in new[]{false,true})
        {
            var h=new Harness(features);h.Game.SpinLoseNextAck=!queued;h.Game.SpinQueueWithoutAck=queued;await h.Start("screen-spin-left");
            check(h.Sink.IsRefunded("a")&&h.Game.Count("screen.spin")==1,"expansion spin: ambiguous ACK refunds without reacquisition");
            if(queued){check(h.Engine.PendingCleanupCount==1,"expansion spin: queued unacknowledged request retains owner intent");await h.Engine.StopAllAsync("stop",h.Now);h.Game.CompleteQueuedExpansion();await h.Tick(1);}
            check(h.Game.SpinSource==0&&h.Engine.PendingCleanupCount==0,"expansion spin: ordered release follows lost or late acquisition ACK");
        }
        {
            var h=new Harness(features);h.Game.SetManualSpin();await h.Start("screen-spin-left");
            check(h.Game.Count("screen.spin")==0&&h.Engine.PendingEffects.Count==1&&!h.Sink.IsRefunded("a"),"expansion spin: manual ownership queues the Twitch reward");
            h.Game.EndNativeSpin();h.Game.SpinReady=false;await h.Tick();
            check(h.Game.Count("screen.spin")==0,"expansion spin: native render readiness gates acquisition independently of ownership");
            h.Game.SpinReady=true;await h.Tick();check(h.Sink.IsFulfilled("a"),"expansion spin: waiting reward starts when rendering becomes ready");
        }
        {
            var h=new Harness(features);await h.Start("screen-spin-left");h.Game.SpinSnapshotAvailable=false;
            double before=h.Engine.ActiveEffects.Single().RemainingSeconds;await h.Tick(2);
            check(h.Engine.ActiveEffects.Single().RemainingSeconds==before&&h.Game.Count("screen.spin")==1,"expansion spin: unavailable draw ownership pauses useful time without reacquisition");
            h.Game.IsConnected=false;await h.Engine.StopAllAsync("disconnect",h.Now);
            check(h.Engine.PendingCleanupCount==1,"expansion spin: disconnected release retains durable owner intent");
            h.Game.IsConnected=true;h.Game.SpinSnapshotAvailable=true;h.Game.SpinReleasePending=true;for(int i=0;i<200;++i)await h.Tick(1);
            check(h.Engine.PendingCleanupCount==1&&h.Game.SpinSource==2,"expansion spin: unconfirmed release survives ordinary cleanup timeout");
            h.Game.SpinReleasePending=false;await h.Tick(1);
            check(h.Engine.PendingCleanupCount==0&&h.Game.SpinSource==0,"expansion spin: release confirmation retires durable intent");
        }
        {
            var game=new FakeGame(features){SpinAutoDraw=false};var lease=new ScreenSpinEffectLease(game);await lease.AcquireAsync(90,30);
            game.AfterSpinRead=()=>{game.SpinOwner=77;game.SpinDrawCount=1;};
            check(!lease.Confirm(),"expansion spin: own no-draw publication cannot borrow draw proof from a later foreign owner");
            game.AfterSpinRead=null;await lease.ReleaseAsync();
            check(game.SpinOwner==77&&!lease.PendingCleanup,"expansion spin: no-draw confirmation race preserves the foreign owner");
        }
        foreach(var (speed,seconds) in new[]{(0d,1),(91d,1),(-91d,1),(20d,0),(20d,31),(double.NaN,1)})
        {
            var game=new FakeGame(features);var lease=new ScreenSpinEffectLease(game);
            check(await Rejected(()=>lease.AcquireAsync(speed,seconds))&&game.Count("screen.spin")==0&&!lease.PendingCleanup,
                "expansion spin: invalid speed/duration rejected before ownership intent");
        }
    }
    private static async Task ImpulseCancellationChecks(IReadOnlyList<FeatureDefinition> features,Action<bool,string> check)
    {
        {
            var h=new Harness(features);h.Game.NativeAutoComplete=false;await h.Start("enemy-push");
            uint nonce=h.Game.NativeRequest(NativeRequestKind.TargetImpulse).Nonce;
            h.Game.SceneReady=false;h.Game.Gameplay=new(true,PlayerRole.Sora,GameplayBlockers.Loading);
            await h.Engine.StopAllAsync("loading",h.Now);
            check(h.Game.Calls("target.impulse_cancel").All(args=>args.SequenceEqual(new double[]{nonce}))&&
                h.Game.Count("target.impulse_cancel")>0&&h.Game.NativeRequest(NativeRequestKind.TargetImpulse).Outcome==3&&
                h.Engine.PendingCleanupCount==0&&h.Sink.IsRefunded("a"),"expansion impulse: StopAll cancels only its nonce during loading");
        }
        {
            var h=new Harness(features);h.Game.NativeAutoComplete=false;h.Game.NativeQueueWithoutAck=true;await h.Start("enemy-pull");
            check(h.Sink.IsRefunded("a")&&h.Engine.PendingCleanupCount==1,"expansion impulse: ambiguous queued request retains durable cancellation intent");
            await h.Engine.StopAllAsync("stop",h.Now);h.Game.CompleteQueuedExpansion();await h.Tick(1);
            check(h.Game.NativeRequest(NativeRequestKind.TargetImpulse).Outcome==3&&h.Engine.PendingCleanupCount==0&&
                h.Game.Count("target.pull")==1,"expansion impulse: late native admission is cancelled once the ordered command channel settles");
        }
        {
            var h=new Harness(features);h.Game.NativeAutoComplete=false;h.Game.NativeCancelPending=true;await h.Start("enemy-push");
            await h.Engine.StopAllAsync("stop",h.Now);for(int i=0;i<200;++i)await h.Tick(1);
            check(h.Engine.PendingCleanupCount==1&&h.Game.NativeRequest(NativeRequestKind.TargetImpulse).Outcome==1&&h.Game.Count("target.push")==1,
                "expansion impulse: unconfirmed cancellation survives the ordinary cleanup timeout without redispatch");
            h.Game.NativeCancelPending=false;h.Game.NativeSnapshotsAvailable=false;await h.Tick(1);
            check(h.Engine.PendingCleanupCount==1,"expansion impulse: cancellation ACK alone cannot retire cleanup across a publication gap");
            h.Game.NativeSnapshotsAvailable=true;await h.Tick(1);
            check(h.Engine.PendingCleanupCount==0&&h.Game.NativeRequest(NativeRequestKind.TargetImpulse).Outcome==3,
                "expansion impulse: fresh cancelled receipt retires durable cleanup");
        }
        foreach(bool bridgeChanged in new[]{false,true})
        {
            var game=new FakeGame(features){NativeAutoComplete=false};var ctx=Context(game,features,"enemy-push");
            await ctx.StartNativeRequestAsync(NativeRequestKind.TargetImpulse,"target.push",40);
            var own=game.NativeRequest(NativeRequestKind.TargetImpulse);
            if(bridgeChanged)game.ExpansionBridge++;
            uint foreign=own.Nonce==uint.MaxValue?1:own.Nonce+1;
            game.SetNativeResult(NativeRequestKind.TargetImpulse,own.Serial+1,1,foreign);
            await ctx.CancelNativeRequestAsync();
            check(!ctx.HasNativeRequestCleanup&&game.NativeRequest(NativeRequestKind.TargetImpulse).Outcome==1&&
                game.NativeRequest(NativeRequestKind.TargetImpulse).Nonce==foreign&&game.Count("target.impulse_cancel")== (bridgeChanged?0:1),
                "expansion impulse: "+(bridgeChanged?"changed bridge":"foreign nonce")+" retires old cleanup without affecting new work");
        }
        {
            var h=new Harness(features);h.Game.NativeAutoComplete=false;await h.Start("enemy-push");
            h.Game.IsConnected=false;await h.Engine.StopAllAsync("disconnect",h.Now);
            check(h.Engine.PendingCleanupCount==1&&h.Game.Count("target.impulse_cancel")==0,"expansion impulse: disconnection preserves cancellation intent");
            h.Game.IsConnected=true;await h.Tick(1);
            check(h.Engine.PendingCleanupCount==0&&h.Game.NativeRequest(NativeRequestKind.TargetImpulse).Outcome==3,
                "expansion impulse: reconnect to same bridge cancels the original nonce");
        }
    }
    private static async Task BusyReceiptChecks(IReadOnlyList<FeatureDefinition> features,Action<bool,string> check)
    {
        foreach(var (key,kind,feature) in Requests)
        {
            var h=new Harness(features);h.Game.SetNativeResult(kind,17,1,123,kind==NativeRequestKind.Combat?1:0);
            // Leave independent availability flags ready so the typed receipt is the deciding gate.
            if(kind==NativeRequestKind.Combat)h.Game.Set("combat.request_pending",0);
            await h.Start(key);await h.Tick();
            check(h.Game.Count(feature)==0&&h.Engine.PendingEffects.Count==1&&!h.Sink.IsRefunded("a")&&!h.Sink.IsFulfilled("a"),
                "expansion "+key+": an existing pending native receipt queues instead of dispatching and refunding");
            h.Game.FinishNative(kind);await h.Tick();await h.Tick();
            check(h.Game.Count(feature)==1&&h.Sink.IsFulfilled("a")&&!h.Sink.IsRefunded("a"),
                "expansion "+key+": native receipt completion admits the waiting reward exactly once");
        }
        {
            var h=new Harness(features);await h.Start("surprise-sound");await h.Tick();
            check(h.Sink.IsFulfilled("a")&&h.Engine.ActiveEffects.Count==0&&h.Game.NativeRequest(NativeRequestKind.Sound).Outcome==1,
                "expansion sound: admitted sound settles reward while native playback remains busy");
            h.Redeem("surprise-sound","b");await h.Tick();await h.Tick();
            check(h.Game.Count("sound.play")==1&&h.Engine.PendingEffects.Count==1&&!h.Sink.IsFulfilled("b")&&!h.Sink.IsRefunded("b"),
                "expansion sound: second redemption waits until the first native playback ends");
            h.Game.FinishNative(NativeRequestKind.Sound);await h.Tick();await h.Tick();
            check(h.Game.Count("sound.play")==2&&h.Sink.IsFulfilled("b")&&!h.Sink.IsRefunded("b"),
                "expansion sound: second redemption starts and settles after native playback completion");
        }
    }
    private static void DecoderChecks(Action<bool,string> check)
    {
        static void Set(TrainerSnapshot s,int slot,double value){s.Values[slot]=value;s.Valid[slot/64]|=1UL<<(slot%64);s.Supported[slot/64]|=1UL<<(slot%64);}
        static TrainerSnapshot Fresh(){var s=new TrainerSnapshot{ProtocolVersion=BridgeProtocol.Version,Connected=true,Status=1};Set(s,463,100);Set(s,506,0xFEDCBA98);Set(s,507,0x87654321);return s;}
        var orbit=Fresh();foreach(var (slot,value) in new (int,double)[]{(525,1),(526,4),(527,0xFEDCBA98),(528,0x87654321),(529,2),(536,0x12345678),(537,0xABCDEF01)})Set(orbit,slot,value);
        var decoded=CameraOrbitSnapshot.FromSnapshot(orbit,101);
        check(decoded.Available&&decoded.Owner==0x87654321FEDCBA98&&decoded.BridgeInstance==0xABCDEF0112345678,"expansion decoder: orbit high-bank slots preserve full owner and bridge identity");
        foreach(int slot in new[]{525,526,527,528,529,536,537})
        {
            var saved=orbit.Values[slot];Set(orbit,slot,double.NaN);check(!CameraOrbitSnapshot.FromSnapshot(orbit,101).Available,"expansion decoder: invalid orbit scalar rejected "+slot);Set(orbit,slot,saved);
            orbit.Valid[slot/64]&=~(1UL<<(slot%64));check(!CameraOrbitSnapshot.FromSnapshot(orbit,101).Available,"expansion decoder: missing orbit publication rejected "+slot);Set(orbit,slot,saved);
        }
        foreach(var (kind,serial,outcome) in new[]{(NativeRequestKind.FollowCamera,539,534),(NativeRequestKind.Combat,570,567),(NativeRequestKind.ScreenPulse,608,609),(NativeRequestKind.Sound,610,611),(NativeRequestKind.TargetAction,612,613),(NativeRequestKind.TargetImpulse,634,635)})
        {
            var s=Fresh();Set(s,serial,uint.MaxValue);Set(s,outcome,2);
            if(kind==NativeRequestKind.Combat){Set(s,569,0xFEDCBA98);Set(s,566,0);Set(s,578,1);}
            else Set(s,kind switch {NativeRequestKind.FollowCamera=>543,NativeRequestKind.ScreenPulse=>636,NativeRequestKind.Sound=>637,NativeRequestKind.TargetAction=>638,_=>639},0xFEDCBA98);
            var value=NativeRequestSnapshot.FromSnapshot(s,101,kind);
            check(value.Available&&value.Serial==uint.MaxValue&&value.Nonce==0xFEDCBA98&&value.BridgeInstance==0x87654321FEDCBA98,"expansion decoder: coherent nonce receipt for "+kind);
            Set(s,serial,0);check(!NativeRequestSnapshot.FromSnapshot(s,101,kind).Available,"expansion decoder: terminal result without serial rejected "+kind);
            Set(s,serial,1);Set(s,outcome,0);check(!NativeRequestSnapshot.FromSnapshot(s,101,kind).Available,"expansion decoder: nonzero serial without outcome rejected "+kind);
        }
        check(!CameraOrbitSnapshot.FromSnapshot(orbit,1101).Available&&!CameraOrbitSnapshot.FromSnapshot(orbit,99).Available,"expansion decoder: stale and future ownership observations rejected");
        var spin=Fresh();foreach(var (slot,value) in new (int,double)[]{(652,1),(653,30),(654,0xFEDCBA98),(655,0x87654321),(656,2),(658,1),(659,uint.MaxValue),(660,0x12345678),(661,0xABCDEF01)})Set(spin,slot,value);
        var draw=ScreenSpinSnapshot.FromSnapshot(spin,101);
        check(draw.Available&&draw.Owner==0x87654321FEDCBA98&&draw.BridgeInstance==0xABCDEF0112345678&&draw.DrawCount==uint.MaxValue&&draw.Ready,
            "expansion decoder: screen spin preserves full owner, bridge and draw proof");
        foreach(int slot in new[]{652,653,654,655,656,658,659,660,661})
        {
            double saved=spin.Values[slot];Set(spin,slot,double.NaN);check(!ScreenSpinSnapshot.FromSnapshot(spin,101).Available,"expansion decoder: invalid spin scalar rejected "+slot);Set(spin,slot,saved);
            spin.Valid[slot/64]&=~(1UL<<(slot%64));check(!ScreenSpinSnapshot.FromSnapshot(spin,101).Available,"expansion decoder: missing spin publication rejected "+slot);Set(spin,slot,saved);
        }
        Set(spin,653,31);check(!ScreenSpinSnapshot.FromSnapshot(spin,101).Available,"expansion decoder: spin duration beyond native limit rejected");Set(spin,653,30);
        Set(spin,652,0);check(!ScreenSpinSnapshot.FromSnapshot(spin,101).Available,"expansion decoder: inactive spin retaining owner is incoherent");Set(spin,652,1);
        Set(spin,656,1);check(!ScreenSpinSnapshot.FromSnapshot(spin,101).Available,"expansion decoder: manual spin cannot claim a Twitch owner");Set(spin,656,2);
        check(!ScreenSpinSnapshot.FromSnapshot(spin,1101).Available&&!ScreenSpinSnapshot.FromSnapshot(spin,99).Available,"expansion decoder: stale and future screen effect observations rejected");
    }
}
