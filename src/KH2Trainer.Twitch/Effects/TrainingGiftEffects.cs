using KH2Trainer.Core;

namespace KH2Trainer.Twitch;

public static partial class EffectCatalog
{
    internal static bool IsTrainingGift(string key) => key is "form-level-gift" or "summon-level-gift";

    private static EffectDefinition TrainingPromotion(bool summon)
    {
        string feature = summon ? TrainingGift.SummonFeature : TrainingGift.DriveFeature;
        return new()
        {
            Key = summon ? "summon-level-gift" : "form-level-gift",
            Title = summon ? "Summon Level +1" : "Drive Level +1",
            TitleDe = summon ? "Beschwörung +1 Stufe" : "Drive-Form +1 Stufe",
            Prompt = summon
                ? "Raise summons by one level with base Sora or an active summon. Changes save data. Points return if unavailable or capped."
                : "Raise the active, normally entered form by one level. Changes save data. Points return if the form changes, is locked or capped.",
            PromptDe = summon
                ? "Erhöht die Beschwörungsstufe um eins bei normalem Sora oder einer Beschwörung. Ändert Spieldaten. Ohne gültiges Ziel gibt es die Punkte zurück."
                : "Erhöht die regulär aktive Drive-Form um eine Stufe. Ändert Spieldaten. Bei Formwechsel, Sperre oder Stufenlimit gibt es die Punkte zurück.",
            Group = "training-promotion", Category = RewardCategory.Help, Cost = 5000,
            ChangesSaveData = true, MaxWaitSeconds = 5, AllowedRoles = EffectPlayerRoles.Sora,
            Features = [feature, "form.training"],
            Check = ctx => CheckGift(ctx, feature),
            Start = async ctx =>
            {
                var ready = CheckGift(ctx, feature);
                if (ready.Kind != ReadinessKind.Ready || ctx.Redemption.BoundGift is not {} gift)
                    throw new EffectRejectedException(ready.Reason);
                try { await ctx.RunAsync(feature, gift.Arguments); }
                catch (Exception e)
                {
                    // A transport failure can mean that an answer, not the command, was lost.
                    // Ordinary temporary refusals are retried by the engine. A gift must not be.
                    throw new EffectRejectedException(ctx.Language == RewardLanguage.German
                        ? $"Keine Bestätigung. Stufe prüfen. Kein neuer Versuch. {e.Message}"
                        : $"Unconfirmed. Check the level. No retry. {e.Message}");
                }
                ctx.Detail = gift.Detail(ctx.Language == RewardLanguage.German);
            }
        };
    }

    private static Readiness CheckGift(EffectContext ctx, string feature) =>
        ctx.Redemption.BoundGift is {} bound && bound.Feature == feature && ctx.CurrentGift == bound
        ? Readiness.Ready
        : Readiness.Reject(ctx.Language == RewardLanguage.German
            ? "Das ursprüngliche Trainingsziel ist nicht mehr verfügbar."
            : "The original training target is no longer available.");
}
