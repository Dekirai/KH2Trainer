using KH2Trainer.Core;
namespace KH2Trainer.Twitch;

public static partial class EffectCatalog
{
    private static IEnumerable<EffectDefinition> MechanicsEffects()
    {
        yield return Mechanic("enemy-heavy-knockback", "Heavy Enemy Knockback", "Starker Gegner-Rückstoß", RewardCategory.Help,
            MechanicKind.HitMovement, [3, 1, 3], "Amplifies the locked enemy's natural knockback reactions for a short time.",
            "Verstärkt kurz den natürlichen Rückstoß des anvisierten Gegners.");
        yield return Mechanic("enemy-high-launch", "High Enemy Launch", "Gegner hochschleudern", RewardCategory.Funny,
            MechanicKind.HitMovement, [1, 3, 1], "Amplifies natural launch reactions on the locked enemy. A qualifying hit is still needed.",
            "Verstärkt natürliche Hochschleuderreaktionen des anvisierten Gegners. Ein passender Treffer ist weiterhin nötig.");
        yield return Mechanic("enemy-contact-echo", "Enemy Contact Echo", "Kontaktreaktion wiederholen", RewardCategory.Funny,
            MechanicKind.ContactEcho, [], "Repeats an eligible action that the locked enemy naturally starts through attack contact.",
            "Wiederholt eine geeignete Aktion, die der anvisierte Gegner durch einen Angriffskontakt selbst startet.");
        yield return Mechanic("heavy-dice", "Heavy Dice", "Starke Würfel", RewardCategory.Harm, MechanicKind.Dice, [200, 100, 100],
            "Doubles the main dice attack's first and follow-up power. Its separate second phase keeps its normal power.",
            "Verdoppelt die Stärke der Erst- und Folgetreffer des Würfelangriffs. Seine separate zweite Phase bleibt unverändert.");
        yield return Mechanic("gentle-dice", "Gentle Dice", "Sanfte Würfel", RewardCategory.Help, MechanicKind.Dice, [50, 25, 100],
            "Halves the main dice attack's first and follow-up power.", "Halbiert die Stärke der Erst- und Folgetreffer des Würfelangriffs.");
        yield return Mechanic("rapid-cards", "Rapid Cards", "Schnelle Karten", RewardCategory.Harm, MechanicKind.Card, [25, 0, 50],
            "Halves the native repeat-hit interval of the traced card attack. Its contact probe is unchanged.",
            "Halbiert den Abstand zwischen wiederholten Treffern des Kartenangriffs. Die Kontaktprüfung bleibt unverändert.");
        yield return Mechanic("gentle-cards", "Gentle Cards", "Sanfte Karten", RewardCategory.Help, MechanicKind.Card, [10, 0, 150],
            "Weakens the traced card attack and lengthens its repeat-hit interval.", "Schwächt den Kartenangriff und verlängert seinen Trefferabstand.");
        yield return Mechanic("heavy-brush", "Heavy Brush", "Starker Pinsel", RewardCategory.Harm, MechanicKind.Brush, [50, 0, 100],
            "Doubles the traced brush attack's damaging hit power.", "Verdoppelt die Stärke der schädigenden Pinseltreffer.");
        yield return Mechanic("gentle-brush", "Gentle Brush", "Sanfter Pinsel", RewardCategory.Help, MechanicKind.Brush, [10, 0, 150],
            "Weakens the traced brush attack and lengthens its repeat-hit interval.", "Schwächt den Pinselangriff und verlängert seinen Trefferabstand.");
        yield return NativeAction("drop-carried-gift", RewardCategory.Harm, 900, "Drop One Gift", "Ein Geschenk fallen lassen",
            "Drops one carried Halloween Town gift. This can reduce progress in the active gift mission.",
            "Lässt ein getragenes Halloween-Town-Geschenk fallen. Das kann den Fortschritt der aktiven Geschenkmission verringern.",
            "gift-drop", NativeRequestKind.Gift, "gift.drop", [1], ["gift.ready", "gift.carried"],
            ctx => ctx.Read("gift.ready") == 1 && ctx.Read("gift.carried") >= 1 ? Readiness.Ready : Readiness.Wait("Waiting for a carried Halloween Town gift."));
    }
    private static EffectDefinition Mechanic(string key, string title, string de, RewardCategory category,
        MechanicKind kind, double[] values, string prompt, string promptDe)
    {
        string prefix = kind switch { MechanicKind.Brush => "attack.brush", MechanicKind.Dice => "attack.dice", MechanicKind.Card => "attack.card", _ => "combat.mechanics" };
        string feature = kind switch { MechanicKind.HitMovement => "combat.mechanics_movement", MechanicKind.ContactEcho => "combat.mechanics_contact", _ => prefix + ".start" };
        return new()
        {
            Key = key, Title = title, TitleDe = de, Category = category, Cost = 1200, Prompt = prompt, PromptDe = promptDe,
            DurationSeconds = 20, MaxDurationSeconds = 30, CanExtend = false, MaxWaitSeconds = 30,
            Group = kind <= MechanicKind.Card ? prefix : "combat-mechanics",
            Features = kind <= MechanicKind.Card ? [feature, prefix + ".stop", prefix + ".state"] : [feature, "combat.mechanics_stop", "combat.mechanics_mode"],
            Check = ctx => ctx.MechanicsStartReadiness(kind),
            CheckAfterRelease = (ctx, releasing) => releasing.Definition.Group == (kind <= MechanicKind.Card ? prefix : "combat-mechanics")
                ? Readiness.Ready : ctx.MechanicsStartReadiness(kind),
            ActiveCheck = ctx => ctx.MechanicsActiveReadiness,
            Start = ctx => ctx.StartMechanicsAsync(kind, values),
        };
    }
}
