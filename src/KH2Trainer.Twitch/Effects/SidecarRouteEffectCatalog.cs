using KH2Trainer.Core;
namespace KH2Trainer.Twitch;
public static partial class EffectCatalog
{
    private static IEnumerable<EffectDefinition> SidecarRouteEffects()
    {
        foreach(var(key,title,de,direction) in new[]{
            ("xemnas-flight-forward","Flight: Next Section","Flug: nächster Abschnitt",1),
            ("xemnas-flight-backward","Flight: Previous Section","Flug: vorheriger Abschnitt",-1)})
        yield return new()
        {
            Key=key,Title=title,TitleDe=de,Category=RewardCategory.Funny,Cost=1800,
            Prompt="Starts a neighboring existing flight-route section in the Xemnas dragon battle. Can trigger route-linked battle events. Requires an idle eligible route; no wraparound or scene loading.",
            PromptDe="Startet den benachbarten Flugabschnitt im Xemnas-Drachenkampf. Kann verbundene Kampfereignisse auslösen. Benötigt eine bereite Flugstrecke; kein Umlauf oder Szenenladen.",
            RequiresPlayerControl=false,CanExtend=false,MaxWaitSeconds=30,Group="xemnas-flight-route",
            Features=["sidecar.route_move","sidecar.route_result","sidecar.route_ready"],
            Check=ctx=>ctx.SidecarRouteReadiness(direction),Start=ctx=>ctx.StartNativeRequestAsync(NativeRequestKind.SidecarRoute,"sidecar.route_move",direction),
            Monitor=ctx=>ctx.ObserveNativeRequest()
        };
    }
}
public sealed partial class EffectContext
{
    internal Readiness SidecarRouteReadiness(int direction)=>game.SidecarRoute.CanMove(direction)
        ?NativeRequestReadiness(NativeRequestKind.SidecarRoute):Readiness.Wait("Waiting for an idle Xemnas flight route with that neighboring section available.");
}
