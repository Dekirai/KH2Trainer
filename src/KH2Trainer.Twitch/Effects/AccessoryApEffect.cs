using KH2Trainer.Core;

namespace KH2Trainer.Twitch;

public static partial class EffectCatalog
{
    private static EffectDefinition AccessoryApReward() => new()
    {
        Key = "accessory-ap", Group = "accessory-ap", Title = "AP Accessory", TitleDe = "AP-Accessoire",
        AllowedRoles = EffectPlayerRoles.Sora | EffectPlayerRoles.Roxas, Cost = 300, Category = RewardCategory.Help,
        Features = ["player.accessory_ap"], MaxWaitSeconds = 15,
        Prompt = "Suggests one accessory from the bag for the largest AP gain. Shows stat and gear ability changes. Nothing is equipped. Points are refunded if no upgrade fits.",
        PromptDe = "Nennt ein Accessoire aus dem Beutel für den größten AP-Gewinn und zeigt Änderungen bei Werten und Ausrüstungs-Abilities. Rüstet nichts um. Ohne passende Verbesserung gibt es die Punkte zurück.",
        Check = ctx => AccessoryReady(ctx, out _),
        Start = ctx =>
        {
            var ready = AccessoryReady(ctx, out var swap);
            if (ready.Kind != ReadinessKind.Ready) throw new EffectRejectedException(ready.Reason);
            ctx.Detail = swap!.Tip(ctx.Language == RewardLanguage.German);
            return Task.CompletedTask;
        }
    };
    private static Readiness AccessoryReady(EffectContext ctx, out AccessorySwap? swap)
    {
        bool de=ctx.Language==RewardLanguage.German;
        var scan=ctx.AccessoryGuide;
        swap=scan?.Best();
        if (scan==null) return Readiness.Wait(de ? "Warte auf gültige Ausrüstung und AP-Werte." :
            "Waiting for valid gear and AP values.");
        return swap!=null ? Readiness.Ready : Readiness.Reject(de ?
            "Kein einzelner Wechsel aus dem Beutel bringt passende zusätzliche AP." :
            "No single accessory swap from the bag fits and increases AP.");
    }
}
