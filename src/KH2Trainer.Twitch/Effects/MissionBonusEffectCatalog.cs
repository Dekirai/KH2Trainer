namespace KH2Trainer.Twitch;

public static partial class EffectCatalog
{
    private static IEnumerable<EffectDefinition> MissionBonuses()
    {
        yield return new()
        {
            Key = "mission-counter-joker", Category = RewardCategory.Funny, Cost = 1000,
            Title = "Mission Counter Joker", TitleDe = "Missions-Joker",
            Prompt = "Adds one to a random mission counter with room left. Reaching its target can trigger normal mission events.",
            PromptDe = "Erhöht einen zufälligen Missionszähler um eins. Erreicht er damit sein Ziel, können normale Missionsereignisse starten.",
            Group = "mission-counter", MaxWaitSeconds = 15, ChangesSaveData = true, AllowedRoles = MissionRoles,
            Features = ["mission.counter.add", "mission.id", "mission.phase", "mission.counter1.value", "mission.counter1.maximum",
                "mission.counter2.value", "mission.counter2.maximum", "mission.counter3.value", "mission.counter3.maximum"],
            Check = ChooseMissionCounter, Start = AddMissionCounter,
        };
        yield return new()
        {
            Key = "gummi-flight-bonus", Category = RewardCategory.Help, Cost = 1000,
            Title = "Gummi Flight Bonus", TitleDe = "Gumi-Flugprämie",
            Prompt = "Adds score in sets of ten during a Gummi mission, up to the flight's score limit. The resulting score counts toward rank and rewards.",
            PromptDe = "Gibt während einer Gumi-Mission Punkte in Zehnerschritten bis zur Höchstwertung. Die Punkte zählen für Rang und Belohnungen.",
            Amount = 100, MinAmount = 1, MaxAmount = 9_999_999, AmountLabel = "sets of 10 points", AmountLabelDe = "× 10 Punkte",
            Group = "gummi-score", MaxWaitSeconds = 15, ChangesSaveData = true, RequiresPlayerControl = false,
            Features = ["gummi.add_points", "gummi.score", "gummi.score_locked", "gummi.mission_phase", "gummi.ship_phase",
                "gummi.hp", "gummi.route", "gummi.mission_variant"],
            Check = CheckFlightBonus, Start = AwardFlightBonus,
        };
    }

    private static bool Whole(double? value, double maximum) =>
        value is double n && n >= 0 && n <= maximum && n == Math.Truncate(n);

    private static bool HasCounterRoom(EffectContext ctx, int index)
    {
        var current = ctx.Read($"mission.counter{index + 1}.value");
        var maximum = ctx.Read($"mission.counter{index + 1}.maximum");
        return Whole(current, int.MaxValue) && Whole(maximum, int.MaxValue) && current < maximum;
    }

    private static Readiness ChooseMissionCounter(EffectContext ctx)
    {
        var mission = ctx.Read("mission.id");
        if (ctx.Read("mission.phase") != 1 || !Whole(mission, uint.MaxValue))
            return Readiness.Reject("There is no active mission.");
        if (ctx.State.TryGetValue("counter", out var selected))
        {
            if (ctx.State["mission"] != mission || !HasCounterRoom(ctx, (int)selected))
                return Readiness.Reject("The selected mission counter is no longer available.");
        }
        else
        {
            var choices = Enumerable.Range(0, 3).Where(i => HasCounterRoom(ctx, i)).ToArray();
            if (choices.Length == 0) return Readiness.Reject("None of this mission's counters can advance.");
            ctx.State["counter"] = choices[ctx.Random.Next(choices.Length)];
            ctx.State["mission"] = mission!.Value;
        }
        return ctx.Read("mission.id") == mission && ctx.Read("mission.phase") == 1
            ? Readiness.Ready : Readiness.Reject("The mission changed while choosing a counter.");
    }

    private static async Task AddMissionCounter(EffectContext ctx)
    {
        var ready = ChooseMissionCounter(ctx);
        if (ready.Kind != ReadinessKind.Ready) throw new EffectRejectedException(ready.Reason);
        int index = (int)ctx.State["counter"];
        // The native setter can finish the mission immediately. Its acknowledgement is the
        // receipt; reading a subsequent mission's counters would describe a different action.
        await DispatchOnce(ctx, "mission.counter.add", index, 1);
        ctx.Detail = $"Counter {index + 1} (+1)";
    }

    private const int MaxGummiScore = 99_999_999;

    private static Readiness CheckFlightBonus(EffectContext ctx)
    {
        var route = ctx.Read("gummi.route");
        var variant = ctx.Read("gummi.mission_variant");
        if (!Whole(route, uint.MaxValue) || !Whole(variant, uint.MaxValue) || variant == 0 ||
            ctx.Read("gummi.mission_phase") != 8 || ctx.Read("gummi.ship_phase") != 2 || ctx.Read("gummi.hp") is not > 0)
            return Readiness.Wait("Waiting for a playable Gummi mission.");
        if (ctx.State.TryGetValue("route", out var chosenRoute) && (chosenRoute != route || ctx.State["variant"] != variant))
            return Readiness.Reject("The Gummi mission changed.");
        if (ctx.Read("gummi.score_locked") != 0) return Readiness.Reject("The Gummi score is unavailable or locked.");
        var score = ctx.Read("gummi.score");
        if (!Whole(score, MaxGummiScore)) return Readiness.Wait("Waiting for the Gummi score.");
        if (score > MaxGummiScore - 10) return Readiness.Reject("The Gummi score has no room for ten more points.");
        ctx.State["route"] = route!.Value;
        ctx.State["variant"] = variant!.Value;
        ctx.State["score"] = score!.Value;
        return Readiness.Ready;
    }

    private static async Task AwardFlightBonus(EffectContext ctx)
    {
        var ready = CheckFlightBonus(ctx);
        if (ready.Kind != ReadinessKind.Ready) throw new EffectRejectedException(ready.Reason);
        if (ctx.Amount < 1 || ctx.Amount > 9_999_999) throw new EffectRejectedException("Invalid number of ten-point sets.");
        int before = (int)ctx.State["score"];
        int points = Math.Min(ctx.Amount, (MaxGummiScore - before) / 10) * 10;
        await DispatchOnce(ctx, "gummi.add_points", points);
        // The units digit counts damage. A change to that digit alone cannot confirm a bonus.
        bool confirmed = await ctx.WaitUntilAsync(() =>
        {
            var route = ctx.Read("gummi.route");
            var variant = ctx.Read("gummi.mission_variant");
            if (route.HasValue && route != ctx.State["route"] || variant.HasValue && variant != ctx.State["variant"])
                throw new EffectRejectedException("The Gummi mission changed before the score could be confirmed.");
            var current = ctx.Read("gummi.score");
            return route == ctx.State["route"] && variant == ctx.State["variant"] &&
                Whole(current, MaxGummiScore) && (int)current!.Value / 10 >= (before + points) / 10;
        }, TimeSpan.FromSeconds(2));
        if (!confirmed) throw new EffectRejectedException("The Gummi flight score increase could not be confirmed.");
        ctx.Detail = $"+{N(points)} points";
    }
}
