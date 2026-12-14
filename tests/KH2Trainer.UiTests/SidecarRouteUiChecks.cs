using System.IO;
using KH2Trainer;
using KH2Trainer.Core;

internal static class SidecarRouteUiChecks
{
    private sealed class Host : IFeatureHost
    {
        public bool Busy => false;
        public bool ShowDescriptions => true;
        public bool IsFavorite(string id) => false;
        public void ToggleFavorite(FeatureVm feature) { }
        public List<(int Command, double[] Args)> Calls { get; } = [];
        public Task Execute(int command, IReadOnlyList<double> args, string label)
        {
            Calls.Add((command, args.ToArray()));
            return Task.CompletedTask;
        }
    }

    internal static TrainerSnapshot Frame(int ready, int section, int phase, int cursor, int outcome = 0, int direction = 0)
    {
        var s = new TrainerSnapshot { Connected = true, ProtocolVersion = BridgeProtocol.Version, Status = 1, SceneReady = false };
        void Set(int slot, double value)
        {
            s.Values[slot] = value;
            s.Valid[slot / 64] |= 1UL << (slot % 64);
            s.Supported[slot / 64] |= 1UL << (slot % 64);
        }
        Set(GameplayState.PublicationTickSlot, unchecked((uint)Environment.TickCount));
        Set(897, 0); Set(898, ready); Set(899, section); Set(900, phase); Set(901, cursor);
        Set(902, 40); Set(903, 0); Set(904, 300);
        Set(905, outcome == 0 ? 0 : 19); Set(906, outcome); Set(907, outcome == 0 ? 0 : 77); Set(908, outcome == 0 ? 0 : 1);
        Set(909, 0x76543210u); Set(923, 0xfedcba98u);
        Set(924, outcome == 0 ? 0 : section); Set(925, direction); Set(926, outcome == 0 ? 0 : 3);
        return s;
    }

    public static object Run()
    {
        using var source = typeof(FeatureVm).Assembly.GetManifestResourceStream("KH2Trainer.Data.features.json")!;
        var host = new Host();
        var rows = FeatureCatalog.Load(source).Where(f => f.Category == "Xemnas flight route")
            .Select(f => new FeatureVm(f, host, new Dictionary<string, IReadOnlyList<FeatureChoice>>())).ToArray();
        var move = rows.Single(f => f.Id == "sidecar.route_move");
        var choice = move.Arguments.Single();
        int checks = 0;
        void Check(bool ok, string description) { checks++; if (!ok) throw new InvalidDataException(description); }
        void Update(TrainerSnapshot frame) { foreach (var row in rows) row.Update(frame); }
        string Display(string suffix) => rows.Single(f => f.Id == "sidecar.route_" + suffix).LiveValue;

        var page = CategoryLayout.Build(rows).Single();
        var tab = page.Tabs.Single();
        var group = tab.Groups.Single();
        Check(page.Key == "world" && tab.Title == "Xemnas flight" && group.Controls.SequenceEqual([move]) && group.Readouts.Count == 9,
            "The world page exposes the flight route action and its nine readouts in one tab");
        Check(choice.IsChoice && choice.Choices.Select(c => (c.Label, c.Value)).SequenceEqual([("Next section", 1d), ("Previous section", -1d)]) &&
              choice.SelectedChoice?.Value == 1, "Manual travel offers only the two named directions and defaults to the next section");
        Update(Frame(1, 1, 0, 0));
        Check(move.IsAvailable && move.ApplyCommand.CanExecute(null) && Display("ready") == "Next" && Display("phase") == "Stopped",
            "At the first route endpoint the next command is enabled without field player control");
        move.ApplyCommand.Execute(null);
        choice.SelectedChoice = choice.Choices.Single(c => c.Value == -1);
        Check(!move.IsAvailable && !move.ApplyCommand.CanExecute(null), "Selecting the unavailable direction disables the action immediately");
        move.ApplyCommand.Execute(null);
        Update(Frame(2, 5, 0, 5));
        Check(move.IsAvailable && move.ApplyCommand.CanExecute(null) && Display("ready") == "Previous",
            "At the last route endpoint the previous command is enabled");
        move.ApplyCommand.Execute(null);
        Check(host.Calls.Count == 2 && host.Calls.All(c => c.Command == 1897) &&
              host.Calls[0].Args.SequenceEqual([1d]) && host.Calls[1].Args.SequenceEqual([-1d]),
              "The manual button sends exactly one signed step and ignores disabled clicks");
        Update(Frame(3, 3, 0, 3, outcome: 1, direction: -1));
        Check(!move.ApplyCommand.CanExecute(null) && Display("result") == "Accepted",
            "A pending flight request blocks another manual start even if the cached direction mask is ready");
        foreach (var (phase, direction, label) in new[] { (1, 1, "Moving forward"), (2, -1, "Moving backward") })
        {
            Update(Frame(0, 2, phase, 2, outcome: 2, direction: direction));
            Check(!move.ApplyCommand.CanExecute(null) && Display("phase") == label && Display("result") == "Transition started",
                "A confirmed route start shows its actual phase and keeps further travel disabled");
        }
        var stale = Frame(3, 3, 0, 3);
        stale.Values[GameplayState.PublicationTickSlot] = unchecked((uint)Environment.TickCount - 2000);
        Update(stale);
        Check(!move.ApplyCommand.CanExecute(null) && group.Readouts.All(row => row.LiveValue == "—"),
            "All flight values and the travel action expire together");
        return new { checks, featureCount = rows.Length };
    }
}
