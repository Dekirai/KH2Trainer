using KH2Trainer.Core;
using KH2Trainer.Twitch;

internal static class MinigameChallengeRewardTests
{
    private static double Hint(int game,int kind,uint raw) => ((long)kind<<38)|((long)raw<<6)|(long)(game+1);
    public static async Task RunAsync(IReadOnlyList<FeatureDefinition> features, Action<bool,string> check)
    {
        const string key="minigame-challenge", feature="journal.minigame_hint";
        var at=DateTimeOffset.UnixEpoch;
        var map=new FeatureMap(features);
        (FakeGame game,FakeSink sink,EffectEngine engine,TwitchSettings settings) Create(RewardLanguage language,double? hint,PlayerRole role)
        {
            var game=new FakeGame(features) {Gameplay=new GameplayState(true,role,GameplayBlockers.None)};
            if(hint is double val) game.Set(feature,val); else game.Values.Remove(map.Get(feature).ValueSlot);
            var sink=new FakeSink();var settings=new TwitchSettings{Language=language};
            var engine=new EffectEngine(game,map,EffectCatalog.All,k=>RewardResolver.Options(EffectCatalog.Find(k)!,settings),
                ()=>RewardResolver.Engine(settings),sink,_=>{},_=>Task.CompletedTask);
            engine.Submit(new("quest",key,"Viewer","",at));
            return (game,sink,engine,settings);
        }

        check(MinigameJournal.Targets.Select(t=>t.Id).Distinct().Count()==40 &&
            MinigameJournal.Targets.Count(t=>t.Unit=="time")==11 && MinigameJournal.Targets.Count(t=>t.Unit=="swings")==1,
            "all 40 original scored tasks have a distinct game ID and original unit");
        foreach(var t in MinigameJournal.Targets)
        {
            check(t.NameDe.Length>0&&t.NameEn.Length>0&&t.TargetDe.Length>0&&t.TargetEn.Length>0&&
                !(t.NameDe+t.NameEn+t.TargetDe+t.TargetEn).Any(c=>c is '{' or '}'||char.IsControl(c)),
                "all bilingual original targets and game names are free of embedded game controls");
            foreach(bool german in new[]{false,true})
            {
                var packed=Hint(t.Id,1,0);
                bool ok=MinigameJournal.TryHint(packed,german,out var local) &&
                    MinigameJournal.TryHint(packed,german,out var rewardText,includeMaterialReward:true) &&
                    (t.Id is >=28 and <=39 ? MushroomPrizes.JournalReward(t.Id,german) is string prize &&
                        rewardText==local+" · "+prize : rewardText==local);
                check(ok,"only mushroom reward texts append one localized journal-target prize");
            }
        }
        foreach(var expected in new[]{
            (RewardLanguage.English,PlayerRole.Sora,Hint(14,4,841),"Jiminy’s Challenge","Twilight Town · Mail Delivery · Complete within 14 seconds · 0:14.01"),
            (RewardLanguage.German,PlayerRole.Roxas,Hint(14,4,899),"Jiminys Herausforderung","Twilight Town · Briefpost · Innerhalb von 14 Sekunden abschließen · 0:14,98"),
            (RewardLanguage.English,PlayerRole.Mickey,Hint(16,6,6),"Jiminy’s Challenge","Twilight Town · Junk Sweep · Finish in 5 swings or fewer · 6 swings"),
        })
        {
            var h=Create(expected.Item1,expected.Item3,expected.Item2);
            await h.engine.TickAsync(at.AddSeconds(1));
            check(h.sink.IsFulfilled("quest")&&h.game.Commands.Count==0,"open challenge fulfills without commands from each field role");
            var toast=RewardResolver.Overlay(h.engine,h.settings).Events.Single();
            check(toast.Text==$"Viewer: {expected.Item4} · {expected.Item5}","localized OBS hint includes world, original objective and correct personal-best unit");
        }
        foreach(var sample in new[]{
            (RewardLanguage.German,28,3,69u,"70","Am Tagebuchziel gibt es unter anderem 1× Ruhekristall."),
            (RewardLanguage.English,28,3,69u,"70","The journal target awards 1× Tranquility Crystal among its materials."),
            (RewardLanguage.German,32,4,601u,"0:10,01",MushroomPrizes.JournalReward(32,true)!),
        })
        {
            var h=Create(sample.Item1,Hint(sample.Item2,sample.Item3,sample.Item4),PlayerRole.Sora);
            await h.engine.TickAsync(at.AddSeconds(1));
            var toast=RewardResolver.Overlay(h.engine,h.settings).Events.Single();
            check(h.sink.IsFulfilled("quest")&&h.game.Commands.Count==0&&toast.WrapText&&toast.Text.Contains(sample.Item5,StringComparison.Ordinal) &&
                toast.Text.EndsWith(" · "+sample.Item6,StringComparison.Ordinal),
                "a mushroom challenge overlay shows its point or time goal and its verified localized material");
        }
        var cup=MinigameJournal.Targets.Single(t=>t.Id==0);
        check(MinigameJournal.Best(cup,new(MinigameProgress.Open,2,7),true)=="Runde 7" &&
            MinigameJournal.Best(cup,new(MinigameProgress.Open,3,2000),true)=="2.000 Punkte",
            "a cup can carry either an interim round or a final point result");
        check(MinigameJournal.Best(cup,new(MinigameProgress.Open,1,0),true)=="Noch kein Rekord","registered does not invent a zero record");
        check(MinigameJournal.Best(cup,new(MinigameProgress.Revealed,0,0),true)=="—","unlocked spoilers carry no record");
        foreach(double bad in new[]{-1,0.5,double.PositiveInfinity,double.NaN,(double)(4L<<40),(double)(1L<<40|7L<<32),1d})
            check(!MinigameJournal.TryRecord(bad,out _),"malformed record states are rejected");
        var done=Create(RewardLanguage.German,0,PlayerRole.Sora);
        await done.engine.TickAsync(at.AddSeconds(1));
        check(done.sink.IsRefunded("quest")&&done.game.Commands.Count==0&&RewardResolver.Overlay(done.engine,done.settings).Events.Count==0,
            "an empty challenge list refunds and publishes no toast");
        var mutable=new FakeGame(features);
        var definition=EffectCatalog.Find(key)!;
        var admission=new EffectContext(definition,new("race",key,"Viewer","",at),0,0,mutable,map,new Random(1),_=>Task.CompletedTask);
        mutable.Set(feature,Hint(14,4,841));
        check(definition.Check!(admission).Kind==ReadinessKind.Ready,"open record is eligible at admission");
        mutable.Set(feature,0);
        try { await definition.Start(admission);check(false,"completion before dispatch must refund"); }
        catch(EffectRejectedException) {check(admission.Detail==null&&mutable.Commands.Count==0,"completion after admission produces no stale hint");}
        mutable.Set(feature,Hint(16,6,6));
        await definition.Start(admission);
        check(admission.Detail?.Contains("Junk Sweep")==true,"dispatch reads the current published task again");
        foreach(double? missing in new double?[]{null,double.NaN,-1,0.1,41,(7L<<38)+1})
        {
            var h=Create(RewardLanguage.English,missing,PlayerRole.Sora);
            await h.engine.TickAsync(at.AddSeconds(1));
            check(!h.sink.IsFulfilled("quest")&&h.engine.PendingEffects.Count==1,"missing and invalid hints remain queued");
            await h.engine.TickAsync(at.AddSeconds(17));
            check(h.sink.IsRefunded("quest")&&h.game.Commands.Count==0,"unavailable minigame hint expires and refunds");
        }
    }
}
