using KH2Trainer.Core;
namespace KH2Trainer.Twitch;
public static partial class EffectCatalog
{
    private static IEnumerable<EffectDefinition> OrbPullEffects()
    {
        yield return new()
        {
            Key = "loot-orb-pull", Category = RewardCategory.Help, Cost = 800, Title = "Pull Orbs", TitleDe = "Orbs heranziehen",
            Prompt = "Moves up to eight existing settled orbs to the player's pickup point. Normal pickup rules still apply; no orb value is guaranteed.",
            PromptDe = "Zieht bis zu acht vorhandene, ruhende Orbs zum Aufnahmepunkt des Spielers. Die normalen Aufnahmeregeln gelten weiter; ein Ertrag ist nicht garantiert.",
            Group = "orb-pull", CanExtend = false, MaxWaitSeconds = 15,
            Features = ["loot.orb_pull", "loot.orb_pull_ready", "loot.orb_pull_eligible", "loot.orb_pull_moved"],
            Check = ctx => ctx.Read("loot.orb_pull_ready") == 1 && ctx.Read("loot.orb_pull_eligible") is double count &&
                double.IsFinite(count) && count >= 1 && count <= 256 && count == Math.Truncate(count)
                ? ctx.NativeRequestReadiness(NativeRequestKind.OrbPull) : Readiness.Wait("Waiting for existing settled orbs that can be moved."),
            Start = ctx => ctx.StartNativeRequestAsync(NativeRequestKind.OrbPull, "loot.orb_pull", 8),
            Monitor = ctx => ctx.ObserveNativeRequest(),
        };
    }
}
