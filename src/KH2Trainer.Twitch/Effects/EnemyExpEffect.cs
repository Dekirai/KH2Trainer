using KH2Trainer.Core;

namespace KH2Trainer.Twitch;

public static partial class EffectCatalog
{
    private static EffectDefinition EnemyExp() => new()
    {
        Key = "enemy-exp", Group = "enemy-exp", Title = "EXP Check", TitleDe = "EXP-Check",
        AllowedRoles = EffectPlayerRoles.Sora | EffectPlayerRoles.Roxas, Cost = 300, Category = RewardCategory.Help,
        Features = ["combat.enemy_exp", "damage.target.param_id", "experience"], MaxWaitSeconds = 15,
        Prompt = "Forecast EXP from the manually locked target. Shows a conditional player bonus or an estimate to Sora’s next level. No EXP granted. No valid award refunds the points.",
        PromptDe = "Zeigt die EXP für das manuell anvisierte Ziel und einen möglichen Boost oder den Weg zu Soras nächster Stufe. Vergibt keine EXP. Fehlt ein gültiges Ziel mit EXP, gibt es die Punkte zurück.",
        Check = ctx => EnemyExpReady(ctx, out _),
        Start = ctx =>
        {
            var ready = EnemyExpReady(ctx, out var forecast);
            if (ready.Kind != ReadinessKind.Ready) throw new EffectRejectedException(ready.Reason);
            ctx.Detail = forecast!.Tip(ctx.Language == RewardLanguage.German);
            return Task.CompletedTask;
        }
    };
    private static Readiness EnemyExpReady(EffectContext ctx, out EnemyExperience? forecast)
    {
        forecast = ctx.EnemyForecast;
        bool de = ctx.Language == RewardLanguage.German;
        if (forecast == null) return Readiness.Wait(de
            ? "Warte auf einen manuell anvisierten Gegner und bestätigte EXP-Daten."
            : "Waiting for a manual enemy lock and verified EXP data.");
        return forecast.HasAward ? Readiness.Ready : Readiness.Reject(forecast.Reason(de));
    }
}
