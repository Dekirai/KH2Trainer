using System.IO;
using KH2Trainer;
using KH2Trainer.Core;

internal static class DriveRollUiChecks
{
    private sealed class Host : IFeatureHost
    {
        public readonly List<int> Calls = [];
        public bool Busy => false;
        public bool ShowDescriptions => true;
        public bool IsFavorite(string id) => false;
        public void ToggleFavorite(FeatureVm feature) { }
        public Task Execute(int command, IReadOnlyList<double> args, string name)
        {
            if (args.Count != 0) throw new InvalidDataException("A Drive point action takes no arguments.");
            Calls.Add(command);
            return Task.CompletedTask;
        }
    }

    public static object Run()
    {
        using var stream = typeof(FeatureVm).Assembly.GetManifestResourceStream("KH2Trainer.Data.features.json")!;
        var catalog = FeatureCatalog.Load(stream).ToDictionary(f => f.Id);
        var host = new Host();
        FeatureVm Row(string id) => new(catalog[id], host, new Dictionary<string, IReadOnlyList<FeatureChoice>>());
        var clear = Row("drive.clear_anti_tier");
        var boost = Row("drive.final_boost");
        var attempts = Row("drive.final_attempts");
        var threshold = Row("drive.final_threshold");
        var anti = Row("drive.anti_party_gate");
        var mickey = Row("rescue.party_gate");
        var mission = Row("mission.id");
        var crate = Row("inventory.moogle_crate");
        var crateStock = Row("inventory.moogle_crate_mask");
        var frame = new TrainerSnapshot { Connected = true, Status = 1, ProtocolVersion = BridgeProtocol.Version, SceneReady = true };
        int checks = 0;
        void Check(bool ok, string error) { checks++; if (!ok) throw new InvalidDataException(error); }
        void Set(int slot, double value)
        {
            frame.Values[slot] = value;
            frame.Valid[slot / 64] |= 1UL << (slot % 64);
            frame.Supported[slot / 64] |= 1UL << (slot % 64);
        }
        void Update()
        {
            foreach (var row in new[] {clear, boost, attempts, threshold, anti, mickey, mission, crate, crateStock}) row.Update(frame);
        }
        Set(GameplayState.PublicationTickSlot, unchecked((uint)Environment.TickCount));
        Set(GameplayState.KnownSlot, 1); Set(GameplayState.RoleSlot, (int)PlayerRole.Sora);
        Set(GameplayState.BlockersSlot, 0); Set(GameplayState.ControllableSlot, 1); Set(GameplayState.FormSlot, 0);
        Set(1010, 7); Set(1016, 0); Set(1017, 3); Set(1018, 1); Set(1019, 0); Set(1020, 4);
        Set(1021, 1); Set(1022, 9); Set(1023, 18); Set(208, 153);
        Update();
        Check(clear.IsAvailable && boost.IsAvailable, "Both actions available for their published state");
        clear.ApplyCommand.Execute(null); boost.ApplyCommand.Execute(null);
        Check(host.Calls.SequenceEqual([2016,2023]), "Dispatch one command per button");
        Check(attempts.LiveValue == "1" && threshold.LiveValue == "9 %" && boost.LiveValue == "18 pp", "Conditional Final roll and one-step gain");
        Check(anti.LiveValue == "Party check waived by mission" && mickey.LiveValue == "Party permits rescue roll", "Distinct party rules");
        Check(crate.IsAvailable && crateStock.LiveValue == "Elven Bandanna", "Available crate stacks are named");
        var item = crate.Arguments.Single();
        item.SelectedChoice = item.Choices.Single(c => c.Value == 11);
        Check(!crate.IsAvailable, "A full specific item is disabled immediately");
        item.SelectedChoice = item.Choices.Single(c => c.Value == 67);
        Check(crate.IsAvailable, "Changing to an available item re-enables the button without another sample");
        Check(mission.LiveValue.Contains("153") && mission.LiveValue.Contains("Xaldin") && mission.WrapLiveValue, "Story Xaldin labeled");
        Set(208,440); Set(1010,4); Set(1023,0); Update();
        Check(mission.LiveValue == "440" && !clear.IsAvailable && !boost.IsAvailable, "Different mission and saturated counters handled");
        Set(1010,7); Set(1023,18); Set(GameplayState.FormSlot, 5); Update();
        Check(!clear.IsAvailable && !boost.IsAvailable, "No actions when already in a form");
        Check(catalog["mission.id"].Choices.Count == 11 && catalog["mission.id"].Choices.Select(c => c.Value).Distinct().Count() == 11, "Eleven unique original boss missions");
        Set(GameplayState.PublicationTickSlot, unchecked((uint)Environment.TickCount-10000)); Update();
        Check(new[]{anti,mickey,attempts,threshold}.All(r => !r.IsAvailable && r.LiveValue == "—"), "Stale party and unlock data hidden");
        return new { checks };
    }
}
