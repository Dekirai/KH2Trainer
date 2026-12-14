using KH2Trainer.Core;
namespace KH2Trainer.Twitch;
public static partial class EffectCatalog
{
    private static IEnumerable<EffectDefinition> ContactWindowEffects()
    {
        yield return ContactRule("long-hit-protection","Long Hit Protection","Längere Trefferschutzzeit",RewardCategory.Help,ContactWindowMode.GroupWindow,ContactReceiver.Player,3,
            "Triples the player's fresh protection window against a different attack group.","Verdreifacht ein neu entstehendes Schutzfenster des Spielers gegen eine andere Angriffsgruppe.");
        yield return ContactRule("no-hit-protection","No Group Hit Protection","Kein Gruppentrefferschutz",RewardCategory.Harm,ContactWindowMode.GroupWindow,ContactReceiver.Player,0,
            "Removes newly created protection windows against a different attack group. Other combat rules still apply.","Entfernt neu entstehende Schutzfenster gegen eine andere Angriffsgruppe. Andere Kampfregeln gelten weiter.");
        yield return ContactRule("rapid-hits-player","Rapid Hits on Player","Schnelle Folgetreffer auf Spieler",RewardCategory.Harm,ContactWindowMode.RepeatInterval,ContactReceiver.Player,25,
            "Shortens fresh eligible repeat-hit timers on the player to a quarter of their normal duration.","Verkürzt neue geeignete Folgetreffer-Timer des Spielers auf ein Viertel.");
        yield return ContactRule("rapid-hits-enemy","Rapid Hits on Enemy","Schnelle Folgetreffer auf Gegner",RewardCategory.Help,ContactWindowMode.RepeatInterval,ContactReceiver.LockedEnemy,25,
            "Shortens fresh eligible repeat-hit timers on the locked enemy to a quarter of their normal duration.","Verkürzt neue geeignete Folgetreffer-Timer des anvisierten Gegners auf ein Viertel.");
        yield return ContactRule("single-contact-player","One Contact per Attack","Ein Kontakt pro Angriff",RewardCategory.Help,ContactWindowMode.SingleContact,ContactReceiver.Player,0,
            "Stops eligible attacks from repeating through new hit timers on the player. Existing timers, new attacks and special bypass attacks keep their native rules.","Verhindert weitere Treffer über neu angelegte Treffer-Timer des Spielers. Bereits laufende Timer, neue Angriffe und Sonderangriffe behalten ihre Regeln.");
        yield return ContactRule("single-contact-enemy","Enemy Repeat-Hit Protection","Gegner vor Folgetreffern schützen",RewardCategory.Harm,ContactWindowMode.SingleContact,ContactReceiver.LockedEnemy,0,
            "Stops eligible attacks from repeating through new hit timers on the locked enemy. Existing timers keep their native lifetime.","Verhindert weitere Treffer über neu angelegte Treffer-Timer des anvisierten Gegners. Bereits laufende Timer behalten ihre normale Laufzeit.");
    }
    private static EffectDefinition ContactRule(string key,string title,string de,RewardCategory category,
        ContactWindowMode mode,ContactReceiver receiver,double value,string prompt,string promptDe) => new()
    {
        Key=key,Title=title,TitleDe=de,Category=category,Cost=1400,Prompt=prompt,PromptDe=promptDe,
        DurationSeconds=15,MaxDurationSeconds=30,CanExtend=false,MaxWaitSeconds=30,Group="contact-windows",
        Features=[mode switch { ContactWindowMode.GroupWindow=>"contact.group",ContactWindowMode.RepeatInterval=>"contact.repeat",_=>"contact.single" },"contact.stop","contact.state"],
        Check=ctx=>ctx.ContactWindowStartReadiness(mode,receiver),
        CheckAfterRelease=(ctx,releasing)=>releasing.Definition.Group=="contact-windows" ? Readiness.Ready : ctx.ContactWindowStartReadiness(mode,receiver),
        ActiveCheck=ctx=>ctx.ContactWindowActiveReadiness,
        Start=ctx=>ctx.StartContactWindowAsync(mode,receiver,value),
    };
}
