using KH2Trainer.Core;

namespace KH2Trainer.Twitch;

public static partial class EffectCatalog
{
    private static EffectDefinition DriveTraining() => new()
    {
        Key = "drive-training", Group = "drive-training", Title = "Drive Training", TitleDe = "Drive-Training",
        AllowedRoles = EffectPlayerRoles.Sora, Category = RewardCategory.Help, Cost = 300, MaxWaitSeconds = 15,
        Features = ["form.training","combat.summontimer"],
        Prompt = "Reveal the next attainable form or summon level, EXP left and the standard bonus, if any. The active route takes priority. No transformation. Points return if none is trainable.",
        PromptDe = "Zeigt die nächste erreichbare Stufe einer Form oder Beschwörung, fehlende EXP und ggf. den regulären Bonus. Aktive Form zuerst. Keine Verwandlung. Ohne Trainingsziel gibt es die Punkte zurück.",
        Check = ctx => TrainingReady(ctx, out _),
        Start = ctx =>
        {
            var result = TrainingReady(ctx, out var routes);
            if (result.Kind != ReadinessKind.Ready) throw new EffectRejectedException(result.Reason);
            ctx.Detail = routes[ctx.Random.Next(routes.Count)].Assignment(ctx.Language == RewardLanguage.German);
            return Task.CompletedTask;
        }
    };

    private static Readiness TrainingReady(EffectContext ctx, out List<TrainingProgress> routes)
    {
        routes = [];
        bool de = ctx.Language == RewardLanguage.German;
        if (ctx.Training is not {} state || !state.ExpAllowed)
            return Readiness.Wait(de ? "Warte auf Soras Trainingsdaten und EXP-Freigabe." : "Waiting for verified training data and EXP gain.");
        bool Eligible(int i) => (i != 0 || !state.TimerHeld) && state.Get(i).CanAdvance;
        if (state.Active < 6 && Eligible(state.Active)) routes.Add(state.Get(state.Active));
        else for (int i = 0; i <= 5; ++i)
        {
            var p = state.Get(i);
            if (Eligible(i)) routes.Add(p);
        }
        if (routes.Count == 0 && state.TimerHeld && state.Get(0).CanAdvance)
            return Readiness.Reject(de ? "Der Beschwörungstimer wird voll gehalten." : "The summon timer is held full.");
        return routes.Count > 0 ? Readiness.Ready : Readiness.Reject(de
            ? "Alle Trainingsziele sind gesperrt oder an ihrer Stufengrenze."
            : "All routes are locked or at their level limit.");
    }
}
