namespace KH2Trainer.Twitch;

public static partial class EffectCatalog
{
    private static IEnumerable<EffectDefinition> DriveAndRescueBonuses()
    {
        yield return new()
        {
            Key = "antiform-wager", Category = RewardCategory.Funny, Cost = 1400,
            Title = "Antiform Wager", TitleDe = "Anti-Form-Wette",
            Prompt = "Raises Sora to ten Anti Points. On the original rules this gives a 25% base chance on an eligible future Drive. Battle rules affect the roll. Saving keeps the change.",
            PromptDe = "Hebt Soras Anti-Punkte auf zehn. Bei einem späteren geeigneten Drive beträgt die Grundchance im Originalspiel damit 25 %. Kampfregeln beeinflussen den Wurf. Speichern übernimmt die Änderung.",
            Group = "anti-points", MaxWaitSeconds = 15, ChangesSaveData = true,
            Features = ["drive.anti_points", "drive.raise_anti_tier", "player.form.id"],
            Check = CheckAntiformWager,
            // The one-shot command itself checks the old counter and confirms the change on the game thread.
            Start = ctx => DispatchOnce(ctx, "drive.raise_anti_tier"),
        };
        yield return new()
        {
            Key = "antiform-ward", Category = RewardCategory.Help, Cost = 1400,
            Title = "Antiform Break", TitleDe = "Anti-Form-Pause",
            Prompt = "Clears at least five Anti Points once. The original base chance returns to zero. Special weapon rules still apply. Saving keeps this change.",
            PromptDe = "Setzt mindestens fünf Anti-Punkte einmal auf null. Im Originalspiel sinkt die normale Grundchance auf null. Besondere Waffenregeln gelten weiterhin. Speichern übernimmt die Änderung.",
            Group = "anti-points", MaxWaitSeconds = 15, ChangesSaveData = true,
            Features = ["drive.anti_points", "drive.clear_anti_tier", "player.form.id"],
            Check = CheckAntiformWard, Start = ctx => DispatchOnce(ctx, "drive.clear_anti_tier"),
        };
        yield return new()
        {
            Key = "final-form-step", Category = RewardCategory.Help, Cost = 1900,
            Title = "A Step Toward Final Form", TitleDe = "Über-Form-Los",
            Prompt = "Improves the next eligible first Final Form roll by one step. Requires the story condition and an unowned Final Form. Saving keeps the change.",
            PromptDe = "Verbessert den nächsten zulässigen Wurf auf die erste Über-Form um eine Stufe. Die Storybedingung muss erfüllt und die Über-Form noch gesperrt sein. Speichern übernimmt die Änderung.",
            Group = "final-unlock", MaxWaitSeconds = 15, ChangesSaveData = true,
            Features = ["drive.final_attempts", "drive.final_threshold", "drive.final_boost", "player.form.id"],
            Check = CheckFinalStep, Start = ctx => DispatchOnce(ctx, "drive.final_boost"),
        };
        yield return new()
        {
            Key = "mickey-rescue-reserve", Category = RewardCategory.Help, Cost = 1800,
            Title = "Mickey’s Second Chance", TitleDe = "Mickys zweite Chance",
            Prompt = "Restores the rescue roll to full strength for Sora’s next eligible fight. The game decides when Mickey can help. Saving keeps this change.",
            PromptDe = "Füllt Mickys Rettungschance für Soras nächsten geeigneten Kampf auf. Das Spiel entscheidet, wann Micky helfen kann. Speichern übernimmt die Änderung.",
            Group = "rescue-reserve", MaxWaitSeconds = 15, ChangesSaveData = true,
            Features = ["rescue.use_count", "rescue.roll_threshold", "rescue.game_over_active"],
            Check = CheckRescueReserve, Start = RefillRescueReserve,
        };
    }

    private static Readiness CheckAntiformWager(EffectContext ctx)
    {
        var points = ctx.Read("drive.anti_points");
        if (ctx.Read("player.form.id") != 0 || !Whole(points, int.MaxValue))
            return Readiness.Wait("Waiting for Sora in base form and his saved Anti Points.");
        return points < 10
            ? Readiness.Ready : Readiness.Reject("Sora already has at least ten Anti Points.");
    }

    private static Readiness CheckAntiformWard(EffectContext ctx)
    {
        var points = ctx.Read("drive.anti_points");
        if (ctx.Read("player.form.id") != 0 || !Whole(points, int.MaxValue))
            return Readiness.Wait("Waiting for base Sora and a valid Anti Points count.");
        return points >= 5 ? Readiness.Ready : Readiness.Reject("The ordinary Anti Points tier is already at its minimum.");
    }

    private static Readiness CheckFinalStep(EffectContext ctx)
    {
        if (ctx.Read("player.form.id") != 0 || !Whole(ctx.Read("drive.final_attempts"), int.MaxValue) ||
            ctx.Read("drive.final_threshold") is not double threshold || threshold < 0 || threshold > 100 ||
            ctx.Read("drive.final_boost") is not double gain || gain < 0 || gain > 100)
            return Readiness.Wait("Waiting for an eligible first Final Form roll.");
        return gain > 0 ? Readiness.Ready : Readiness.Reject("An additional step would not improve the Final Form threshold.");
    }

    private static Readiness CheckRescueReserve(EffectContext ctx)
    {
        if (ctx.Read("rescue.game_over_active") != 0)
            return Readiness.Wait("Waiting for Sora to return to the field.");
        var used = ctx.Read("rescue.use_count");
        var threshold = ctx.Read("rescue.roll_threshold");
        if (!Whole(used, 999) || threshold is not double chance || !double.IsFinite(chance) || chance < 0 || chance > 100)
            return Readiness.Wait("Waiting for a loaded rescue counter and chance.");
        return used == 0 || chance >= 100
            ? Readiness.Reject("Mickey’s rescue chance is already at its maximum.")
            : Readiness.Ready;
    }

    private static async Task RefillRescueReserve(EffectContext ctx)
    {
        var ready = CheckRescueReserve(ctx);
        if (ready.Kind != ReadinessKind.Ready) throw new EffectRejectedException(ready.Reason);
        await DispatchOnce(ctx, "rescue.use_count", 0);
        // The native setter acknowledges the save edit. Check both readings from the next
        // published state before crediting the redemption, without sending a second command.
        bool confirmed = await ctx.WaitUntilAsync(
            () => ctx.SceneReady && ctx.Read("rescue.game_over_active") == 0 &&
                  ctx.Read("rescue.use_count") == 0 && ctx.Read("rescue.roll_threshold") == 100,
            TimeSpan.FromSeconds(2));
        if (!confirmed) throw new EffectRejectedException("The restored rescue chance could not be confirmed.");
    }
}
