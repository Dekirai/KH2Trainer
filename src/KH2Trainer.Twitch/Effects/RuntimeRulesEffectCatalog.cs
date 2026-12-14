using KH2Trainer.Core;
namespace KH2Trainer.Twitch;

public static partial class EffectCatalog
{
    private static IEnumerable<EffectDefinition> RuntimeRulesEffects()
    {
        yield return RuntimeRule("gummi-formation-step", "Switch Teeny Formation", "Teeny-Formation wechseln", RewardCategory.Funny,
            "gummi.formation_step", 1, 1,
            "Moves one or two installed Teeny Ships to the next normal formation. Requires the formation-change ability.",
            "Schaltet ein oder zwei eingebaute Teeny-Schiffe in die nächste normale Formation. Erfordert die Fähigkeit zum Formationswechsel.");
        yield return RuntimeRule("gummi-auto-repair", "Gummi Auto Repair", "Gummi-Autoreparatur", RewardCategory.Help,
            "gummi.auto_repair", 2, 5,
            "Sets periodic repair to 5 HP per periodic repair tick for this flight. No immediate healing; later game changes can replace it.",
            "Setzt die regelmäßige Reparatur dieses Flugs auf 5 HP je Reparaturvorgang. Keine Sofortheilung; spätere Spieländerungen können den Wert ersetzen.");
        yield return RuntimeRule("gummi-disable-repair", "Disable Gummi Repair", "Gummi-Reparatur aus", RewardCategory.Harm,
            "gummi.auto_repair", 2, 0,
            "Disables periodic ship repair in the current flight. Other healing still works. Later game changes can replace this setting.",
            "Deaktiviert die regelmäßige Schiffsreparatur im aktuellen Flug. Andere Heilung bleibt möglich. Spätere Spieländerungen können die Einstellung ersetzen.");
        yield return RuntimeRule("mission-drive-boost", "Mission Drive Boost", "Missions-Drive-Schub", RewardCategory.Help,
            "mission.drive_factor", 4, 2,
            "Sets the current mission's Drive gain factor to 2× and enables its native relaxed party checks. Lasts until the mission state or this value changes.",
            "Setzt den Drive-Zuwachs der aktuellen Mission auf 2× und lockert ihre nativen Partyprüfungen. Gilt bis zur Änderung des Missionszustands oder dieses Werts.");
        yield return RuntimeRule("mission-drive-drought", "Mission Drive Drought", "Missions-Drive-Flaute", RewardCategory.Harm,
            "mission.drive_factor", 4, .5,
            "Sets the current mission's Drive gain factor to 0.5× with its normal party checks. Lasts until the mission state or this value changes.",
            "Setzt den Drive-Zuwachs der aktuellen Mission auf 0,5× mit normalen Partyprüfungen. Gilt bis zur Änderung des Missionszustands oder dieses Werts.");
    }

    private static EffectDefinition RuntimeRule(string key, string title, string de, RewardCategory category,
        string feature, int mask, double amount, string prompt, string promptDe) => new()
    {
        Key=key, Title=title, TitleDe=de, Category=category, Cost=1000, Prompt=prompt, PromptDe=promptDe,
        RequiresPlayerControl=mask==4, ChangesSaveData=false, Group="runtime-rules", MaxWaitSeconds=60,
        Features=mask==2 ? [feature,"rules.ready","gummi.auto_repair_amount","gummi.max_hp"] : mask==4
            ? [feature,"rules.ready","mission.drive_factor_current"] : [feature,"rules.ready"],
        Check=ctx => RuntimeRuleReady(ctx,mask,amount),
        Start=ctx => ctx.StartNativeRequestAsync(NativeRequestKind.RuntimeRules,feature,amount),
        Monitor=ctx => ctx.ObserveNativeRequest(),
    };

    private static Readiness RuntimeRuleReady(EffectContext ctx,int mask,double amount)
    {
        if (ctx.Read("rules.ready") is not double ready || !double.IsFinite(ready) || ready<0 || ready>7 || ready!=Math.Truncate(ready) || ((int)ready&mask)==0)
            return Readiness.Wait("Waiting for this runtime rule in a suitable flight or mission.");
        if (mask==2 && (ctx.Read("gummi.max_hp") is not double hp || !double.IsFinite(hp) || hp<1 || amount>hp ||
            ctx.Read("gummi.auto_repair_amount") is not double current || !double.IsFinite(current) || current<0 || current>999 || current!=Math.Truncate(current) || current==amount))
            return Readiness.Wait("Waiting for a ship whose periodic repair can be changed by this reward.");
        if (mask==4 && (ctx.Read("mission.drive_factor_current") is not double factor || !double.IsFinite(factor) || factor==amount))
            return Readiness.Wait("Waiting for a mission whose Drive factor can be changed.");
        return ctx.NativeRequestReadiness(NativeRequestKind.RuntimeRules);
    }
}
