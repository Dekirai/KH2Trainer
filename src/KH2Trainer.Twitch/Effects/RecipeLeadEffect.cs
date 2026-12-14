using KH2Trainer.Core;

namespace KH2Trainer.Twitch;

public static partial class EffectCatalog
{
    private static EffectDefinition RecipeLead() => new()
    {
        Key = "recipe-lead", Group = "recipe-lead", Title = "Recipe Trail", TitleDe = "Rezeptspur",
        Category = RewardCategory.Help, Cost = 300, MaxWaitSeconds = 15, AllowedRoles = EffectPlayerRoles.Sora,
        Features = ["synthesis.planner"],
        Prompt = "Shows the original source of a recipe still unregistered at the workshop. Nearby sources come first. Points return if all 16 are registered.",
        PromptDe = "Zeigt die Originalquelle einer beim Mogry noch unregistrierten Rezeptschrift. Nahe Fundorte haben Vorrang. Sind alle 16 registriert, gehen die Punkte zurück.",
        Check = ctx => RecipeLeadReady(ctx, out _),
        Start = ctx =>
        {
            var ready = RecipeLeadReady(ctx, out var choices);
            if (ready.Kind != ReadinessKind.Ready) throw new EffectRejectedException(ready.Reason);
            ctx.Detail = choices[ctx.Random.Next(choices.Count)].Hint(ctx.Language == RewardLanguage.German);
            return Task.CompletedTask;
        }
    };

    private static Readiness RecipeLeadReady(EffectContext ctx, out IReadOnlyList<RecipeSource> choices)
    {
        bool de = ctx.Language == RewardLanguage.German;
        var field = ctx.MaterialField;
        choices = RecipeSources.Unregistered(field);
        if (!field.RegisteredRecipes.HasValue)
            return Readiness.Wait(de ? "Warte auf den Rezeptstatus beim Mogry." : "Waiting for workshop recipe registration.");
        return choices.Count > 0 ? Readiness.Ready : Readiness.Reject(de
            ? "Alle 16 Rezeptschriften sind beim Mogry registriert." : "All 16 recipe items are registered at the workshop.");
    }
}
