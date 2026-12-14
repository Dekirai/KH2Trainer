using KH2Trainer.Core;

namespace KH2Trainer.Twitch;

public static partial class EffectCatalog
{
    private static EffectDefinition SpellCheck() => new()
    {
        Key = "spell-check", Group = "spell-check", Category = RewardCategory.Help, Cost = 300, MaxWaitSeconds = 15,
        Title = "Spell Check", TitleDe = "Magie-Check",
        Prompt = "Show learned spells and the MP gauge or remaining recharge for Sora or Roxas. Refunded if no spells are known.",
        PromptDe = "Zeigt die erlernten Zauber und den MP-Stand oder die laufende Aufladung von Sora oder Roxas. Ohne Zauber gibt es die Punkte zurück.",
        Features = [MagicPlanner.Feature], AllowedRoles = EffectPlayerRoles.Sora | EffectPlayerRoles.Roxas,
        Check = ctx => CheckMagic(ctx, null, out _),
        Start = ctx => ApplyMagic(ctx, null)
    };

    private static EffectDefinition MpAction(int action) => new()
    {
        Key = action switch { 0 => "mp-gift", 1 => "mp-halving", 2 => "charge-boost", _ => throw new ArgumentOutOfRangeException(nameof(action)) },
        Group = "mp", Category = action == 1 ? RewardCategory.Harm : RewardCategory.Help,
        Cost = action == 1 ? 500 : 200, MaxWaitSeconds = 15,
        Title = action switch { 0 => "MP Gift", 1 => "Half MP", _ => "Charge Boost" },
        TitleDe = action switch { 0 => "MP-Spende", 1 => "Halbe MP", _ => "Schnellladung" },
        Prompt = action switch
        {
            0 => "Give base Sora up to 30 MP. Refunded during recharge or with a full gauge.",
            1 => "Halve base Sora’s current MP, rounding down. Requires at least 2 MP and leaves at least 1.",
            _ => "Halve base Sora’s remaining MP recharge. Refunded unless at least 10% remains."
        },
        PromptDe = action switch
        {
            0 => "Gibt Sora in Grundform bis zu 30 MP. Bei voller Leiste oder laufender Aufladung gibt es die Punkte zurück.",
            1 => "Halbiert Soras aktuelle MP in Grundform und rundet ab. Erfordert 2 MP und lässt mindestens 1 MP übrig.",
            _ => "Halbiert die restliche MP-Aufladung von Sora in Grundform. Sind weniger als 10 % übrig, gibt es die Punkte zurück."
        },
        AllowedRoles = EffectPlayerRoles.Sora,
        Features = [MagicPlanner.Feature, MagicPlanner.Pulse, "combat.fullmp", "combat.command_challenge"],
        Check = ctx => CheckMagic(ctx, action, out _),
        Start = ctx => ApplyMagic(ctx, action)
    };

    private static Readiness CheckMagic(EffectContext ctx, int? action, out MagicPlanner? state)
    {
        bool de = ctx.Language == RewardLanguage.German;
        state = ctx.Magic;
        if (state is not { } m || ctx.Gameplay.Role != (m.Roxas ? PlayerRole.Roxas : PlayerRole.Sora))
            return Readiness.Wait(de ? "Warte auf aktuelle Magiedaten." : "Waiting for current magic data.");
        if (action == null)
            return m.Learned ? Readiness.Ready : Readiness.Reject(de ? "Noch kein Zauber erlernt." : "No spells learned yet.");
        if (m.Maximum == 0) return Readiness.Reject(de ? "Keine MP-Leiste." : "No MP gauge.");
        if (m.Roxas || m.Form != 0 || m.MapBlocked || ctx.Read("combat.fullmp") != 0 ||
            ctx.Read("combat.command_challenge") is not (0 or 1 or 3))
            return Readiness.Wait(de ? "Warte auf Soras Grundform ohne MP- oder Magiesperre." : "Waiting for base Sora without an MP lock or magic challenge.");
        if (!m.Applicable(action.Value))
            return Readiness.Reject(action.Value switch
            {
                2 => de ? "Für die Schnellladung müssen noch 10 % oder mehr übrig sein." : "Charge Boost needs at least 10% recharge remaining.",
                1 => de ? "Zum Halbieren braucht Sora mindestens 2 MP." : "Half MP requires at least 2 MP.",
                _ => de ? "Die MP-Leiste ist voll oder lädt auf." : "The MP gauge is full or recharging."
            });
        return m.PulseToken > 0 ? Readiness.Ready :
            Readiness.Wait(de ? "Warte auf eine bestätigte MP-Leiste." : "Waiting for a verified MP gauge.");
    }

    private static async Task ApplyMagic(EffectContext ctx, int? action)
    {
        var ready = CheckMagic(ctx, action, out var current);
        if (ready.Kind == ReadinessKind.Wait) throw new EffectDeferredException(ready.Reason);
        if (ready.Kind != ReadinessKind.Ready || current == null) throw new EffectRejectedException(ready.Reason);
        bool de = ctx.Language == RewardLanguage.German;
        if (action is not int id)
        {
            ctx.Detail = current.Tip(de);
            return;
        }
        try { await ctx.RunAsync(MagicPlanner.Pulse, current.PulseToken, id); }
        catch (EffectDeferredException) { throw; } // Control refused before dispatch.
        catch (Exception)
        {
            // Never replay a one-shot command with a new token after a lost acknowledgement.
            throw new EffectRejectedException(de ? "MP-Aktion nicht bestätigt. Kein zweiter Versuch." :
                "MP action not confirmed. No second attempt.");
        }
        ctx.Detail = current.PulseTip(id, de);
    }
}
