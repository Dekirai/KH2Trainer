using KH2Trainer.Core;
using KH2Trainer.Twitch;
internal static class ContactWindowRewardTests
{
    private sealed class Harness
    {
        public FakeGame Game{get;} public readonly FakeSink Sink=new();public readonly TwitchSettings Settings=new();public EffectEngine Engine{get;}
        public DateTimeOffset Now=new(2026,11,2,21,0,0,TimeSpan.Zero);
        public Harness(IReadOnlyList<FeatureDefinition> f){Game=new(f);Engine=new(Game,new(f),EffectCatalog.All,k=>RewardResolver.Options(EffectCatalog.Find(k)!,Settings),()=>RewardResolver.Engine(Settings),Sink,_=>{},_=>Task.CompletedTask,new Random(8));}
        public async Task Start(string key){Engine.Submit(new("a",key,"Viewer","",Now));await Tick();}
        public Task Tick(double seconds=.25){Now=Now.AddSeconds(seconds);return Engine.TickAsync(Now);}
    }
    public static async Task RunAsync(IReadOnlyList<FeatureDefinition> features,Action<bool,string> check)
    {
        foreach(var (key,feature,mode,receiver,value) in new[]{
            ("long-hit-protection","contact.group",1,0,3d),("no-hit-protection","contact.group",1,0,0d),
            ("rapid-hits-player","contact.repeat",2,0,25d),("rapid-hits-enemy","contact.repeat",2,1,25d),
            ("single-contact-player","contact.single",3,0,0d),("single-contact-enemy","contact.single",3,1,0d)})
        {
            var h=new Harness(features);await h.Start(key);var s=h.Game.ContactWindow;var args=h.Game.Calls(feature).Single();
            check(h.Sink.IsFulfilled("a")&&s.Active&&s.Owner!=0&&(int)s.Mode==mode&&(int)s.Receiver==receiver&&args.Length==8&&args[0]==value&&args[2]==0,key+": exact native contract and confirmed ownership");
            await h.Engine.StopAllAsync("stop",h.Now);check(h.Game.ContactWindow.State==0&&h.Engine.PendingCleanupCount==0,key+": owned stop completes");
        }
        foreach(string mode in new[]{"manual","foreign","bridge","generation","native end"})
        {
            var h=new Harness(features);await h.Start("long-hit-protection");var previous=h.Game.ContactWindow;
            if(mode=="native end")h.Game.EndContact();else h.Game.SetContactOwner(mode=="manual"?0UL:mode=="generation"?previous.Owner:77UL,mode=="generation"?12UL:11UL);
            if(mode=="bridge")h.Game.ExpansionBridge++;
            await h.Tick();await h.Tick(2);check(h.Engine.ActiveEffects.Count==0&&h.Game.Count("contact.group")==1,"Contact "+mode+" ends without reacquire");
            if(mode is "manual" or "foreign" or "bridge" or "generation")check(h.Game.ContactWindow.State!=0,"Contact foreign session survives cleanup");
        }
        var pending=new Harness(features);await pending.Start("long-hit-protection");pending.Game.ContactReleasePending=true;await pending.Engine.StopAllAsync("stop",pending.Now);
        check(pending.Engine.PendingCleanupCount>0,"Contact pending hook cleanup remains tracked");
        pending.Game.ContactReleasePending=false;pending.Game.Gameplay=new(true,PlayerRole.Sora,GameplayBlockers.Loading);pending.Game.SceneReady=false;await pending.Tick(2);
        check(pending.Engine.PendingCleanupCount==0&&pending.Game.ContactWindow.State==0,"Contact cleanup survives loading");
        foreach(string failure in new[]{"missing","manual","not ready","lost ack","queued","ignored"})
        {
            var h=new Harness(features);
            switch(failure){case "missing":h.Game.ContactAvailable=false;break;case "manual":h.Game.SetContactOwner();break;case "not ready":h.Game.ContactReady=62;break;case "lost ack":h.Game.NativeLoseNextAck=true;break;case "queued":h.Game.NativeQueueWithoutAck=true;break;case "ignored":h.Game.ContactAcceptWithoutApplying=true;break;}
            await h.Start("long-hit-protection");check(!h.Sink.IsFulfilled("a"),"Contact "+failure+" cannot fulfill");
            if(failure=="queued"){check(h.Engine.PendingCleanupCount>0,"Contact queued unknown request retains cleanup");h.Game.CompleteQueuedExpansion();}
            await h.Tick(2);check(h.Game.Count("contact.group")<2,"Contact "+failure+" never retries acquire");
            if(failure is "lost ack" or "queued" or "ignored")check(h.Engine.PendingCleanupCount==0&&h.Game.ContactWindow.State==0,"Contact uncertain acquire is released");
        }
    }
}
