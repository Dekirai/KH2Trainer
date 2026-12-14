using KH2Trainer.Core;
using KH2Trainer.Twitch;
internal static class MissionGaugePauseRewardTests
{
    private sealed class Harness
    {
        public FakeGame Game{get;}public readonly FakeSink Sink=new();public readonly TwitchSettings Settings=new();public EffectEngine Engine{get;}
        public DateTimeOffset Now=new(2026,11,2,23,0,0,TimeSpan.Zero);
        public Harness(IReadOnlyList<FeatureDefinition> f){Game=new(f);Engine=new(Game,new(f),EffectCatalog.All,k=>RewardResolver.Options(EffectCatalog.Find(k)!,Settings),()=>RewardResolver.Engine(Settings),Sink,_=>{},_=>Task.CompletedTask,new Random(30));}
        public async Task Start(){Engine.Submit(new("g","mission-gauge-pause","Viewer","",Now));await Tick();}
        public Task Tick(double seconds=.25){Now=Now.AddSeconds(seconds);return Engine.TickAsync(Now);}
    }
    public static async Task RunAsync(IReadOnlyList<FeatureDefinition> f,Action<bool,string> check)
    {
        var normal=new Harness(f);await normal.Start();var s=normal.Game.MissionGaugePause;var args=normal.Game.Calls("mission.gauge_pause").Single();
        check(normal.Sink.IsFulfilled("g")&&s.Active&&s.Owner!=0&&args.Length==5&&args[0]==20,"Gauge pause uses exact bounded owner contract and confirms native state");
        await normal.Engine.StopAllAsync("stop",normal.Now);check(normal.Game.MissionGaugePause.State==0&&normal.Engine.PendingCleanupCount==0,"Gauge pause releases its native ownership");
        foreach(string mode in new[]{"manual","foreign","bridge","generation","native end"})
        {
            var h=new Harness(f);await h.Start();var previous=h.Game.MissionGaugePause;
            if(mode=="native end")h.Game.EndGaugePause();else h.Game.SetGaugePauseOwner(mode=="manual"?0UL:mode=="generation"?previous.Owner:77UL,mode=="generation"?13UL:12UL);
            if(mode=="bridge")h.Game.ExpansionBridge++;await h.Tick();await h.Tick(2);
            check(h.Engine.ActiveEffects.Count==0&&h.Game.Count("mission.gauge_pause")==1,"Gauge pause "+mode+" ends without reacquisition");
            if(mode!="native end")check(h.Game.MissionGaugePause.State!=0,"Gauge pause foreign/replacement owner survives cleanup");
        }
        var pending=new Harness(f);await pending.Start();pending.Game.GaugePauseReleasePending=true;await pending.Engine.StopAllAsync("stop",pending.Now);
        check(pending.Engine.PendingCleanupCount>0&&pending.Game.MissionGaugePause.State==2,"Read-only native cleanup remains tracked");
        pending.Game.GaugePauseReleasePending=false;pending.Game.Gameplay=new(true,PlayerRole.Sora,GameplayBlockers.Loading);pending.Game.SceneReady=false;await pending.Tick(2);
        check(pending.Engine.PendingCleanupCount==0&&pending.Game.MissionGaugePause.State==0,"Gauge cleanup continues across loading");
        foreach(string failure in new[]{"missing","manual","not ready","lost ack","queued","ignored"})
        {
            var h=new Harness(f);
            switch(failure){case "missing":h.Game.GaugePauseAvailable=false;break;case "manual":h.Game.SetGaugePauseOwner();break;case "not ready":h.Game.GaugePauseReady=false;break;case "lost ack":h.Game.NativeLoseNextAck=true;break;case "queued":h.Game.NativeQueueWithoutAck=true;break;case "ignored":h.Game.GaugePauseAcceptWithoutApplying=true;break;}
            await h.Start();check(!h.Sink.IsFulfilled("g"),"Gauge "+failure+" never fulfills without ownership");
            if(failure=="queued"){check(h.Engine.PendingCleanupCount>0,"Queued gauge acquire retains ordered cleanup");h.Game.CompleteQueuedExpansion();}
            await h.Tick(2);check(h.Game.Count("mission.gauge_pause")<2,"Gauge "+failure+" never retries acquisition");
            if(failure is "lost ack" or "queued" or "ignored")check(h.Engine.PendingCleanupCount==0&&h.Game.MissionGaugePause.State==0,"Uncertain gauge request is released");
        }
    }
}
