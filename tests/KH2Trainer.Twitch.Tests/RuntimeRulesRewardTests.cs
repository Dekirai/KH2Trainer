using KH2Trainer.Core;
using KH2Trainer.Twitch;
internal static class RuntimeRulesRewardTests
{
    private sealed class Harness
    {
        public FakeGame Game{get;} public readonly FakeSink Sink=new(); public readonly TwitchSettings Settings=new(); public EffectEngine Engine{get;}
        public DateTimeOffset Now=new(2026,11,2,22,0,0,TimeSpan.Zero);
        public Harness(IReadOnlyList<FeatureDefinition> f,bool gummi)
        {
            Game=new(f);if(gummi){Game.SceneReady=false;Game.Gameplay=new(true,PlayerRole.Unknown,GameplayBlockers.NoPlayer);}
            Engine=new(Game,new(f),EffectCatalog.All,k=>RewardResolver.Options(EffectCatalog.Find(k)!,Settings),()=>RewardResolver.Engine(Settings),Sink,_=>{},_=>Task.CompletedTask,new Random(29));
        }
        public async Task Start(string key){Engine.Submit(new("r",key,"Viewer","",Now));await Tick();}
        public Task Tick(double seconds=.25){Now=Now.AddSeconds(seconds);return Engine.TickAsync(Now);}
    }
    public static async Task RunAsync(IReadOnlyList<FeatureDefinition> f,Action<bool,string> check)
    {
        foreach(var (key,id,kind,value) in new[]{("gummi-formation-step","gummi.formation_step",1,1d),
            ("gummi-auto-repair","gummi.auto_repair",2,5d),("gummi-disable-repair","gummi.auto_repair",2,0d),
            ("mission-drive-boost","mission.drive_factor",3,2d),("mission-drive-drought","mission.drive_factor",3,.5)})
        {
            var h=new Harness(f,kind<3);await h.Start(key);await h.Tick();var result=h.Game.NativeRequest(NativeRequestKind.RuntimeRules);
            check(h.Game.Count(id)==1&&h.Sink.IsFulfilled("r")&&result.Kind==kind&&result.Nonce!=0,key+": exact native receipt fulfills");
            var args=h.Game.Calls(id).Single();check(args.Length==2&&args[0]==value&&args[1]==result.Nonce,key+": bounded parameter plus private nonce");
            var waiting=new Harness(f,kind<3);waiting.Game.Set("rules.ready",7^(1<<(kind-1)));await waiting.Start(key);
            check(waiting.Game.Count(id)==0&&!waiting.Sink.IsFulfilled("r"),key+": own readiness bit is required");
            var pending=new Harness(f,kind<3);pending.Game.NativeAutoComplete=false;await pending.Start(key);await pending.Tick();
            check(!pending.Sink.IsFulfilled("r"),key+": accepted is not confirmed");
            pending.Game.FinishNative(NativeRequestKind.RuntimeRules);await pending.Tick();check(pending.Sink.IsFulfilled("r"),key+": confirmed action fulfills later");
            var lost=new Harness(f,kind<3);lost.Game.NativeLoseNextAck=true;await lost.Start(key);await lost.Tick(2);
            check(lost.Game.Count(id)==1&&!lost.Sink.IsFulfilled("r"),key+": lost acknowledgement is never replayed or charged");
            var wrong=new Harness(f,kind<3);wrong.Game.NativeAutoComplete=false;await wrong.Start(key);var initial=wrong.Game.NativeRequest(NativeRequestKind.RuntimeRules);
            wrong.Game.SetNativeResult(NativeRequestKind.RuntimeRules,initial.Serial,2,initial.Nonce,kind==1?2:1);await wrong.Tick();
            check(!wrong.Sink.IsFulfilled("r"),key+": matching nonce cannot acknowledge another rule kind");
            var bridge=new Harness(f,kind<3);bridge.Game.NativeAutoComplete=false;await bridge.Start(key);bridge.Game.ExpansionBridge++;await bridge.Tick();
            check(!bridge.Sink.IsFulfilled("r")&&bridge.Game.Count(id)==1,key+": new bridge does not reacquire or fulfill");
            var bad=new Harness(f,kind<3);bad.Game.Set("rules.ready",double.NaN);await bad.Start(key);check(bad.Game.Count(id)==0,key+": invalid readiness does not dispatch");
            if(kind>1)
            {
                var same=new Harness(f,kind<3);same.Game.Set(kind==2?"gummi.auto_repair_amount":"mission.drive_factor_current",value);await same.Start(key);
                check(same.Game.Count(id)==0&&!same.Sink.IsFulfilled("r"),key+": unchanged setting cannot consume points");
            }
            if(kind==3)
            {
                var noPlayer=new Harness(f,true);await noPlayer.Start(key);check(noPlayer.Game.Count(id)==0,key+": mission rule still needs field control");
            }
        }
        var small=new Harness(f,true);small.Game.Set("gummi.max_hp",4);await small.Start("gummi-auto-repair");
        check(small.Game.Count("gummi.auto_repair")==0,"Repair reward cannot exceed current maximum ship HP");
        check(EffectCatalog.All.Where(x=>x.Group=="runtime-rules").All(x=>x.DurationSeconds==0&&!x.ChangesSaveData),"Runtime settings have no fictitious time lease or save edit");
    }
}
