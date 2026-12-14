using KH2Trainer.Core;
using KH2Trainer.Twitch;
internal static class GummiMechanicsRewardTests
{
    private sealed class Harness
    {
        public FakeGame Game{get;}public readonly FakeSink Sink=new();public readonly TwitchSettings Settings=new();public EffectEngine Engine{get;}
        public DateTimeOffset Now=new(2026,11,2,22,0,0,TimeSpan.Zero);
        public Harness(IReadOnlyList<FeatureDefinition> f){Game=new(f);Game.SceneReady=false;Game.Gameplay=new(true,PlayerRole.Unknown,GameplayBlockers.NoPlayer);Engine=new(Game,new(f),EffectCatalog.All,k=>RewardResolver.Options(EffectCatalog.Find(k)!,Settings),()=>RewardResolver.Engine(Settings),Sink,_=>{},_=>Task.CompletedTask,new Random(9));}
        public async Task Start(string key){Engine.Submit(new("a",key,"Viewer","",Now));await Tick();}
        public Task Tick(double seconds=.25){Now=Now.AddSeconds(seconds);return Engine.TickAsync(Now);}
    }
    public static async Task RunAsync(IReadOnlyList<FeatureDefinition> f,Action<bool,string> check)
    {
        foreach(var (key,id,kind) in new[]{("gummi-medal-boost","gummi.medal_boost",1),("gummi-medal-penalty","gummi.medal_penalty",2),("gummi-drain-release","gummi.drain_release",3)})
        {
            var h=new Harness(f);await h.Start(key);await h.Tick();var result=h.Game.NativeRequest(NativeRequestKind.GummiMechanics);
            check(h.Game.Count(id)==1&&h.Sink.IsFulfilled("a")&&result.Kind==kind&&result.Nonce!=0,key+": correlated Gummi action works without a field player");
            var args=h.Game.Calls(id).Single();check(args.Length==(kind==1?2:1)&& (kind!=1||args[0]==10),key+": exact bounded wire request");
            var waiting=new Harness(f);waiting.Game.Set("gummi.mechanics_ready",7^(1<<(kind-1)));await waiting.Start(key);
            check(waiting.Game.Count(id)==0&&!waiting.Sink.IsFulfilled("a"),key+": checks its own readiness bit");
            var pending=new Harness(f);pending.Game.NativeAutoComplete=false;await pending.Start(key);await pending.Tick();
            check(!pending.Sink.IsFulfilled("a"),key+": accepted request is not completed");
            pending.Game.FinishNative(NativeRequestKind.GummiMechanics);await pending.Tick();check(pending.Sink.IsFulfilled("a"),key+": exact completion fulfills");
            var lost=new Harness(f);lost.Game.NativeLoseNextAck=true;await lost.Start(key);await lost.Tick(2);
            check(lost.Game.Count(id)==1&&!lost.Sink.IsFulfilled("a"),key+": ambiguous ACK never retries or charges");
            var wrong=new Harness(f);wrong.Game.NativeAutoComplete=false;await wrong.Start(key);var initial=wrong.Game.NativeRequest(NativeRequestKind.GummiMechanics);
            wrong.Game.SetNativeResult(NativeRequestKind.GummiMechanics,initial.Serial,2,initial.Nonce,kind==1?2:1);await wrong.Tick();
            check(!wrong.Sink.IsFulfilled("a"),key+": nonce alone cannot confirm a different action kind");
        }
    }
}
