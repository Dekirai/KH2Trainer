using KH2Trainer.Core;

namespace KH2Trainer.Twitch;

public static partial class EffectCatalog
{
    private static EffectDefinition ElementScanReward() => new()
    {
        Key = "element-scan", Group = "element-scan", Title = "Element Scan", TitleDe = "Element-Scan",
        AllowedRoles = EffectPlayerRoles.Sora | EffectPlayerRoles.Roxas, Cost = 300, Category = RewardCategory.Help,
        Features = ["combat.element_scan", "damage.target.param_id", "damage.target.status_users",
            "damage.target.physical", "damage.target.fire", "damage.target.blizzard", "damage.target.thunder",
            "damage.target.dark", "damage.target.light", "damage.target.general"], MaxWaitSeconds = 15,
        Prompt = "Shows the highest and zero target factors for standard hits on the manually locked enemy. Actual damage may differ. No valid lock within 15 seconds refunds the points.",
        PromptDe = "Zeigt die höchsten und alle Nullfaktoren für Standardtreffer auf den manuell anvisierten Gegner. Der Schaden kann abweichen. Ohne gültiges Ziel innerhalb von 15 Sekunden gibt es die Punkte zurück.",
        Check = ctx => ElementReady(ctx, out _),
        Start = ctx =>
        {
            var ready = ElementReady(ctx, out var scan);
            if (ready.Kind != ReadinessKind.Ready) throw new EffectRejectedException(ready.Reason);
            ctx.Detail = scan!.Tip(ctx.Language == RewardLanguage.German);
            return Task.CompletedTask;
        }
    };

    private static Readiness ElementReady(EffectContext ctx, out ElementScan? scan)
    {
        scan = ctx.Elements;
        return scan != null ? Readiness.Ready : Readiness.Wait(ctx.Language == RewardLanguage.German
            ? "Warte auf einen manuell anvisierten Gegner mit gültigen Elementwerten."
            : "Waiting for a manually locked enemy with valid element data.");
    }
}
