using KH2Trainer.Core;

namespace KH2Trainer.Twitch;

public static partial class EffectCatalog
{
    private static EffectDefinition RareGearTip() => new()
    {
        Key = "rare-gear-hunt", Group = "rare-gear-hunt", Title = "Rare Gear Hunt", TitleDe = "Raritätenjagd",
        Category = RewardCategory.Help, Cost = 450, MaxWaitSeconds = 15, AllowedRoles = EffectPlayerRoles.Sora,
        Features = ["world.current_world"],
        Prompt = "Find rare gear in this world. Shows an enemy, room, base odds and party odds when known. No source returns your points.",
        PromptDe = "Finde seltene Ausrüstung in dieser Welt. Zeigt Gegner, Raum, Basis- und verfügbare Gruppenchance. Ohne Quelle gibt es die Punkte zurück.",
        Check = ctx => RareGearReady(ctx, out _),
        Start = ctx =>
        {
            var ready = RareGearReady(ctx, out var hunts);
            if (ready.Kind != ReadinessKind.Ready) throw new EffectRejectedException(ready.Reason);
            ctx.Detail = hunts[ctx.Random.Next(hunts.Count)].Hint(ctx.Language == RewardLanguage.German);
            return Task.CompletedTask;
        }
    };

    private static Readiness RareGearReady(EffectContext ctx, out IReadOnlyList<RareGearHunt> hunts)
    {
        hunts = [];
        bool german = ctx.Language == RewardLanguage.German;
        var field = ctx.MaterialField;
        if (field.World == null || field.Room == null)
            return Readiness.Wait(german ? "Warte auf den aktuellen Aufenthaltsort." : "Waiting for a verified field location.");
        hunts = MaterialSources.LocalRareGear(field);
        return hunts.Count == 0 ? Readiness.Reject(german ? "Kein belegter seltener Ausrüstungsdrop in dieser Welt." : "No documented rare equipment drop in this world.") : Readiness.Ready;
    }
}
