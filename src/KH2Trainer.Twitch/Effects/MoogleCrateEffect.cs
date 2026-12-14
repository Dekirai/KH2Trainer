namespace KH2Trainer.Twitch;

public static partial class EffectCatalog
{
    private static EffectDefinition MoogleCrate() => new()
    {
        Key = "moogle-equipment-crate", Category = RewardCategory.Help, Cost = 1400,
        Title = "Moogle Equipment Crate", TitleDe = "Mogry-Ausrüstungskiste",
        Prompt = "Adds one random Ability Ring, Expert's Ring, Elven Bandanna or Protect Belt to Sora's bag. Full stacks are skipped. Saving keeps the item.",
        PromptDe = "Legt einen Ability-Ring, einen Experten-Ring, ein Elfentuch oder einen Protes-Gurt zufällig in Soras Beutel. Volle Stapel werden übersprungen. Speichern behält das Item.",
        Group = "equipment-crate", ChangesSaveData = true, MaxWaitSeconds = 15,
        Features = ["inventory.moogle_crate", "inventory.moogle_crate_mask"],
        Check = CheckMoogleCrate, Start = OpenMoogleCrate
    };

    private static Readiness CheckMoogleCrate(EffectContext ctx)
    {
        var mask = ctx.Read("inventory.moogle_crate_mask");
        if (!Whole(mask, 15)) return Readiness.Wait("Waiting for valid equipment stock in Sora's bag.");
        return mask == 0 ? Readiness.Reject("All four equipment stacks are full.") : Readiness.Ready;
    }

    private static Task OpenMoogleCrate(EffectContext ctx)
    {
        var ready = CheckMoogleCrate(ctx);
        if (ready.Kind != ReadinessKind.Ready) throw new EffectRejectedException(ready.Reason);
        // The game-thread result acknowledges the single bag increment for this
        // command. An uncertain reply is terminal and must never grant a second item.
        return DispatchOnce(ctx, "inventory.moogle_crate", 0);
    }
}
