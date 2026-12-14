using KH2Trainer.Core;

namespace KH2Trainer.Twitch;

public static partial class EffectCatalog
{
    private static EffectDefinition NextAbility() => new()
    {
        Key = "next-ability", Group = "next-ability", Title = "Next Level Ability", TitleDe = "Nächste Level-Ability",
        Cost = 300, Category = RewardCategory.Help, MaxWaitSeconds = 15, AllowedRoles = EffectPlayerRoles.Sora,
        Features = ["player.level_roadmap", "player.level", "experience"],
        Prompt = "Reveal Sora’s next ability on his chosen path, its level and the EXP left. Points return at level 99 or if the original table is unavailable.",
        PromptDe = "Zeigt Soras nächste Ability auf seinem Pfad, die Stufe und die fehlenden EXP. Auf Stufe 99 oder ohne Originaltabelle gibt es die Punkte zurück.",
        Check = ctx => NextAbilityReady(ctx, out _),
        Start = ctx =>
        {
            var ready = NextAbilityReady(ctx, out var progress);
            if (ready.Kind != ReadinessKind.Ready) throw new EffectRejectedException(ready.Reason);
            ctx.Detail = progress!.Tip(ctx.Language == RewardLanguage.German);
            return Task.CompletedTask;
        }
    };

    private static Readiness NextAbilityReady(EffectContext ctx, out SoraProgress? progress)
    {
        progress = ctx.LevelProgress;
        bool de = ctx.Language == RewardLanguage.German;
        if (progress is null) return Readiness.Wait(de
            ? "Warte auf Soras Pfad, EXP und die originale Stufentabelle."
            : "Waiting for Sora’s path, EXP and original level table.");
        return progress.Next is null ? Readiness.Reject(progress.Tip(de)) : Readiness.Ready;
    }
}
