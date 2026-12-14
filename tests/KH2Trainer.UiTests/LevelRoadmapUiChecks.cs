using System.IO;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using KH2Trainer;
using KH2Trainer.Core;

internal static class LevelRoadmapUiChecks
{
    private sealed class Host : IFeatureHost
    {
        public bool Busy => false;
        public bool ShowDescriptions => true;
        public bool IsFavorite(string id) => false;
        public void ToggleFavorite(FeatureVm feature) { }
        public Task Execute(int command, IReadOnlyList<double> args, string label) =>
            throw new InvalidOperationException("The read-only level plan tried to write gameplay state.");
    }

    private static TrainerSnapshot Frame(int route, int level, int exp, uint age = 0)
    {
        var frame = new TrainerSnapshot { Connected = true, Status = 1, ProtocolVersion = BridgeProtocol.Version, SceneReady = true };
        void Set(int slot, double value)
        {
            frame.Values[slot] = value;
            frame.Valid[slot / 64] |= 1UL << (slot % 64);
            frame.Supported[slot / 64] |= 1UL << (slot % 64);
        }
        Set(GameplayState.PublicationTickSlot, unchecked((uint)Environment.TickCount - age));
        Set(GameplayState.KnownSlot, 1); Set(GameplayState.RoleSlot, (int)PlayerRole.Sora);
        Set(GameplayState.BlockersSlot, 0); Set(GameplayState.ControllableSlot, 1);
        Set(40, level); Set(47, route); Set(81, exp);
        return frame;
    }
    private static IEnumerable<T> Children<T>(DependencyObject root) where T : DependencyObject
    {
        for (int i = 0; i < VisualTreeHelper.GetChildrenCount(root); i++)
        {
            var child = VisualTreeHelper.GetChild(root, i);
            if (child is T value) yield return value;
            foreach (var descendant in Children<T>(child)) yield return descendant;
        }
    }

    internal static object Run(string output)
    {
        int checks = 0;
        void Check(bool yes, string message)
        {
            checks++;
            if (!yes) throw new InvalidDataException(message);
        }
        using var stream = typeof(FeatureVm).Assembly.GetManifestResourceStream("KH2Trainer.Data.features.json")!;
        var feature = new FeatureVm(FeatureCatalog.Load(stream).Single(f => f.Id == "player.level_roadmap"),
            new Host(), new Dictionary<string, IReadOnlyList<FeatureChoice>>());
        var vm = feature.LevelRoadmap!;
        vm.Language = 1;
        Check(vm.Selection == 0 && !vm.HasProgress, "offline comparison view is available");
        var view = new LevelRoadmapView { DataContext = vm, Width = 580 };
        void Layout()
        {
            view.Measure(new Size(580, double.PositiveInfinity));
            view.Arrange(new Rect(0, 0, 580, view.DesiredSize.Height));
            view.UpdateLayout();
            view.Dispatcher.Invoke(() => {}, System.Windows.Threading.DispatcherPriority.DataBind);
        }
        Layout();
        var combos = Children<ComboBox>(view).ToDictionary(AutomationProperties.GetName);
        var filter = Children<CheckBox>(view).Single();
        Check(!filter.IsEnabled && vm.Rows.Count == 23 && vm.Rows[0].Ability.Contains("Sword – Combo Boost") &&
            vm.Rows[0].Ability.Contains("Shield – Item Boost") && vm.Rows[0].Ability.Contains("Staff – Experience Boost"),
            "compare the three paths offline");
        combos["Language"].SelectedIndex = 0;
        combos["Path preview"].SelectedIndex = 2;
        Layout();
        Check(vm.Selection == 2 && vm.Rows[0].Ability == "Item-Boost" && vm.Rows[^1].Experience == "2.875.578 EXP gesamt",
            "German shield preview and grouped EXP");
        feature.Update(Frame(0, 7, 620));
        Layout();
        Check(feature.IsAvailable && filter.IsEnabled && vm.Rows.Count == 22 && vm.Rows[0].Ability == "Combo-Boost" &&
            vm.Rows[0].Experience == "1.128 EXP gesamt · Noch 508 EXP" &&
            vm.Summary == "Schwert · Erfahrungs-Boost auf Stufe 9 · Noch 508 EXP (1.128 gesamt)",
            "Sora's current choice always drives the live hint; preview only affects the list");
        var listed = vm.Rows;
        feature.Update(Frame(0, 7, 620));
        Check(ReferenceEquals(listed, vm.Rows), "unchanged snapshots preserve the list");
        combos["Path preview"].SelectedIndex = 0;
        Layout();
        Directory.CreateDirectory(output);
        var preview = new RenderTargetBitmap(580, (int)Math.Ceiling(view.ActualHeight), 96, 96, PixelFormats.Pbgra32);
        preview.Render(view);
        var encoder = new PngBitmapEncoder();
        encoder.Frames.Add(BitmapFrame.Create(preview));
        using (var file = File.Create(Path.Combine(output, "level-de.png"))) encoder.Save(file);
        feature.Update(Frame(1, 99, 2_875_578));
        Layout();
        Check(vm.Rows.Count == 0 && vm.Summary == "Stufe 99 erreicht.", "no invented final reward");
        filter.IsChecked = true;
        Layout();
        Check(vm.Rows.Count == 23 && vm.Rows[^1].Experience.EndsWith("Stufe erreicht"), "past levels accessible");
        feature.Update(Frame(1, 99, 2_875_578, 2000));
        Layout();
        Check(!feature.IsAvailable && !filter.IsEnabled && !vm.Rows[^1].Experience.Contains("erreicht") &&
            !vm.Summary.Contains("99"), "stale frame clears all personalized progress");
        return new { checks, comparisonRows = vm.Rows.Count };
    }
}
