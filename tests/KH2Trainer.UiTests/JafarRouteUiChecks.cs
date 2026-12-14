using System.IO;
using KH2Trainer;
using KH2Trainer.Core;

internal static class JafarRouteUiChecks
{
    private sealed class Host : IFeatureHost
    {
        public bool Busy => false;
        public bool ShowDescriptions => true;
        public bool IsFavorite(string id) => false;
        public void ToggleFavorite(FeatureVm feature) { }
        public Task Execute(int command, IReadOnlyList<double> args, string label) =>
            throw new InvalidOperationException("The read-only route has no command.");
    }

    public static object Run()
    {
        using var stream = typeof(FeatureVm).Assembly.GetManifestResourceStream("KH2Trainer.Data.features.json")!;
        var host = new Host();
        var rows = FeatureCatalog.Load(stream).Where(f => f.Category == "Jafar flight route")
            .Select(f => new FeatureVm(f, host, new Dictionary<string, IReadOnlyList<FeatureChoice>>())).ToArray();
        int checks = 0;
        void Check(bool success, string message)
        {
            ++checks;
            if (!success) throw new InvalidDataException(message);
        }
        Check(rows.Length == 3 && CategoryLayout.Build(rows).Single().Key == "world", "Jafar route navigation");
        Check(rows.All(row => row.IsReadOnly && !row.ShowApplyButton), "Jafar route has no executable controls");

        var frame = new TrainerSnapshot { Connected = true, Status = 1, ProtocolVersion = BridgeProtocol.Version, SceneReady = true };
        void Set(int slot, double value)
        {
            frame.Values[slot] = value;
            frame.Valid[slot / 64] |= 1UL << (slot % 64);
            frame.Supported[slot / 64] |= 1UL << (slot % 64);
        }
        void Update() { foreach (var row in rows) row.Update(frame); }
        Set(GameplayState.PublicationTickSlot, unchecked((uint)Environment.TickCount));
        Set(1007, 11); Set(1008, -1); Set(1009, 0);
        Update();
        Check(rows.All(row => row.IsAvailable) && rows.Select(row => row.LiveValue).SequenceEqual(["11", "No target", "Backward"]),
            "live route index, no-target sentinel and direction displayed");
        Set(1008, 0);
        foreach (var (value, label) in new[] { (0, "Backward"), (1, "Forward"), (2, "Backward (locked)"), (3, "Forward (locked)") })
        {
            Set(1009, value); Update();
            Check(rows[1].LiveValue == "0" && rows[2].LiveValue == label, "target zero distinguishable and direction rendered");
        }
        Set(GameplayState.PublicationTickSlot, unchecked((uint)Environment.TickCount - 10_000));
        Update();
        Check(rows.All(row => !row.IsAvailable && row.LiveValue == "—"), "stalled game publication hidden");
        Set(GameplayState.PublicationTickSlot, unchecked((uint)Environment.TickCount));
        foreach (int slot in new[] { 1007, 1008, 1009 }) frame.Valid[slot / 64] &= ~(1UL << (slot % 64));
        Update();
        Check(rows.All(row => !row.IsAvailable && row.LiveValue == "—"), "unassigned route hidden");
        return new { checks };
    }
}
