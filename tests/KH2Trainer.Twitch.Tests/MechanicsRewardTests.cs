using KH2Trainer.Core;
using KH2Trainer.Twitch;
internal static class MechanicsRewardTests
{
    private static readonly (string Key, MechanicKind Kind, string Feature)[] Cases =
    [ ("heavy-brush",MechanicKind.Brush,"attack.brush.start"), ("gentle-brush",MechanicKind.Brush,"attack.brush.start"),
      ("heavy-dice",MechanicKind.Dice,"attack.dice.start"), ("gentle-dice",MechanicKind.Dice,"attack.dice.start"),
      ("rapid-cards",MechanicKind.Card,"attack.card.start"), ("gentle-cards",MechanicKind.Card,"attack.card.start"),
      ("enemy-heavy-knockback",MechanicKind.HitMovement,"combat.mechanics_movement"),
      ("enemy-high-launch",MechanicKind.HitMovement,"combat.mechanics_movement"),
      ("enemy-contact-echo",MechanicKind.ContactEcho,"combat.mechanics_contact") ];
    private sealed class Harness
    {
        public FakeGame Game { get; }
        public readonly FakeSink Sink = new();
        public readonly TwitchSettings Settings = new();
        public EffectEngine Engine { get; }
        public DateTimeOffset Now = new(2026,11,2,20,0,0,TimeSpan.Zero);
        public Harness(IReadOnlyList<FeatureDefinition> features)
        {
            Game = new(features);
            Engine = new(Game,new(features),EffectCatalog.All,key=>RewardResolver.Options(EffectCatalog.Find(key)!,Settings),
                ()=>RewardResolver.Engine(Settings),Sink,_=>{},_=>Task.CompletedTask,new Random(5));
        }
        public async Task Start(string key) { Engine.Submit(new("a",key,"Viewer","",Now)); await Tick(); }
        public Task Tick(double seconds=.25) { Now=Now.AddSeconds(seconds); return Engine.TickAsync(Now); }
    }
    public static async Task RunAsync(IReadOnlyList<FeatureDefinition> features, Action<bool,string> check)
    {
        foreach (var (key,kind,feature) in Cases)
        {
            var h=new Harness(features); await h.Start(key); var sample=h.Game.Mechanics(kind);
            check(sample.Active && sample.Owner!=0 && h.Sink.IsFulfilled("a") && h.Game.Count(feature)==1,$"{key}: confirmed owned mechanic fulfills once");
            var call=h.Game.Calls(feature).Single();check(call.Length==(kind==MechanicKind.ContactEcho?5:8),$"{key}: correct bounded wire payload");
            await h.Engine.StopAllAsync("stop",h.Now);
            check(h.Game.Mechanics(kind).State==0 && h.Engine.PendingCleanupCount==0,$"{key}: StopAll releases only its lease");
        }
        foreach(var (key,kind,feature) in Cases.Where(x=>x.Key is "heavy-dice" or "enemy-high-launch"))
        {
            foreach(string takeover in new[]{"manual","foreign","bridge","native end"})
            {
                var h=new Harness(features);await h.Start(key);
                if(takeover=="native end")h.Game.EndMechanic(kind);
                else h.Game.SetMechanic(kind,owner:takeover=="manual"?0UL:77UL);
                if(takeover=="bridge")h.Game.ExpansionBridge++;
                await h.Tick();await h.Tick(2);
                check(h.Engine.ActiveEffects.Count==0&&h.Engine.PendingCleanupCount==0&&h.Game.Count(feature)==1,$"{key}: {takeover} ends without reacquire");
                if(takeover!="native end")check(h.Game.Mechanics(kind).State!=0,$"{key}: {takeover} ownership survives cleanup");
            }
            var pending=new Harness(features);await pending.Start(key);pending.Game.MechanicsReleasePending=true;
            await pending.Engine.StopAllAsync("stop",pending.Now);
            check(pending.Engine.PendingCleanupCount>0,$"{key}: delayed restore remains tracked");
            pending.Game.MechanicsReleasePending=false;pending.Game.Gameplay=new(true,PlayerRole.Sora,GameplayBlockers.Loading);pending.Game.SceneReady=false;
            await pending.Tick(2);
            check(pending.Engine.PendingCleanupCount==0&&pending.Game.Mechanics(kind).State==0,$"{key}: cleanup continues during loading");
            var lost=new Harness(features);lost.Game.NativeLoseNextAck=true;await lost.Start(key);await lost.Tick(2);
            check(lost.Game.Count(feature)==1&&!lost.Sink.IsFulfilled("a")&&lost.Game.Mechanics(kind).State==0,$"{key}: lost acknowledgement is not repeated or charged");
            var manual=new Harness(features);manual.Game.SetMechanic(kind);await manual.Start(key);
            check(manual.Game.Count(feature)==0&&!manual.Sink.IsFulfilled("a"),$"{key}: waits for manual owner");
            var absent=new Harness(features);absent.Game.MechanicsAvailable=false;await absent.Start(key);
            check(absent.Game.Count(feature)==0,$"{key}: missing fresh ownership prevents dispatch");
            var queued=new Harness(features);queued.Game.NativeQueueWithoutAck=true;await queued.Start(key);
            check(queued.Engine.PendingCleanupCount>0&&!queued.Sink.IsFulfilled("a"),$"{key}: pending acknowledgement keeps ordered cleanup");
            queued.Game.CompleteQueuedExpansion();await queued.Tick(2);
            check(queued.Game.Count(feature)==1&&queued.Game.Mechanics(kind).State==0&&queued.Engine.PendingCleanupCount==0,$"{key}: delayed acquisition is released without retry");
            var ignored=new Harness(features);ignored.Game.MechanicsAcceptWithoutApplying=true;await ignored.Start(key);await ignored.Tick(2);
            check(ignored.Game.Count(feature)==1&&!ignored.Sink.IsFulfilled("a")&&ignored.Engine.PendingCleanupCount==0,$"{key}: ACK without ownership cannot fulfill");
        }
        var gift=new Harness(features);await gift.Start("drop-carried-gift");await gift.Tick();
        check(gift.Game.Count("gift.drop")==1&&gift.Sink.IsFulfilled("a")&&gift.Game.Calls("gift.drop").Single()[0]==1,"Gift reward asks for one gift and requires its correlated result");
        var none=new Harness(features);none.Game.Set("gift.carried",0);await none.Start("drop-carried-gift");
        check(none.Game.Count("gift.drop")==0&&!none.Sink.IsFulfilled("a"),"Gift reward waits for a carried gift");
        var uncertain=new Harness(features);uncertain.Game.NativeLoseNextAck=true;await uncertain.Start("drop-carried-gift");await uncertain.Tick(2);
        check(uncertain.Game.Count("gift.drop")==1&&!uncertain.Sink.IsFulfilled("a"),"Uncertain gift request is never repeated");
    }
}
