using KH2Trainer.Core;

namespace KH2Trainer.Twitch;

public static partial class EffectCatalog
{
    private static EffectDefinition BattleBonus() => new()
    {
        Key = "battle-bonus", Group = "battle-bonus", Title = "Battle Bonus Preview", TitleDe = "Kampfbonus-Vorschau",
        Category = RewardCategory.Help, Cost = 300, MaxWaitSeconds = 15,
        AllowedRoles = EffectPlayerRoles.Sora | EffectPlayerRoles.Roxas, Features = ["mission.battle_bonus", "mission.id"],
        Prompt = "Reveal the one-time bonus for Sora or Roxas in this battle. Points return if the bonus is unavailable or already claimed.",
        PromptDe = "Zeige den einmaligen Bonus für Sora oder Roxas im aktuellen Kampf. Fehlt der Bonus oder wurde er schon vergeben, gibt es die Punkte zurück.",
        Check = ctx => PreviewBattle(ctx, out _),
        Start = ctx =>
        {
            var ready = PreviewBattle(ctx, out string hint);
            if (ready.Kind != ReadinessKind.Ready) throw new EffectRejectedException(ready.Reason);
            ctx.Detail = hint;
            return Task.CompletedTask;
        }
    };

    private static Readiness PreviewBattle(EffectContext ctx, out string hint)
    {
        var field = ctx.BattleBonusField;
        bool german = ctx.Language == RewardLanguage.German;
        hint = "";
        if (field.Active is not {} mission || field.Difficulty is not int difficulty)
            return Readiness.Wait(german ? "Warte auf einen bestätigten Kampfbonus." : "Waiting for a verified battle bonus.");
        if (field.Received(mission) != false)
            return Readiness.Reject(german ? "Dieser Kampfbonus wurde schon vergeben." : "This battle bonus has already been claimed.");
        hint = mission.Hint(difficulty == 3, german);
        return Readiness.Ready;
    }
}
