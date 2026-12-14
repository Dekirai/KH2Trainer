using KH2Trainer.Core;
using KH2Trainer.Twitch;
internal static class StasisAndLaserRewardTests
{
    private sealed class Harness
    {
        public FakeGame Game{get;}public readonly FakeSink Sink=new();public readonly TwitchSettings Settings=new();public EffectEngine Engine{get;}
        public DateTimeOffset Now=new(2026,11,2,23,0,0,TimeSpan.Zero);
        public Harness(IReadOnlyList<FeatureDefinition> f){Game=new(f);Engine=new(Game,new(f),EffectCatalog.All,k=>RewardResolver.Options(EffectCatalog.Find(k)!,Settings),()=>RewardResolver.Engine(Settings),Sink,_=>{},_=>Task.CompletedTask,new Random(31));}
        public async Task Start(string key,string id="r"){Engine.Submit(new(id,key,"Viewer","",Now));await Tick();}
        public Task Tick(double seconds=.25){Now=Now.AddSeconds(seconds);return Engine.TickAsync(Now);}
    }
    public static async Task RunAsync(IReadOnlyList<FeatureDefinition> f,Action<bool,string> check)
    {
        foreach(var(key,feature,kind,expected) in new[]{("target-stasis","target.stasis_start",0,10d),("laser-barrage-slow","laser.pace_start",1,200d),("laser-barrage-gentle","laser.damage_start",2,10d),("laser-barrage-brutal","laser.damage_start",2,50d)})
        {
            int State(Harness h)=>kind==0?h.Game.TargetStasis.State:h.Game.LaserBarrage((LaserBarrageKind)kind).State;
            ulong Owner(Harness h)=>kind==0?h.Game.TargetStasis.Owner:h.Game.LaserBarrage((LaserBarrageKind)kind).Owner;
            void Replace(Harness h,ulong owner,ulong generation=12){if(kind==0)h.Game.SetStasis(owner,generation);else h.Game.SetLaser((LaserBarrageKind)kind,owner,generation);}
            void End(Harness h){if(kind==0)h.Game.EndStasis();else h.Game.EndLaser((LaserBarrageKind)kind);}
            var normal=new Harness(f);await normal.Start(key);var sent=normal.Game.Calls(feature).Single();
            check(normal.Sink.IsFulfilled("r")&&State(normal)==2&&Owner(normal)!=0&&sent.Length==(kind==0?5:6)&&sent[0]==expected,key+" confirms bounded native ownership before fulfilment");
            await normal.Engine.StopAllAsync("stop",normal.Now);check(State(normal)==0&&normal.Engine.PendingCleanupCount==0,key+" releases matching ownership");
            foreach(string mode in new[]{"manual","foreign","bridge","generation","native end"})
            {
                var h=new Harness(f);await h.Start(key);ulong owner=Owner(h);
                if(mode=="native end")End(h);else Replace(h,mode=="manual"?0UL:mode=="generation"?owner:77UL,mode=="generation"?13UL:12UL);
                if(mode=="bridge")h.Game.ExpansionBridge++;
                await h.Tick();await h.Tick(2);
                check(h.Engine.ActiveEffects.Count==0&&h.Game.Count(feature)==1,key+" "+mode+" never reacquires");
                if(mode!="native end")check(State(h)!=0,key+" "+mode+" replacement survives old cleanup");
            }
            var pending=new Harness(f);await pending.Start(key);pending.Game.Round31ReleasePending=true;await pending.Engine.StopAllAsync("stop",pending.Now);
            check(pending.Engine.PendingCleanupCount>0&&State(pending)==3,key+" native cleanup remains tracked");
            pending.Game.Round31ReleasePending=false;pending.Game.Gameplay=new(true,PlayerRole.Sora,GameplayBlockers.Loading);pending.Game.SceneReady=false;await pending.Tick(2);
            check(pending.Engine.PendingCleanupCount==0&&State(pending)==0,key+" cleanup continues during loading");
            foreach(string failure in new[]{"missing","manual","not ready","lost ack","queued","ignored","native pending"})
            {
                var h=new Harness(f);
                switch(failure){case "missing":h.Game.StasisAvailable=h.Game.LaserAvailable=false;break;case "manual":Replace(h,0);break;case "not ready":h.Game.StasisReady=h.Game.LaserReady=false;break;case "lost ack":h.Game.NativeLoseNextAck=true;break;case "queued":h.Game.NativeQueueWithoutAck=true;break;case "ignored":h.Game.Round31NoApply=true;break;case "native pending":h.Game.Round31Pending=true;break;}
                await h.Start(key);check(!h.Sink.IsFulfilled("r"),key+" "+failure+" cannot fulfil unconfirmed effects");
                if(failure=="queued"){check(h.Engine.PendingCleanupCount>0,key+" queued acquire keeps ordered cleanup");h.Game.CompleteQueuedExpansion();}
                await h.Tick(2);check(h.Game.Count(feature)<2,key+" "+failure+" never retries acquisition");
                if(failure is "lost ack" or "queued" or "ignored" or "native pending")check(h.Engine.PendingCleanupCount==0&&State(h)==0,key+" uncertain request released");
            }
            if(kind!=0)
            {
                var rc=new Harness(f);rc.Game.Gameplay=new(true,PlayerRole.Sora,GameplayBlockers.InputBlocked);await rc.Start(key);
                check(rc.Sink.IsFulfilled("r"),key+" uses native laser readiness during reaction-command defense");
                var phase=new Harness(f);phase.Game.LaserPhase=3;await phase.Start(key);check(phase.Game.Count(feature)==0&&!phase.Sink.IsFulfilled("r"),key+" requires primary controller phase");
            }
            var maximum=new TwitchSettings();maximum.For(key).DurationSeconds=10000;check(RewardResolver.Duration(EffectCatalog.Find(key)!,maximum)==(kind==0?30:120),key+" duration clamped to native maximum");
        }
        var coexist=new Harness(f);await coexist.Start("laser-barrage-slow","a");await coexist.Start("laser-barrage-gentle","b");
        check(coexist.Sink.IsFulfilled("a")&&coexist.Sink.IsFulfilled("b")&&coexist.Engine.ActiveEffects.Count==2,"Laser pace and power have independent ownership");
        await coexist.Engine.EndEffectAsync("laser-barrage-slow",coexist.Now);
        check(coexist.Game.LaserBarrage(LaserBarrageKind.Pace).State==0&&coexist.Game.LaserBarrage(LaserBarrageKind.Damage).Active,"Ending pace preserves the separate power reward");
        coexist.Settings.For("laser-barrage-brutal").Conflict=ConflictBehavior.Replace;
        await coexist.Start("laser-barrage-brutal","c");
        check(coexist.Game.LaserBarrage(LaserBarrageKind.Damage).Active,"Power variants share a controlled conflict group");
    }
}
