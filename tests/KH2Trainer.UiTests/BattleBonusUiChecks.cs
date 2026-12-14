using System.IO;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using KH2Trainer;
using KH2Trainer.Core;

internal static class BattleBonusUiChecks
{
    private sealed class Host : IFeatureHost
    {
        public bool Busy => false;
        public bool ShowDescriptions => true;
        public bool IsFavorite(string id) => false;
        public void ToggleFavorite(FeatureVm feature) { }
        public Task Execute(int command, IReadOnlyList<double> args, string label) =>
            throw new InvalidOperationException("The read-only battle bonus preview tried to write gameplay state.");
    }


    private static TrainerSnapshot Frame(bool received)
    {
        var s = new TrainerSnapshot { Connected = true, Status = 1, ProtocolVersion = BridgeProtocol.Version, SceneReady = true };
        void Set(int slot, ulong value)
        {
            s.Values[slot] = value;
            s.Valid[slot / 64] |= 1UL << (slot % 64);
            s.Supported[slot / 64] |= 1UL << (slot % 64);
        }
        Set(GameplayState.PublicationTickSlot, unchecked((uint)Environment.TickCount));
        Set(208, 239);
        Set(209, 1);
        Set(1013, 0);
        Set(1014, (received ? 1UL << 21 : 0UL) | (3UL << 26) | (239UL << 28) | (69UL << 38));
        return s;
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
        var feature = new FeatureVm(FeatureCatalog.Load(stream).Single(f => f.Id == "mission.battle_bonus"),
            new Host(), new Dictionary<string, IReadOnlyList<FeatureChoice>>());
        var vm = feature.BattleBonus!;
        vm.Language = 1;

        Check(vm.Worlds.Count == 14 && vm.Selected == 0 && vm.Offline && vm.Rows.Count == 0, "offline auto waits for a mission");
        var view = new BattleBonusView { DataContext = vm, Width = 580 };
        void Layout()
        {
            view.Measure(new Size(580, double.PositiveInfinity));
            view.Arrange(new Rect(0, 0, 580, view.DesiredSize.Height));
            view.UpdateLayout();
            view.Dispatcher.Invoke(() => {}, System.Windows.Threading.DispatcherPriority.DataBind);
        }
        Layout();
        var combos = Children<ComboBox>(view).ToDictionary(AutomationProperties.GetName);
        var world = combos["Bonus world"];
        var battle = combos["Bonus mission"];
        var mode = combos["Bonus difficulty"];
        var seen = new HashSet<int>();
        foreach (var choice in vm.Worlds.Skip(1))
        {
            world.SelectedValue = choice.Id;
            Layout();
            Check(vm.Selected > 0 && battle.IsEnabled && vm.Battles.Count > 0, "world dropdown selects an initial battle");
            foreach (var m in vm.Battles)
            {
                battle.SelectedValue = m.Id;
                Layout();
                Check(vm.Selected == m.Id && vm.Rows.Count > 0 && vm.Summary.Contains(m.Name) && seen.Add(m.Id),
                    "all missions appear exactly once and display real rewards");
            }
        }
        Check(seen.Count == 62, "all battles accessible");
        world.SelectedValue = 18;
        Layout();
        battle.SelectedValue = 239;
        mode.SelectedIndex = 0;
        Layout();
        Check(vm.Rows.Single().Contains("Combo Master") && vm.Rows.Single().Contains("HP +5") && vm.Summary.Contains("without save"),
            "offline English preview is explicit");
        combos["Language"].SelectedIndex = 0;
        mode.SelectedIndex = 1;
        Layout();
        Check(vm.Selected == 239 && vm.Rows.Single().Contains("Combomeister") && vm.Rows.Single().Contains("HP +2"),
            "German and Critical selection update preview in place");
        mode.SelectedIndex = 0;
        world.SelectedValue = 0;
        feature.Update(Frame(false));
        Layout();
        Check(feature.IsAvailable && vm.Mode == 1 && !mode.IsEnabled && !battle.IsEnabled && vm.Rows.Single().Contains("HP +2")
            && vm.Summary.Contains("Noch offen"), "save follows active battle and fixes difficulty");
        feature.Update(Frame(true));
        Layout();
        Check(vm.Summary.Contains("Bereits erhalten"), "one-time status updates immediately");
        world.SelectedValue = 18;
        Layout();
        battle.SelectedValue = 442;
        Layout();
        Check(vm.Shared.Contains("Xemnas") && vm.Rows.Any(x => x.Contains("Drive +1")), "shared reward and Drive limit");
        world.SelectedValue = 5;
        Layout();
        battle.SelectedValue = 22;
        Layout();
        Check(vm.Rows.Count == 4 && vm.Rows.Any(r => r.Contains("Biest") && r.Contains("+35"))
            && vm.Rows.Any(r => r.Contains("Donald") && r.Contains("+1")), "guest HP stays full while Donald's gain is truncated");
        Directory.CreateDirectory(output);
        var preview = new RenderTargetBitmap(580, (int)Math.Ceiling(view.ActualHeight), 96, 96, PixelFormats.Pbgra32);
        preview.Render(view);
        var encoder = new PngBitmapEncoder();
        encoder.Frames.Add(BitmapFrame.Create(preview));
        using (var file = File.Create(Path.Combine(output, "kampfbonus-de.png"))) encoder.Save(file);
        feature.Update(new TrainerSnapshot());
        Layout();
        Check(vm.Offline && vm.Selected == 22 && vm.Mode == 0 && mode.IsEnabled && vm.Summary.Contains("ohne Spielstand"),
            "disconnect clears live flags and restores the offline choice");
        return new { checks, worlds = vm.Worlds.Count - 1, missions = seen.Count };
    }
}
