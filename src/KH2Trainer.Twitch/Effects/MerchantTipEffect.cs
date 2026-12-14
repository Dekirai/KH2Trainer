using KH2Trainer.Core;

namespace KH2Trainer.Twitch;

public static partial class EffectCatalog
{
    private static EffectDefinition MerchantTip() => new()
    {
        Key="merchant-tip", Group="merchant-tip", Category=RewardCategory.Help, Cost=300,
        Title="Shopping Tip", TitleDe="Einkaufstipp",
        Prompt="Shows an item, its price and a previously visited merchant whose assortment includes it. Points are refunded if no such offer exists.",
        PromptDe="Zeigt einen Gegenstand mit Preis und einen bereits besuchten Händler, der ihn anbietet. Gibt es kein solches Angebot, bekommst du deine Punkte zurück.",
        AllowedRoles=EffectPlayerRoles.Sora, Features=["shops.guide"], MaxWaitSeconds=15,
        Check=ctx=>MerchantTipReady(ctx,out _),
        Start=ctx=>
        {
            var ready=MerchantTipReady(ctx,out var offers);
            if(ready.Kind!=ReadinessKind.Ready)throw new EffectRejectedException(ready.Reason);
            var (item,store)=offers[ctx.Random.Next(offers.Count)];
            bool german=ctx.Language==RewardLanguage.German;
            string itemPrice=german ? $"{item.De} · {item.Buy} Taler · {store.De}" : $"{item.En} · {item.Buy} Munny · {store.En}";
            ctx.Detail=itemPrice+" · "+MerchantGuide.Location(store,german);
            return Task.CompletedTask;
        }
    };

    private static Readiness MerchantTipReady(EffectContext ctx,out IReadOnlyList<(MerchantItem Item,MerchantStore Store)> offers)
    {
        offers=[];
        bool german=ctx.Language==RewardLanguage.German;
        if(!MerchantGuide.TryStatus(ctx.Read("shops.guide"),out var flags))
            return Readiness.Wait(german?"Warte auf einen bestätigten Sora-Spielstand.":"Waiting for a verified Sora save.");
        offers=MerchantGuide.VisitedOffers(flags);
        return offers.Count==0 ? Readiness.Reject(german?"Kein besuchter Händler mit verfügbaren Waren.":"No previously visited merchant has an available item.") : Readiness.Ready;
    }
}
