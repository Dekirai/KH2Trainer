using System.IO;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using KH2Trainer;
using KH2Trainer.Core;

internal static class EnemyExperienceUiChecks
{
    private sealed class Host : IFeatureHost
    {
        public bool Busy => false;
        public bool ShowDescriptions => true;
        public bool IsFavorite(string id) => false;
        public void ToggleFavorite(FeatureVm feature) { }
        public Task Execute(int command, IReadOnlyList<double> args, string label) =>
            throw new InvalidOperationException("The read-only training preview tried to write gameplay state.");
    }

    private static TrainerSnapshot Frame(int hp=1,int role=1,ulong extra=0)
    {
        var s = new TrainerSnapshot { Connected=true, Status=1, SceneReady=true, ProtocolVersion=BridgeProtocol.Version };
        void Put(int slot,ulong n)
        {
            s.Values[slot]=n;
            s.Valid[slot/64]|=1UL<<(slot%64);
            s.Supported[slot/64]|=1UL<<(slot%64);
        }
        Put(463,unchecked((uint)Environment.TickCount)); Put(456,1); Put(457,(ulong)role); Put(458,0); Put(459,1);
        Put(40,7); Put(47,0); Put(81,620); Put(294,1);
        Put(173,302UL | (50UL<<16) | (150UL<<23) | (2UL<<33) | (1UL<<41) | ((ulong)(uint)hp<<42) | extra);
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
        var feature = new FeatureVm(FeatureCatalog.Load(stream).Single(f => f.Id == "combat.enemy_exp"),
            new Host(), new Dictionary<string, IReadOnlyList<FeatureChoice>>());
        var vm = feature.EnemyForecast!;
        vm.Language=0;
        Check(!vm.HasTarget && !vm.CanCompare && vm.Goal=="","no target offline");
        var view = new EnemyExperienceView { DataContext = vm, Width = 580 };
        void Layout()
        {
            view.Measure(new Size(580, double.PositiveInfinity));
            view.Arrange(new Rect(0, 0, 580, view.DesiredSize.Height));
            view.UpdateLayout();
            view.Dispatcher.Invoke(() => {}, System.Windows.Threading.DispatcherPriority.DataBind);
        }
        Layout();
        var combos = Children<ComboBox>(view).ToDictionary(AutomationProperties.GetName);
        var selection=combos["Training goal"];
        var language=combos["Language"];
        foreach (bool de in new[]{false,true})
        {
            language.SelectedIndex=de ? 0 : 1;
            feature.Update(Frame());
            selection.SelectedIndex=0;
            Layout();
            Check(vm.HasTarget && feature.IsAvailable && vm.CanCompare && selection.Visibility==Visibility.Visible &&
                  vm.Summary.Contains(de?"Schattenlurch":"Shadow") && vm.Summary.Contains("450 EXP") &&
                  vm.Summary.Contains("900 EXP") && vm.Calculation.Contains(de?"Veteran":"Critical"),"localized target and forecast");
            Check(vm.GoalIndex==0 && vm.Goal.Contains("Lv. 8") && vm.NextLevel==(de?"Nächste Stufe":"Next level"),"next level");
            selection.SelectedIndex=1;
            Layout();
            Check(vm.GoalIndex==1 && vm.Goal.Contains("Lv. 9") && vm.Goal.Contains("508 EXP") &&
                vm.Goal.Contains(de?"Erfahrungs-Boost":"Experience Boost") && vm.Goal.Contains("1–2"),"next ability and range");
            Check(Children<TextBlock>(view).Any(t=>t.Text==vm.Goal && t.ActualWidth>0),"goal displayed in card");
        }
        Directory.CreateDirectory(output);
        var preview = new RenderTargetBitmap(580, (int)Math.Ceiling(view.ActualHeight), 96, 96, PixelFormats.Pbgra32);
        preview.Render(view);
        var encoder = new PngBitmapEncoder();
        encoder.Frames.Add(BitmapFrame.Create(preview));
        using (var file = File.Create(Path.Combine(output, "exp-de.png"))) encoder.Save(file);
        feature.Update(Frame(0));
        Layout();
        Check(!vm.Summary.Contains("900 EXP") && vm.Description.Contains("über der Hälfte"),"current HP at normal health");
        var almostFull = Frame(0);
        almostFull.Values[81]=9_999_399;
        feature.Update(almostFull);
        Check(vm.Description.Contains("über der Hälfte") && !vm.Description.Contains("Maximum"), "inactive boost cannot cause cap notice");
        almostFull.Values[173]+=(1UL<<42);
        feature.Update(almostFull);
        Check(vm.Description.Contains("Spielertreffer") && vm.Description.Contains("Maximum") &&
            vm.Summary.Contains("600 EXP"), "active boost and cap conditions both shown");
        feature.Update(Frame(role:2));
        Layout();
        Check(!vm.CanCompare && selection.Visibility==Visibility.Collapsed && vm.Goal=="" && vm.HasTarget,"Roxas has no Sora estimate");
        foreach(int bit in new[]{43,44,45})
        {
            feature.Update(Frame(extra:1UL<<bit));
            Layout();
            Check(!vm.CanCompare && vm.HasTarget && vm.Description.Length>0 && vm.Goal=="" && vm.Summary.EndsWith(" 0 EXP"),"EXP denied");
        }
        feature.Update(TrainerSnapshot.Disconnected);
        Layout();
        Check(!vm.HasTarget && !feature.IsAvailable && !vm.CanCompare && vm.Description=="" && vm.Goal=="" &&
            vm.Calculation=="" && !vm.Summary.Contains("EXP"),"clear last target and calculation after disconnect");
        return new { checks };
    }
}
