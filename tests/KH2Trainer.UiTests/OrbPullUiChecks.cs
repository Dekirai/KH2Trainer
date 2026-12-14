using System.IO;
using KH2Trainer;
using KH2Trainer.Core;
internal static class OrbPullUiChecks
{
    private sealed class Host : IFeatureHost
    {
        public bool Busy => false; public bool ShowDescriptions => true; public List<(int Command, double[] Args)> Calls { get; } = [];
        public bool IsFavorite(string id) => false; public void ToggleFavorite(FeatureVm feature) { }
        public Task Execute(int command, IReadOnlyList<double> args, string label) { Calls.Add((command, args.ToArray())); return Task.CompletedTask; }
    }
    private static void Set(TrainerSnapshot s, int slot, double v) { s.Values[slot] = v; s.Valid[slot / 64] |= 1UL << (slot % 64); s.Supported[slot / 64] |= 1UL << (slot % 64); }
    public static object Run()
    {
        using var stream = typeof(FeatureVm).Assembly.GetManifestResourceStream("KH2Trainer.Data.features.json")!;
        var host = new Host(); var rows = FeatureCatalog.Load(stream).Where(x => x.Id.StartsWith("loot.orb_pull", StringComparison.Ordinal)).ToDictionary(x => x.Id, x => new FeatureVm(x, host, new Dictionary<string, IReadOnlyList<FeatureChoice>>()));
        int checks = 0; void Check(bool ok, string why) { checks++; if (!ok) throw new InvalidDataException(why); }
        var s = new TrainerSnapshot { Connected = true, ProtocolVersion = BridgeProtocol.Version, Status = 1, SceneReady = true };
        Set(s, 463, unchecked((uint)Environment.TickCount)); for (int i = 930; i <= 939; i++) Set(s, i, 0); Set(s, 938, 99); Set(s, 931, 12); Set(s, 935, 1);
        var row = rows["loot.orb_pull"]; row.Update(s); Check(row.IsAvailable, "Orb movement enables with native pool readiness and field scene");
        row.ApplyCommand.Execute(null); Check(host.Calls[^1].Command == 1930 && host.Calls[^1].Args.SequenceEqual(new double[] { 8 }), "Manual action exposes only its useful maximum, not a nonce");
        Check(rows.Values.All(x => !x.Definition.CanSaveInProfile), "Orb actions and observations never replay through profiles");
        Set(s, 935, 0); row.Update(s); Check(!row.IsAvailable, "Unavailable pool disables orb movement"); Set(s, 935, 1);
        Set(s, 931, 0); row.Update(s); Check(!row.IsAvailable, "Empty eligible list disables orb movement"); Set(s, 931, 12);
        Set(s, 932, 1); Set(s, 933, 1); Set(s, 936, 8); row.Update(s); Check(!row.IsAvailable, "Pending orb receipt disables another dispatch");
        Set(s, 933, 2); Set(s, 937, 0); row.Update(s); Check(!row.IsAvailable, "Completed receipt with no movement is malformed");
        Set(s, 937, 1); row.Update(s); Check(row.IsAvailable, "Completed up-to-eight action with one moved orb is valid");
        s = s with { SceneReady = false }; row.Update(s); Check(!row.IsAvailable, "No field scene blocks orb movement");
        s = s with { SceneReady = true }; s.Valid[938 / 64] &= ~(1UL << (938 % 64)); row.Update(s); Check(!row.IsAvailable, "Missing receipt bridge prevents orb dispatch");
        return new { checks, featureCount = rows.Count, liveGame = false };
    }
}
