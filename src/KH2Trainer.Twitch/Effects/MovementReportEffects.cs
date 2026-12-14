using KH2Trainer.Core;

namespace KH2Trainer.Twitch;

public static partial class EffectCatalog
{
    private static EffectDefinition MovementReport(bool jump)
    {
        string key = jump ? "jump-check" : "movement-ranks";
        return new()
        {
            Key = key, Group = key, Category = RewardCategory.Help, Cost = 300, MaxWaitSeconds = 15,
            Title = jump ? "Jump Check" : "Movement Ranks",
            TitleDe = jump ? "Sprung-Check" : "Bewegungsstufen",
            AllowedRoles = EffectPlayerRoles.Sora | EffectPlayerRoles.Roxas,
            Features = [MovementGrowth.Feature],
            Prompt = jump
                ? "See whether the game selects High Jump or the base height and compare the values in game units. Actual jumps can vary."
                : "Show all five effective movement ranks for Sora or Roxas. Rank 5 is a special state. A move can still be unavailable.",
            PromptDe = jump
                ? "Zeigt, ob das Spiel Sportsfreund oder die Grundhöhe wählt. Die angegebenen Spielwerte können vom nächsten Sprung abweichen."
                : "Zeigt die fünf wirksamen Bewegungsstufen von Sora oder Roxas. Stufe 5 ist ein Sonderfall. Einzelne Aktionen können trotzdem gesperrt sein.",
            Check = ctx => MovementReady(ctx, jump, out _),
            Start = ctx =>
            {
                var ready = MovementReady(ctx, jump, out var text);
                if (ready.Kind != ReadinessKind.Ready) throw new EffectDeferredException(ready.Reason);
                ctx.Detail = text;
                return Task.CompletedTask;
            }
        };
    }

    private static Readiness MovementReady(EffectContext ctx, bool jump, out string? detail)
    {
        bool de = ctx.Language == RewardLanguage.German;
        detail = null;
        if (ctx.Growth is not { } current || ctx.Gameplay.Role != (current.Roxas ? PlayerRole.Roxas : PlayerRole.Sora))
            return Readiness.Wait(de ? "Warte auf aktuelle Bewegungswerte." : "Waiting for current movement data.");
        detail = jump ? current.JumpTip(de) : current.Tip(de);
        return Readiness.Ready;
    }

    private static EffectDefinition GrowthObjective() => new()
    {
        Key = "growth-goal", Group = "growth-goal", Category = RewardCategory.Help, Cost = 300, MaxWaitSeconds = 15,
        Title = "Growth Goal", TitleDe = "Bewegungsziel",
        AllowedRoles = EffectPlayerRoles.Sora,
        Features = [MovementGrowth.Feature, "form.training"],
        Prompt = "Show how much EXP the active Drive form needs for Sora’s next growth ability. Points return if the target is unreachable. No form switch.",
        PromptDe = "Zeigt die fehlenden EXP der aktiven Drive-Form für Soras nächste Bewegungsfähigkeit. Ohne erreichbares Ziel gibt es die Punkte zurück. Kein Formwechsel.",
        Check = ctx => GrowthReady(ctx, out _),
        Start = ctx =>
        {
            var ready = GrowthReady(ctx, out var text);
            if (ready.Kind == ReadinessKind.Wait) throw new EffectDeferredException(ready.Reason);
            if (ready.Kind != ReadinessKind.Ready) throw new EffectRejectedException(ready.Reason);
            ctx.Detail = text;
            return Task.CompletedTask;
        }
    };

    private static Readiness GrowthReady(EffectContext ctx, out string? detail)
    {
        bool de = ctx.Language == RewardLanguage.German;
        detail = null;
        if (ctx.Gameplay.Role != PlayerRole.Sora || ctx.GrowthGoal is not { } goal)
            return Readiness.Wait(de ? "Warte auf übereinstimmende Form- und Trainingsdaten."
                : "Waiting for matching form and training data.");
        if (!goal.Reachable)
            return Readiness.Reject(de ? "Keine aktive Drive-Form mit erreichbarem Bewegungsziel."
                : "No active Drive form with a reachable growth ability.");
        detail = goal.Tip(de);
        return Readiness.Ready;
    }
}
