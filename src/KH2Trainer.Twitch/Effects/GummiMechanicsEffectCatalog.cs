using KH2Trainer.Core;
namespace KH2Trainer.Twitch;
public static partial class EffectCatalog
{
    private static IEnumerable<EffectDefinition> GummiMechanicsEffects()
    {
        yield return GummiMechanic("gummi-medal-boost","Gummi Medal Boost","Gummi-Medaillenschub",RewardCategory.Help,"gummi.medal_boost",1,[10],
            "Adds ten progress units to the active flight's medal counter. Does not create a pickup or add pickup points.","Gibt dem Medaillenzähler des aktuellen Flugs zehn Fortschrittseinheiten. Erzeugt keine Pickups oder Pickup-Punkte.");
        yield return GummiMechanic("gummi-medal-penalty","Gummi Medal Penalty","Gummi-Medaillenstrafe",RewardCategory.Harm,"gummi.medal_penalty",2,[],
            "Applies the current mission's normal medal-level penalty without damaging ship HP. The best level reached remains recorded.","Wendet die normale Medaillenstrafe der aktuellen Mission an, ohne Schiffs-HP abzuziehen. Die bisherige Beststufe bleibt erhalten.");
        yield return GummiMechanic("gummi-drain-release","Release Drain","Drain entladen",RewardCategory.Funny,"gummi.drain_release",4,[],
            "Releases the installed Drain ability's absorbed shots during its eligible absorption phase.","Löst die Entladung der absorbierten Geschosse aus, wenn das eingebaute Drain gerade in einer geeigneten Absorptionsphase ist.");
    }
    private static EffectDefinition GummiMechanic(string key,string title,string de,RewardCategory category,string feature,int mask,double[] args,string prompt,string promptDe)=>new()
    {
        Key=key,Title=title,TitleDe=de,Category=category,Cost=1000,Prompt=prompt,PromptDe=promptDe,
        RequiresPlayerControl=false,ChangesSaveData=mask!=4,Group="gummi-mechanics",MaxWaitSeconds=60,
        Features=[feature,"gummi.mechanics_ready"],
        Check=ctx=>ctx.Read("gummi.mechanics_ready") is double ready && double.IsFinite(ready) && ready>=0 && ready<=7 && ready==Math.Truncate(ready) && ((int)ready&mask)!=0
            ? ctx.NativeRequestReadiness(NativeRequestKind.GummiMechanics) : Readiness.Wait("Waiting for an eligible Gummi flight action."),
        Start=ctx=>ctx.StartNativeRequestAsync(NativeRequestKind.GummiMechanics,feature,args),
        Monitor=ctx=>ctx.ObserveNativeRequest(),
    };
}
