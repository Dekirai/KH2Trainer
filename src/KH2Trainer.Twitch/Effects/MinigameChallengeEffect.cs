using KH2Trainer.Core;

namespace KH2Trainer.Twitch;

public static partial class EffectCatalog
{
    private static EffectDefinition MinigameChallenge() => new()
    {
        Key="minigame-challenge", Title="Jiminy’s Challenge", TitleDe="Jiminys Herausforderung",
        Prompt="Shows an open minigame objective from Jiminy’s Journal, its world and your last recorded best. Your current world takes priority.",
        PromptDe="Zeigt ein offenes Minispielziel aus Jiminys Tagebuch, die Welt und deinen letzten Rekord. Deine aktuelle Welt hat Vorrang.",
        Category=RewardCategory.Help, Cost=400, MaxWaitSeconds=15, Group="minigame-challenge",
        AllowedRoles=EffectPlayerRoles.FieldPlayers, Features=["journal.minigame_hint"],
        Check=ctx=>MinigameHint(ctx,out _),
        Start=ctx=>
        {
            var check=MinigameHint(ctx,out var detail);
            if(check.Kind!=ReadinessKind.Ready) throw new EffectRejectedException(check.Reason);
            ctx.Detail=detail;
            return Task.CompletedTask;
        }
    };
    private static Readiness MinigameHint(EffectContext ctx,out string detail)
    {
        detail="";
        bool german=ctx.Language==RewardLanguage.German;
        var packed=ctx.Read("journal.minigame_hint");
        if(packed==0) return Readiness.Reject(german ? "Derzeit ist kein gelistetes Minispielziel offen." : "No listed minigame challenge is open.");
        if(packed is not double key || !MinigameJournal.TryHint(key,german,out detail,includeMaterialReward:true))
            return Readiness.Wait(german ? "Warte auf Jiminys bestätigten Tagebuchstand." : "Waiting for a confirmed journal update.");
        return Readiness.Ready;
    }
}
