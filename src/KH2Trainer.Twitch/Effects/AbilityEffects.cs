using KH2Trainer.Core;

namespace KH2Trainer.Twitch;

public static partial class EffectCatalog
{
    internal const string SupportDrawKey = "support-draw";
    private const string SupportAction = AbilityLoadout.Action;

    private static EffectDefinition AbilityCheck() => new()
    {
        Key = "ap-check", Group = "ap-check", Title = "AP Check", TitleDe = "AP-Check",
        Cost = 300, Category = RewardCategory.Help, MaxWaitSeconds = 15,
        AllowedRoles = EffectPlayerRoles.Sora | EffectPlayerRoles.Roxas,
        Features = [AbilityLoadout.Feature],
        Prompt = "Show how many AP and ability slots Sora or Roxas is using. No equipment changes. Points return if the information is unavailable.",
        PromptDe = "Zeigt die belegten AP und Ability-Plätze von Sora oder Roxas. Ändert die Ausrüstung nicht. Ohne gültige Daten gibt es die Punkte zurück.",
        Check = ctx => CheckAbilities(ctx, out _),
        Start = ctx =>
        {
            var ready = CheckAbilities(ctx, out var detail);
            if (ready.Kind != ReadinessKind.Ready) throw new EffectRejectedException(ready.Reason);
            ctx.Detail = detail;
            return Task.CompletedTask;
        }
    };

    private static Readiness CheckAbilities(EffectContext ctx, out string? detail)
    {
        bool de = ctx.Language == RewardLanguage.German;
        detail = null;
        if (ctx.Abilities is not { } current || ctx.Gameplay.Role != (current.Roxas ? PlayerRole.Roxas : PlayerRole.Sora))
            return Readiness.Wait(de ? "Warte auf aktuelle AP und Abilities." : "Waiting for current AP and abilities.");
        detail = current.Tip(de);
        return Readiness.Ready;
    }

    internal static bool SupportMatches(SupportOffer? choice, AbilityLoadout? current) =>
        choice is not null && current is { Roxas: false, Form: 0, Ticket: > 0 } observed &&
        choice.Ticket == observed.Ticket && choice.Free == observed.Free &&
        choice.Ability.Support && choice.Ability.Cost <= observed.Free &&
        observed.Offers.Contains(choice);

    private static Readiness CheckSupport(EffectContext ctx) =>
        ctx.Gameplay.Role == PlayerRole.Sora && SupportMatches(ctx.Redemption.BoundSupport, ctx.Abilities)
        ? Readiness.Ready
        : Readiness.Reject(ctx.Language == RewardLanguage.German
            ? "Normale Gestalt, AP oder gelernte Abilities haben sich geändert."
            : "Base Sora, available AP or learned abilities changed.");

    private static EffectDefinition SupportDraw() => new()
    {
        Key = SupportDrawKey, Group = SupportDrawKey, Title = "Support Draw", TitleDe = "Ability-Los",
        Cost = 2000, Category = RewardCategory.Help, MaxWaitSeconds = 5, ChangesSaveData = true,
        AllowedRoles = EffectPlayerRoles.Sora,
        Features = [SupportAction, AbilityLoadout.Feature],
        Prompt = "Equip one random learned, inactive support ability for base Sora using available AP. Changes save data. No unlocks. Points return if the draw cannot be confirmed.",
        PromptDe = "Aktiviert bei normalem Sora zufällig eine gelernte, inaktive Support-Ability mit freien AP. Ändert Spieldaten. Schaltet nichts frei. Ohne Bestätigung gibt es die Punkte zurück.",
        Check = CheckSupport,
        Start = async ctx =>
        {
            var ready = CheckSupport(ctx);
            if (ready.Kind != ReadinessKind.Ready || ctx.Redemption.BoundSupport is not { } draw)
                throw new EffectRejectedException(ready.Reason);
            bool de = ctx.Language == RewardLanguage.German;
            string detail = draw.Tip(de);
            try { await ctx.RunAsync(SupportAction, draw.Arguments()); }
            catch (Exception)
            {
                // Transport failures can arrive after activation. Never queue another attempt.
                throw new EffectRejectedException(de
                    ? "Aktivierung nicht bestätigt. Bitte Abilities prüfen. Kein neuer Versuch."
                    : "Activation unconfirmed. Check equipped abilities. No retry.");
            }
            ctx.Detail = detail;
        }
    };
}
