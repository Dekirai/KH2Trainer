using KH2Trainer.Core;

namespace KH2Trainer.Twitch;

public static partial class EffectCatalog
{
    private static EffectDefinition PartyForecast() => new()
    {
        Key = "party-levels", Group = "party-levels", Title = "Party Level Up", TitleDe = "Gruppenaufstieg",
        Cost = 300, Category = RewardCategory.Help, MaxWaitSeconds = 15,
        AllowedRoles = EffectPlayerRoles.Sora | EffectPlayerRoles.Roxas,
        Features = ["party.next_levels", "world.current_world", "experience"],
        Prompt = "Who in this world's saved party levels next? Preview EXP left and base stat gains. No XP granted. Points return if EXP is blocked or no target is ready.",
        PromptDe = "Wer in der gespeicherten Weltgruppe steigt zuerst auf? Zeigt fehlende EXP und Grundwertzuwachs. Vergibt keine EXP. Bei EXP-Sperre oder ohne gültiges Ziel gibt es die Punkte zurück.",
        Check = ctx => PartyReady(ctx, out _),
        Start = ctx =>
        {
            var ready = PartyReady(ctx, out var detail);
            if (ready.Kind != ReadinessKind.Ready) throw new EffectRejectedException(ready.Reason);
            ctx.Detail = detail!;
            return Task.CompletedTask;
        }
    };
    private static Readiness PartyReady(EffectContext ctx, out string? detail)
    {
        bool de = ctx.Language == RewardLanguage.German;
        var party = ctx.PartyProgress;
        detail = party?.Tip(de);
        if (party is null) return Readiness.Wait(de
            ? "Warte auf die Weltgruppe und bestätigte Stufen."
            : "Waiting for a saved world party and verified levels.");
        return detail == null ? Readiness.Reject(party.Reason(de)) : Readiness.Ready;
    }
}
