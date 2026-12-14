using System.IO;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using KH2Trainer;
using KH2Trainer.Core;

internal static class AccessoryApUiChecks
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
        for(int i=641;i<=647;++i) Put(i,0);
        Put(641,1); Put(642,128); Put(645,2);
        Put(646,2UL<<48|33UL|8UL<<6); // Lucky Ring, Cosmic Ring
        Put(647,20UL|28UL<<16|25UL<<32);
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
        var feature = new FeatureVm(FeatureCatalog.Load(stream).Single(f => f.Id == "player.accessory_ap"),
            new Host(), new Dictionary<string, IReadOnlyList<FeatureChoice>>());
        var vm = feature.AccessoryGuide!;
        vm.Language=0;
        Check(!vm.HasPlayer && vm.Items.Count==0,"no target offline");
        var view = new AccessoryApView { DataContext = vm, Width = 580 };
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
        var slot=combos["Accessory slot"];
        var item=combos["Spare accessory"];
        foreach (bool de in new[]{false,true})
        {
            language.SelectedIndex=de ? 0 : 1;
            feature.Update(Frame());
            Layout();
            Check(vm.HasPlayer && feature.IsAvailable && vm.Slots.Count==2 && vm.Items.Count==3 &&
                vm.Best.Contains(de?"Exekutivring":"Executive's Ring") && vm.Summary.Contains("28"),
                "localized AP and available gear");
            slot.SelectedIndex=1; item.SelectedIndex=2;
            Layout();
            Check(vm.Detail.Contains("-7 AP") && vm.Warning.Contains("4 AP"),"warning on AP deficit");
            slot.SelectedIndex=0; item.SelectedIndex=1;
            Layout();
            Check(vm.Detail.Contains(de?"Glücks-Boost":"Lucky Lucky") && vm.Detail.Contains(de?"Esprit":"MP Rage") &&
                vm.Result.Contains("28 → 33") && vm.ItemIndex==1 && vm.SlotIndex==0,"gear effects and AP preview");
            Check(Children<TextBlock>(view).Any(t=>t.Text==vm.Detail && t.ActualWidth>0),"comparison visible");
        }
        Directory.CreateDirectory(output);
        var preview = new RenderTargetBitmap(580, (int)Math.Ceiling(view.ActualHeight), 96, 96, PixelFormats.Pbgra32);
        preview.Render(view);
        var encoder = new PngBitmapEncoder();
        encoder.Frames.Add(BitmapFrame.Create(preview));
        using (var file = File.Create(Path.Combine(output, "accessory-de.png"))) encoder.Save(file);
        var changed = Frame(2);
        changed.Values[645]=2UL|(99UL<<28);
        feature.Update(changed);
        Layout();
        Check(vm.SlotIndex==1 && vm.Best.Contains("Platz 2"),"best avoids a full return stack");
        slot.SelectedIndex=0;
        Layout();
        Check(vm.HasPlayer && vm.Warning.Contains("99") && vm.Summary.Contains("Roxas"),"full bag blocks return");
        changed.Valid[646/64]&=~(1UL<<(646%64));
        feature.Update(changed);
        Layout();
        Check(!vm.HasPlayer && vm.Items.Count==0 && !feature.IsAvailable && vm.Result=="","clear lost data");
        feature.Update(Frame());
        feature.Update(TrainerSnapshot.Disconnected);
        Layout();
        Check(!vm.HasPlayer && vm.Slots.Count==0 && vm.Detail=="" && vm.Best=="","disconnect clears equipment");
        return new { checks };
    }
}
