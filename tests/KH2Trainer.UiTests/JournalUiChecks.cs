using System.Globalization;
using System.IO;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using KH2Trainer;
using KH2Trainer.Core;

internal static class JournalUiChecks
{
    private sealed class Host : IFeatureHost
    {
        public bool Busy => false;
        public bool ShowDescriptions => true;
        public bool IsFavorite(string id) => false;
        public void ToggleFavorite(FeatureVm feature) { }
        public Task Execute(int command, IReadOnlyList<double> args, string name) =>
            throw new InvalidOperationException("Journal displays are read only.");
    }

    private static T? Find<T>(DependencyObject root) where T : DependencyObject
    {
        if (root is T match) return match;
        for (int i = 0; i < VisualTreeHelper.GetChildrenCount(root); ++i)
            if (Find<T>(VisualTreeHelper.GetChild(root,i)) is T found) return found;
        return null;
    }

    public static object Run(Application app)
    {
        using var stream = typeof(FeatureVm).Assembly.GetManifestResourceStream("KH2Trainer.Data.features.json")!;
        var catalog = FeatureCatalog.Load(stream).ToDictionary(f => f.Id);
        var host = new Host();
        FeatureVm Row(string id) => new(catalog[id], host, new Dictionary<string, IReadOnlyList<FeatureChoice>>());
        var frame = new TrainerSnapshot { Connected=true, Status=1, SceneReady=true, ProtocolVersion=BridgeProtocol.Version };
        void Set(int slot, double value)
        {
            frame.Values[slot]=value;
            frame.Valid[slot/64] |= 1UL<<(slot%64);
            frame.Supported[slot/64] |= 1UL<<(slot%64);
        }
        int checks=0;
        void Check(bool yes,string message) { ++checks; if(!yes) throw new InvalidDataException(message); }
        var original=CultureInfo.CurrentUICulture;
        try
        {
            CultureInfo.CurrentUICulture=CultureInfo.GetCultureInfo("de-DE");
            Set(GameplayState.PublicationTickSlot,unchecked((uint)Environment.TickCount));
            var pieces=Row("journal.puzzle_total");
            var solved=Row("journal.puzzle_solved");
            var hint=Row("journal.puzzle_hint");
            var world=Row("journal.treasure_world");
            Set(255,144); Set(256,0); Set(257,1); Set(260,2);
            foreach(var row in new[]{pieces,solved,hint,world}) row.Update(frame);
            Check(pieces.LiveValue=="144 / 144" && !solved.LiveValue.Contains("Erwachen"), "All inventory pieces may coexist with an unsolved board.");
            Set(256,1|8); solved.Update(frame);
            Check(solved.LiveValue.Contains("Erwachen") && solved.LiveValue.Contains("EDGE"), "Both German journal names visible.");
            Check(hint.LiveValue == PuzzleJournal.Hint(1,true) && hint.LiveValue.Contains("Teil"), "Localized puzzle location.");
            Check(world.LiveValue.Contains("Twilight Town"), "Readable current treasure world.");
            var distinct = new HashSet<string>();
            for(int i=1;i<=158;++i)
            {
                var en=PuzzleJournal.Hint(i,false); var de=PuzzleJournal.Hint(i,true);
                Check(en is not null && de is not null && en.Contains("piece ") && de.Contains("Teil "), "Retail labels are bilingual.");
                distinct.Add(en!);
            }
            Check(distinct.Count>=144 && PuzzleJournal.Hint(0,true)==null && PuzzleJournal.Hint(159,false)==null, "Puzzle placement bounds.");
            Set(GameplayState.PublicationTickSlot,unchecked((uint)Environment.TickCount-60000));
            foreach(var row in new[]{pieces,solved,hint,world}) { row.Update(frame); Check(row.LiveValue=="—" && !row.IsAvailable, "Stale journal publication is hidden."); }
            var planner=Row("synthesis.planner");
            planner.Update(TrainerSnapshot.Disconnected);
            var view=new ContentPresenter {Content=planner,ContentTemplate=(DataTemplate)app.FindResource("FeatureReadoutTemplate")};
            view.Measure(new Size(650,1200)); view.Arrange(new Rect(0,0,650,view.DesiredSize.Height)); view.UpdateLayout();
            Check(!planner.IsAvailable && planner.LiveValue=="—" && Find<SynthesisPlannerView>(view)?.DataContext==planner.RecipePlanner, "Offline planner is reachable through the shared readout template.");
            Check(Find<Button>(view) is not null, "Planner retains its favorite button.");
            return new {checks,puzzlePlacements=158};
        }
        finally { CultureInfo.CurrentUICulture=original; }
    }
}
