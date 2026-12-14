using KH2Trainer.Core;

namespace KH2Trainer.Twitch;

public sealed partial class EffectContext
{
    public RewardLanguage Language { get; init; }
}

public static partial class EffectCatalog
{
    private static EffectDefinition TreasureHint() => new()
    {
        Key = "treasure-hint", Title = "Treasure Map", TitleDe = "Schatzkarte",
        Category = RewardCategory.Help, Cost = 400, Group = "treasure-hint", MaxWaitSeconds = 15,
        AllowedRoles = EffectPlayerRoles.FieldPlayers, Features = ["journal.treasure_hint"],
        Prompt = "Reveals the location and item of a missing chest currently listed in Jiminy’s Journal. Prefers the current room. Points are refunded if none remain.",
        PromptDe = "Verrät den Raum und Inhalt einer noch ungeöffneten Truhe aus Jiminys Tagebuch. Der aktuelle Raum hat Vorrang. Sind alle gelisteten Truhen geöffnet, bekommst du deine Punkte zurück.",
        Check = ctx => TreasureHintReady(ctx, out _),
        Start = ctx =>
        {
            var ready = TreasureHintReady(ctx, out var text);
            if (ready.Kind != ReadinessKind.Ready) throw new EffectRejectedException(ready.Reason);
            ctx.Detail = text;
            return Task.CompletedTask;
        }
    };

    private static Readiness TreasureHintReady(EffectContext ctx, out string text)
    {
        text = string.Empty;
        bool german = ctx.Language == RewardLanguage.German;
        double? value = ctx.Read("journal.treasure_hint");
        if (value == 0) return Readiness.Reject(german ? "Alle aktuell gelisteten Truhen dieser Tagebuchwelt sind geöffnet." : "No missing listed chest in this journal world.");
        if (value is not double key || !TreasureHints.TryDescribe(key, german, out text))
            return Readiness.Wait(german ? "Warte auf einen bestätigten Schatzhinweis." : "Waiting for a verified treasure hint.");
        return Readiness.Ready;
    }
}
