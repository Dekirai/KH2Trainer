using KH2Trainer.Core;

namespace KH2Trainer.Twitch;

public static partial class EffectCatalog
{
    private static EffectDefinition ChestSweep() => new()
    {
        Key = "chest-sweep", Group = "chest-sweep", Title = "Chest Sweep", TitleDe = "Schatzrunde",
        Category = RewardCategory.Help, Cost = 400, MaxWaitSeconds = 15,
        AllowedRoles = EffectPlayerRoles.Sora | EffectPlayerRoles.Roxas, Features = ["journal.material_chest_checklist","world.current_world"],
        Prompt = "Challenge the player to open the remaining material chests in one room of this world. The current room comes first. Other rooms may require story progress. Completed worlds refund points.",
        PromptDe = "Öffne alle übrigen Materialtruhen in einem Raum dieser Welt. Der aktuelle Raum hat Vorrang. Andere Räume können Storyfortschritt erfordern. Ist alles geöffnet, gibt es die Punkte zurück.",
        Check = ctx => ChestTargets(ctx, out _, out _),
        Start = ctx =>
        {
            var ready = ChestTargets(ctx, out var targets, out var flags);
            if (ready.Kind != ReadinessKind.Ready) throw new EffectRejectedException(ready.Reason);
            ctx.Detail = targets[ctx.Random.Next(targets.Count)].Assignment(flags, ctx.Language == RewardLanguage.German);
            return Task.CompletedTask;
        }
    };

    private static Readiness ChestTargets(EffectContext ctx, out IReadOnlyList<ChecklistRoom> targets, out MaterialChestFlags flags)
    {
        var field = ctx.MaterialField;
        bool german = ctx.Language == RewardLanguage.German;
        targets = []; flags = default;
        if (field.World is not (>= 1 and <= 18) || field.Room == null || field.Chests is not {} valid)
            return Readiness.Wait(german ? "Warte auf Ort und bestätigten Truhenstand." : "Waiting for a verified location and chest progress.");
        flags = valid;
        targets = MaterialChestChecklist.Targets(field);
        return targets.Count > 0 ? Readiness.Ready : Readiness.Reject(german ?
            "Keine ungeöffnete Materialtruhe in dieser Welt." : "No unopened material chest in this world.");
    }
}
