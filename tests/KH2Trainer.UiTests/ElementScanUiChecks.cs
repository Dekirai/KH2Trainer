using System.IO;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using KH2Trainer;
using KH2Trainer.Core;

internal static class ElementScanUiChecks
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

    private static TrainerSnapshot Frame(int role=1)
    {
        var s = new TrainerSnapshot { Connected=true, Status=1, SceneReady=true, ProtocolVersion=BridgeProtocol.Version };
        void Put(int slot,ulong n)
        {
            s.Values[slot]=n;
            s.Valid[slot/64]|=1UL<<(slot%64);
            s.Supported[slot/64]|=1UL<<(slot%64);
        }
        Put(463,unchecked((uint)Environment.TickCount)); Put(456,1); Put(457,(ulong)role); Put(458,0); Put(459,1);
        Put(294,121); Put(296,2); Put(109,120UL | (100UL<<16) | (140UL<<32));
        ulong[] factors = [100,0,44,125,50,100,125];
        for (int i=0;i<7;++i) Put(279+i,factors[i]);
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
        var feature = new FeatureVm(FeatureCatalog.Load(stream).Single(f => f.Id == "combat.element_scan"),
            new Host(), new Dictionary<string, IReadOnlyList<FeatureChoice>>());
        var vm = feature.Elements!;
        vm.Language=0;
        Check(!vm.HasTarget && vm.Rows.Count==0,"no target offline");
        var view = new ElementScanView { DataContext = vm, Width = 580 };
        void Layout()
        {
            view.Measure(new Size(580, double.PositiveInfinity));
            view.Arrange(new Rect(0, 0, 580, view.DesiredSize.Height));
            view.UpdateLayout();
            view.Dispatcher.Invoke(() => {}, System.Windows.Threading.DispatcherPriority.DataBind);
        }
        Layout();
        var combos = Children<ComboBox>(view).ToDictionary(AutomationProperties.GetName);
        var language=combos["Language"];
        foreach (bool de in new[]{false,true})
        {
            language.SelectedIndex=de ? 0 : 1;
            feature.Update(Frame());
            Layout();
            Check(vm.HasTarget && feature.IsAvailable && vm.Rows.Count==6 &&
                vm.Summary.Contains(de?"Blitz 156,25 %":"Thunder 156.25%") &&
                vm.Description.Contains(de?"Geteilter Status":"Shared status"),"localized target and shared status");
            Check(vm.Rows[3].Highest && vm.Rows[1].Zero && vm.Rows[1].Own==(de?"120 %":"120%") &&
                vm.Rows[4].Own=="—" && vm.Rows[2].Raw==(de?"44 %":"44%") && vm.Rows[2].Target==(de?"55 %":"55%"),
                "source and received coefficients are separate");
            Check(Children<TextBlock>(view).Any(t=>t.Text==vm.Rows[3].Target && t.ActualWidth>0),"product visible");
        }
        Directory.CreateDirectory(output);
        var preview = new RenderTargetBitmap(580, (int)Math.Ceiling(view.ActualHeight), 96, 96, PixelFormats.Pbgra32);
        preview.Render(view);
        var encoder = new PngBitmapEncoder();
        encoder.Frames.Add(BitmapFrame.Create(preview));
        using (var file = File.Create(Path.Combine(output, "elemente-de.png"))) encoder.Save(file);
        var changed = Frame(2);
        changed.Values[285]=0;
        feature.Update(changed);
        Layout();
        Check(vm.HasTarget && vm.Rows.All(r=>r.Zero && !r.Highest && r.Target=="0 %"),"Roxas general zero");
        changed.Valid[109/64]&=~(1UL<<(109%64));
        feature.Update(changed);
        Layout();
        Check(!vm.HasTarget && vm.Rows.Count==0 && !feature.IsAvailable && vm.Description=="","clear lost lock");
        feature.Update(Frame());
        feature.Update(TrainerSnapshot.Disconnected);
        Layout();
        Check(!vm.HasTarget && vm.Rows.Count==0 && vm.Description=="" && !vm.Summary.Contains("Blitz"),"disconnect clears target");
        return new { checks };
    }
}
