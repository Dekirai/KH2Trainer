using KH2Trainer.Core;

namespace KH2Trainer.Twitch;

public static partial class EffectCatalog
{
    private static EffectDefinition MaterialHuntTip() => new()
    {
        Key = "material-hunt", Group = "material-hunt", Title = "Material Hunt", TitleDe = "Materialjagd",
        Category = RewardCategory.Help, Cost = 350, MaxWaitSeconds = 15, AllowedRoles = EffectPlayerRoles.Sora,
        Features = ["synthesis.planner", "world.current_world"],
        Prompt = "Find a scarce material in this world. Shows an enemy, room, base odds and party odds when known. No source returns your points.",
        PromptDe = "Finde ein knappes Material in dieser Welt. Zeigt Gegner, Raum, Basis- und verfügbare Gruppenchance. Ohne Quelle gibt es die Punkte zurück.",
        Check = ctx => HuntReady(ctx, out _),
        Start = ctx =>
        {
            var ready = HuntReady(ctx, out var hunts);
            if (ready.Kind != ReadinessKind.Ready) throw new EffectRejectedException(ready.Reason);
            ctx.Detail = hunts[ctx.Random.Next(hunts.Count)].Hint(ctx.Language == RewardLanguage.German);
            return Task.CompletedTask;
        }
    };

    private static Readiness HuntReady(EffectContext ctx, out IReadOnlyList<MaterialHunt> hunts)
    {
        hunts = [];
        bool german = ctx.Language == RewardLanguage.German;
        var field = ctx.MaterialField;
        if (!field.HasWarehouse || field.World == null || field.Room == null)
            return Readiness.Wait(german ? "Warte auf Mogry-Lager und Aufenthaltsort." : "Waiting for workshop stock and field location.");
        hunts = MaterialSources.LocalHunts(field);
        return hunts.Count == 0 ? Readiness.Reject(german ? "Kein geeigneter Materialfund in dieser Welt." : "No suitable material source in this world.") : Readiness.Ready;
    }
}
