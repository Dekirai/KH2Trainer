using KH2Trainer.Core;
using KH2Trainer.Twitch;
internal static class GummiInputRewardTests
{
    private sealed class Harness
    {
        public FakeGame Game{get;}public readonly FakeSink Sink=new();public readonly TwitchSettings Settings=new();public EffectEngine Engine{get;}
        public DateTimeOffset Now=new(2026,11,3,0,0,0,TimeSpan.Zero);
        public Harness(IReadOnlyList<FeatureDefinition> f)
        {
            Game=new(f){SceneReady=false,Gameplay=new(true,PlayerRole.Unknown,GameplayBlockers.NoPlayer)};
            Engine=new(Game,new(f),EffectCatalog.All,k=>RewardResolver.Options(EffectCatalog.Find(k)!,Settings),()=>RewardResolver.Engine(Settings),Sink,_=>{},_=>Task.CompletedTask,new Random(30));
        }
        public async Task Start(string key="gummi-drain-hold"){Engine.Submit(new("g",key,"Viewer","",Now));await Tick();}
        public Task Tick(double seconds=.25){Now=Now.AddSeconds(seconds);return Engine.TickAsync(Now);}
    }
    public static async Task RunAsync(IReadOnlyList<FeatureDefinition> f,Action<bool,string> check)
    {
        var normal=new Harness(f);await normal.Start();var args=normal.Game.Calls("gummi.drain_hold").Single();
        check(normal.Sink.IsFulfilled("g")&&normal.Game.GummiDrain.Absorbing&&normal.Game.GummiDrain.Owner!=0&&args.Length==5&&args[0]==10,"Drain uses bounded private ownership and native absorption without field Sora");
        await normal.Engine.StopAllAsync("stop",normal.Now);check(normal.Game.GummiDrain.State==0&&normal.Engine.PendingCleanupCount==0,"Drain stop releases its hold");
        foreach(string mode in new[]{"manual","foreign","bridge","native end"})
        {
            var h=new Harness(f);await h.Start();if(mode=="native end")h.Game.EndGummiDrain();else h.Game.SetDrainOwner(mode=="manual"?0UL:77UL);
            if(mode=="bridge")h.Game.ExpansionBridge++;await h.Tick();await h.Tick(2);
            check(h.Engine.ActiveEffects.Count==0&&h.Game.Count("gummi.drain_hold")==1,"Drain "+mode+" ends without reacquisition");
            if(mode!="native end")check(h.Game.GummiDrain.State!=0,"Drain replacement owner survives cleanup");
        }
        var pending=new Harness(f);await pending.Start();pending.Game.DrainReleasePending=true;await pending.Engine.StopAllAsync("stop",pending.Now);
        check(pending.Engine.PendingCleanupCount>0&&pending.Game.GummiDrain.State==3,"Drain cleanup remains tracked until routes are restored");
        pending.Game.DrainReleasePending=false;pending.Game.Gameplay=new(true,PlayerRole.Unknown,GameplayBlockers.Loading);await pending.Tick(2);
        check(pending.Engine.PendingCleanupCount==0&&pending.Game.GummiDrain.State==0,"Drain cleanup continues while field control is unavailable");
        foreach(string failure in new[]{"missing","manual","not ready","lost ack","queued","ignored","preparing"})
        {
            var h=new Harness(f);
            switch(failure){case "missing":h.Game.GummiDrainAvailable=false;break;case "manual":h.Game.SetDrainOwner();break;case "not ready":h.Game.GummiInputReady=2;break;case "lost ack":h.Game.NativeLoseNextAck=true;break;case "queued":h.Game.NativeQueueWithoutAck=true;break;case "ignored":h.Game.DrainAcceptWithoutApplying=true;break;case "preparing":h.Game.DrainPreparing=true;break;}
            await h.Start();check(!h.Sink.IsFulfilled("g"),"Drain "+failure+" cannot fulfill without absorption");
            if(failure=="queued"){check(h.Engine.PendingCleanupCount>0,"Queued Drain retains ordered cleanup");h.Game.CompleteQueuedExpansion();}
            await h.Tick(2);check(h.Game.Count("gummi.drain_hold")<2,"Drain "+failure+" never retries acquire");
            if(failure is "lost ack" or "queued" or "ignored" or "preparing")check(h.Engine.PendingCleanupCount==0&&h.Game.GummiDrain.State==0,"Unconfirmed Drain is released");
        }
        var roll=new Harness(f);await roll.Start("gummi-barrel-roll");await roll.Tick();var receipt=roll.Game.NativeRequest(NativeRequestKind.GummiRoll);
        check(roll.Sink.IsFulfilled("g")&&receipt.Kind==1&&receipt.Nonce!=0&&roll.Game.Calls("gummi.barrel_roll").Single().Length==1,"Roll fulfills only its correlated native transition, without field scene");
        foreach(string failure in new[]{"pending","wrong kind","wrong nonce","bridge","lost ack","queued"})
        {
            var h=new Harness(f);h.Game.NativeAutoComplete=false;if(failure=="lost ack")h.Game.NativeLoseNextAck=true;if(failure=="queued")h.Game.NativeQueueWithoutAck=true;
            await h.Start("gummi-barrel-roll");var before=h.Game.NativeRequest(NativeRequestKind.GummiRoll);
            if(failure=="wrong kind")h.Game.SetNativeResult(NativeRequestKind.GummiRoll,before.Serial,2,before.Nonce,2);
            if(failure=="wrong nonce")h.Game.SetNativeResult(NativeRequestKind.GummiRoll,before.Serial,2,17,1);
            if(failure=="bridge")h.Game.ExpansionBridge++;
            await h.Tick();check(!h.Sink.IsFulfilled("g"),"Roll "+failure+" cannot fulfill from an unrelated or incomplete receipt");
            if(failure=="queued")h.Game.CompleteQueuedExpansion();
            await h.Engine.StopAllAsync("stop",h.Now);await h.Tick(2);
            check(h.Engine.PendingCleanupCount==0&&h.Game.Count("gummi.barrel_roll")==1,"Roll "+failure+" cleans up without replay");
        }
        var deferred=new Harness(f);deferred.Game.NativeAutoComplete=false;await deferred.Start("gummi-barrel-roll");deferred.Game.NativeCancelPending=true;await deferred.Engine.StopAllAsync("stop",deferred.Now);
        check(deferred.Engine.PendingCleanupCount>0,"Unfinished roll cancellation remains durable");
        deferred.Game.NativeCancelPending=false;await deferred.Tick(2);check(deferred.Engine.PendingCleanupCount==0&&deferred.Game.NativeRequest(NativeRequestKind.GummiRoll).Outcome==3,"Only the owned pending roll is cancelled later");
    }
}
