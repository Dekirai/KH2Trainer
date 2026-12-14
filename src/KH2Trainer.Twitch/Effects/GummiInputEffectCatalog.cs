using KH2Trainer.Core;
namespace KH2Trainer.Twitch;
public static partial class EffectCatalog
{
    private static IEnumerable<EffectDefinition> GummiInputEffects()
    {
        yield return new()
        {
            Key="gummi-drain-hold",Title="Hold Gummi Drain",TitleDe="Gummi-Drain halten",Category=RewardCategory.Help,Cost=1400,
            Prompt="Holds the installed Drain ability for {duration}s after absorption starts. Normal player input resumes afterwards; no ability is unlocked or equipped.",
            PromptDe="Hält die eingebaute Drain-Fähigkeit nach Beginn des Absorbierens für {duration}s. Danach gilt wieder die Spielereingabe. Schaltet keine Fähigkeit frei.",
            DurationSeconds=10,MaxDurationSeconds=30,CanExtend=false,MaxWaitSeconds=45,Group="gummi-drain-hold",RequiresPlayerControl=false,
            Features=["gummi.drain_hold","gummi.drain_hold_stop","gummi.drain_hold_state"],
            Check=ctx=>ctx.GummiDrainStartReadiness,
            CheckAfterRelease=(ctx,releasing)=>releasing.Definition.Group=="gummi-drain-hold"?Readiness.Ready:ctx.GummiDrainStartReadiness,
            ActiveCheck=ctx=>ctx.GummiDrainActiveReadiness,Start=ctx=>ctx.StartGummiDrainAsync(),
        };
        yield return new()
        {
            Key="gummi-barrel-roll",Title="Gummi Barrel Roll",TitleDe="Gummischiff-Rolle",Category=RewardCategory.Funny,Cost=800,
            Prompt="Requests one normal barrel roll in a suitable Gummi flight. Current movement determines its direction. Waits until an existing roll has ended.",
            PromptDe="Löst in einem passenden Gummiflug eine normale Rolle aus. Die aktuelle Bewegung bestimmt die Richtung. Wartet das Ende einer laufenden Rolle ab.",
            RequiresPlayerControl=false,MaxWaitSeconds=45,Group="gummi-roll",Features=["gummi.barrel_roll","gummi.roll_cancel","gummi.input_ready"],
            Check=ctx=>ctx.Read("gummi.input_ready") is double mask&&double.IsFinite(mask)&&mask>=0&&mask<=3&&mask==Math.Truncate(mask)&&((int)mask&2)!=0
                ?ctx.NativeRequestReadiness(NativeRequestKind.GummiRoll):Readiness.Wait("Waiting for a Gummi ship ready to roll."),
            Start=ctx=>ctx.StartNativeRequestAsync(NativeRequestKind.GummiRoll,"gummi.barrel_roll"),
            Monitor=ctx=>ctx.ObserveNativeRequest(),CancelPending=ctx=>ctx.CancelNativeRequestAsync(),
        };
    }
}
