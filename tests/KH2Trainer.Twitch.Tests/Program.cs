using System.Globalization;
using KH2Trainer.Core;

// Run under a locale with different number formatting: texts must not depend on the PC's regional settings.
CultureInfo.DefaultThreadCurrentCulture = CultureInfo.DefaultThreadCurrentUICulture = CultureInfo.CurrentCulture = CultureInfo.GetCultureInfo("fr-FR");

int passed = 0, failed = 0;
var gate = new object();
void Check(bool condition, string name)
{
    lock (gate)
    {
        Console.WriteLine((condition ? "PASS " : "FAIL ") + name);
        if (condition) passed++; else failed++;
    }
}

if (args.Length < 1 || !File.Exists(args[0]))
{
    Console.Error.WriteLine("Usage: KH2Trainer.Twitch.Tests <path to features.json>");
    return 2;
}
IReadOnlyList<FeatureDefinition> features;
using (var stream = File.OpenRead(args[0])) features = FeatureCatalog.Load(stream);

await Run("catalog", () => CatalogTests.RunAsync(features, Check));
await Run("engine", () => EngineTests.RunAsync(features, Check));
await Run("gameplay readiness", () => GameplayReadinessTests.RunAsync(features, Check));
await Run("color ownership", () => ColorOwnershipTests.RunAsync(features, Check));
await Run("health roles", () => HealthRoleTests.RunAsync(features, Check));
await Run("MP availability", () => MpAvailabilityTests.RunAsync(features, Check));
await Run("magic rewards", () => MagicRewardTests.RunAsync(features, Check));
await Run("magic conflicts", () => MagicConflictTests.RunAsync(features, Check));
await Run("shortcut rewards", () => ShortcutRewardTests.RunAsync(features, Check));
await Run("shortcut conflicts", () => ShortcutConflictTests.RunAsync(features, Check));
await Run("movement rewards", () => MovementRewardTests.RunAsync(features, Check));
await Run("combat and comfort rewards", () => CombatComfortRewardTests.RunAsync(features, Check));
await Run("Gummi air support", () => GummiAirSupportRewardTests.RunAsync(features, Check));
await Run("command challenges", () => CommandChallengeRewardTests.RunAsync(features, Check));
await Run("expansion rewards", () => ExpansionRewardTests.RunAsync(features, Check));
await Run("contact window rewards", () => ContactWindowRewardTests.RunAsync(features, Check));
await Run("Mission gauge pause reward", () => MissionGaugePauseRewardTests.RunAsync(features, Check));
await Run("Stasis and laser rewards", () => StasisAndLaserRewardTests.RunAsync(features, Check));
await Run("Xemnas flight routes", () => SidecarRouteRewardTests.RunAsync(features, Check));
await Run("Gummi input rewards", () => GummiInputRewardTests.RunAsync(features, Check));
await Run("Orb pull rewards", () => OrbPullRewardTests.RunAsync(features, Check));
await Run("Gummi mechanics rewards", () => GummiMechanicsRewardTests.RunAsync(features, Check));
await Run("Runtime rule rewards", () => RuntimeRulesRewardTests.RunAsync(features, Check));
await Run("mechanics rewards", () => MechanicsRewardTests.RunAsync(features, Check));
await Run("reinforcement rewards", () => ReinforcementRewardTests.RunAsync(features, Check));
await Run("ghost return ownership", () => GhostOwnershipTests.RunAsync(features, Check));
await Run("damage guard ownership", () => DamageGuardOwnershipTests.RunAsync(features, Check));
await Run("Drive Revert ownership", () => DriveRevertOwnershipTests.RunAsync(features, Check));
await Run("lock-on pair ownership", () => LockOnPairOwnershipTests.RunAsync(features, Check));
await Run("mission rewards", () => MissionRewardTests.RunAsync(features, Check));
await Run("mission and flight bonuses", () => MissionBonusRewardTests.RunAsync(features, Check));
await Run("minigame challenge", () => MinigameChallengeRewardTests.RunAsync(features, Check));
await Run("merchant tip", () => MerchantTipRewardTests.RunAsync(features, Check));
await Run("material hunt", () => MaterialHuntRewardTests.RunAsync(features, Check));
await Run("enemy experience", () => EnemyExpRewardTests.RunAsync(features, Check));
await Run("accessory AP", () => AccessoryApRewardTests.RunAsync(features, Check));
await Run("party levels", () => PartyLevelRewardTests.RunAsync(features, Check));
await Run("element scan", () => ElementScanRewardTests.RunAsync(features, Check));
await Run("next ability", () => NextAbilityTests.RunAsync(features, Check));
await Run("training promotions", () => TrainingGiftTests.RunAsync(features, Check));
await Run("ability planner", () => AbilityRewardTests.RunAsync(features, Check));
await Run("movement readouts", () => MovementReportTests.RunAsync(features, Check));
await Run("drive training", () => TrainingRewardTests.RunAsync(features, Check));
await Run("training world", () => TrainingWorldTests.RunAsync(features, Check));
await Run("battle bonus preview", () => BattleBonusRewardTests.RunAsync(features, Check));
await Run("chest sweep", () => ChestSweepRewardTests.RunAsync(features, Check));
await Run("recipe trail", () => RecipeLeadTests.RunAsync(features, Check));
await Run("journal hints", () => JournalHintRewardTests.RunAsync(features, Check));
await Run("Moogle equipment crate", () => MoogleCrateRewardTests.RunAsync(features, Check));
await Run("reward safety", () => RewardSafetyTests.RunAsync(features, Check));
await Run("api", () => ApiTests.RunAsync(Check));
await Run("service", () => ServiceTests.RunAsync(Check));
await Run("overlay", () => OverlayTests.RunAsync(features, Check));

Console.WriteLine($"{passed} passed, {failed} failed");
return failed == 0 ? 0 : 1;

async Task Run(string name, Func<Task> suite)
{
    try { await suite().WaitAsync(TimeSpan.FromMinutes(2)); }
    catch (Exception error) { Check(false, $"{name} suite crashed: {error}"); }
}
