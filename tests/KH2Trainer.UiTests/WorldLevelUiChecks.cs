using System.IO;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using KH2Trainer;
using KH2Trainer.Core;

internal static class WorldLevelUiChecks
{
    private sealed class Host : IFeatureHost
    {
        public bool Busy => false;
        public bool ShowDescriptions => true;
        public bool IsFavorite(string id) => false;
        public void ToggleFavorite(FeatureVm feature) { }
        public Task Execute(int command, IReadOnlyList<double> args, string label) =>
            throw new InvalidOperationException("The read-only world level comparison tried to write gameplay state.");
    }


    private static TrainerSnapshot Frame(bool fixedLevel = false, uint flags = 1)
    {
        var s = new TrainerSnapshot { Connected = true, Status = 1, ProtocolVersion = BridgeProtocol.Version, SceneReady = true };
        void Set(int slot, ulong value)
        {
            s.Values[slot] = value;
            s.Valid[slot / 64] |= 1UL << (slot % 64);
            s.Supported[slot / 64] |= 1UL << (slot % 64);
        }
        Set(GameplayState.PublicationTickSlot, unchecked((uint)Environment.TickCount));

        Set(GameplayState.KnownSlot,1); Set(GameplayState.RoleSlot,(ulong)PlayerRole.Sora);
        Set(GameplayState.BlockersSlot,0); Set(GameplayState.ControllableSlot,1);
        Set(40,12); Set(47,0); Set(81,(ulong)LevelRoutes.Steps[11].Total);
        Set(66,8); Set(67,2);
        Set(1015, flags | (fixedLevel ? (99UL << 21) | (1UL << 28) : 9UL << 21) | (8UL << 29) | (2UL << 34));
        int[] slots = [367,374,375,419];
        var opened = new ulong[4];
        foreach (int world in new[] {2,4,5,6})
        {
            int k = MaterialChestChecklist.Rooms(world)[0].Chests[0].MaskIndex;
            opened[k/40] |= 1UL<<(k%40);
        }
        for (int i=0;i<4;i++) Set(slots[i],opened[i]);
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
        var feature = new FeatureVm(FeatureCatalog.Load(stream).Single(f => f.Id == "world.battle_levels"),
            new Host(), new Dictionary<string, IReadOnlyList<FeatureChoice>>());
        var vm = feature.WorldLevels!;
        vm.Language = 1;


        Check(!vm.Live && vm.Rows.Count==0 && vm.ReferenceText=="4 base EXP", "offline level lookup");
        var view = new WorldLevelView { DataContext = vm, Width = 580 };
        void Layout()
        {
            view.Measure(new Size(580, double.PositiveInfinity));
            view.Arrange(new Rect(0,0,580,view.DesiredSize.Height));
            view.UpdateLayout();
            view.Dispatcher.Invoke(() => {}, System.Windows.Threading.DispatcherPriority.DataBind);
        }
        Layout();
        var combos=Children<ComboBox>(view).ToDictionary(AutomationProperties.GetName);
        var filter=Children<CheckBox>(view).Single();
        for (int i=1;i<=99;++i)
        {
            combos["Level lookup"].SelectedItem=i;
            Layout();
            Check(vm.Reference==i && vm.ReferenceText==$"{WorldLevels.BaseXp(i)} base EXP","all original reference levels");
        }
        feature.Update(Frame());
        Layout();
        Check(feature.IsAvailable && vm.Live && vm.Rows.Count==13 && vm.Rows[0].Current &&
            vm.Rows[0].Battle=="9" && vm.Rows[0].BaseXp==14 && vm.Rows[1].World.Contains("Beast"),
            "current first, then closest level");
        Check(vm.Advice.Contains("Courtyard") && vm.Advice.Contains("Access"),"conditional area suggestion");
        Check(vm.Rows.All(r=>!r.World.Contains("Atlantica")&&!r.World.Contains("100 Acre")),"no minigame suggestions");
        Check(vm.Rows.Single(r=>r.World=="Twilight Town").Battle=="1*","fallback identified");
        filter.IsChecked=true;
        Layout();
        Check(vm.KnownOnly && vm.Rows.Count==5 && vm.Rows.Count(r=>r.Evidence=="Chest")==4,"chest filter counts worlds");
        combos["Language"].SelectedIndex=0;
        Layout();
        Check(vm.Rows[0].World=="Das Land der Drachen" && vm.Advice.Contains("Zugang") && vm.ReferenceText=="400 Basis-EXP",
            "localized comparison and evidence");
        filter.IsChecked=false;
        feature.Update(Frame(true));
        Layout();
        Check(vm.Rows.Count==13 && vm.Summary.Contains("Feste Stufe 99") && vm.Summary.Contains("400 Basis-EXP") &&
            vm.Rows[0].Battle=="9" && vm.Rows[0].BaseXp==14 && vm.Advice.Contains("Sonderstufe"),
            "fixed battle preserves separate regular values");
        Directory.CreateDirectory(output);
        var preview=new RenderTargetBitmap(580,(int)Math.Ceiling(view.ActualHeight),96,96,PixelFormats.Pbgra32);
        preview.Render(view);
        var encoder=new PngBitmapEncoder();
        encoder.Frames.Add(BitmapFrame.Create(preview));
        using(var file=File.Create(Path.Combine(output,"weltstufen-de.png"))) encoder.Save(file);
        feature.Update(Frame(false,17));
        Layout();
        Check(vm.Rows[0].Battle=="34" && vm.Advice.Contains("weicht"),"new flag does not overwrite loaded level");
        filter.IsChecked=true;
        feature.Update(new TrainerSnapshot());
        Layout();
        Check(!vm.Live && !vm.KnownOnly && vm.Rows.Count==0 && !feature.IsAvailable && vm.Reference==99,
            "disconnect clears field data but preserves offline lookup");
        return new { checks, worlds=WorldLevels.Places.Count, levels=vm.Levels.Count };
    }
}
