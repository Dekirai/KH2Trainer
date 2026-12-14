using System.IO;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using KH2Trainer;
using KH2Trainer.Core;

internal static class ChestChecklistUiChecks
{
    private sealed class Host : IFeatureHost
    {
        public bool Busy => false;
        public bool ShowDescriptions => true;
        public bool IsFavorite(string id) => false;
        public void ToggleFavorite(FeatureVm feature) { }
        public Task Execute(int command, IReadOnlyList<double> args, string label) =>
            throw new InvalidOperationException("The read-only checklist tried to write gameplay state.");
    }

    private static readonly int[] ChestSlots = [367, 374, 375, 419];
    private static TrainerSnapshot Frame(int world, int room, IEnumerable<int>? opened = null)
    {
        var snapshot = new TrainerSnapshot { Connected = true, Status = 1, ProtocolVersion = BridgeProtocol.Version, SceneReady = true };
        void Set(int slot, ulong value)
        {
            snapshot.Values[slot] = value;
            snapshot.Supported[slot / 64] |= 1UL << (slot % 64);
            snapshot.Valid[slot / 64] |= 1UL << (slot % 64);
        }
        Set(GameplayState.PublicationTickSlot, unchecked((uint)Environment.TickCount));
        Set(66, (ulong)world);
        Set(67, (ulong)room);
        var masks = new ulong[4];
        foreach (int i in opened ?? []) masks[i / 40] |= 1UL << (i % 40);
        for (int i = 0; i < masks.Length; i++) Set(ChestSlots[i], masks[i]);
        return snapshot;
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
        var feature = new FeatureVm(FeatureCatalog.Load(stream).Single(f => f.Id == "journal.material_chest_checklist"),
            new Host(), new Dictionary<string, IReadOnlyList<FeatureChoice>>());
        var vm = feature.ChestChecklist!;
        vm.Language = 1;
        Check(vm.Rooms.Count == 0 && !vm.HasProgress && vm.Worlds.Count == 15, "offline auto-world waits for a selection");
        var rooms = MaterialChestChecklist.Worlds.SelectMany(MaterialChestChecklist.Rooms).ToArray();
        var chests = rooms.SelectMany(r => r.Chests).OrderBy(c => c.MaskIndex).ToArray();
        Check(rooms.Length == 79 && chests.Length == 160 && chests.Select(c => c.MaskIndex).SequenceEqual(Enumerable.Range(0, 160)),
            "all 160 original chests appear exactly once across 79 rooms");
        for (int i = 0; i < chests.Length; ++i)
        {
            var row = MaterialSources.Chests[i];
            var source = MaterialChestChecklist.Rooms(rooms.Single(r => r.Place.Key == row.RoomKey).Place.World);
            Check(chests[i].Id == row.Id && chests[i].Material.Id == row.Item && source.Single(r => r.Place.Key == row.RoomKey).Chests.Contains(chests[i]),
                "original chest index, location and contents stay paired");
        }
        var view = new ChestChecklistView { DataContext = vm, Width = 580 };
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
        combos["Checklist world"].SelectedValue = 8;
        Layout();
        Check(vm.World == 8 && vm.Rooms.Count == 6 && vm.Summary.Contains("9 original material chests") && !filter.IsEnabled &&
            vm.Rooms[0].Contents.Any(c => c == "Chest #245 · Dark Shard"), "offline original chest names have no invented status");
        combos["Language"].SelectedIndex = 0;
        Layout();
        Check(vm.World == 8 && vm.Rooms[0].Heading == "Bambus-Hain" && vm.Rooms[0].Contents.Contains("Truhe #245 · Finstersplitter"),
            "German selection keeps the chosen world and localizes the original records");
        combos["Checklist world"].SelectedValue = 0;
        feature.Update(Frame(8, 3, [0, 136]));
        Layout();
        Check(feature.IsAvailable && filter.IsEnabled && vm.Summary.Contains("2/9") && vm.Rooms[0].Heading.StartsWith("Hochland-Pass"),
            "follows the current world and prioritizes the current room");
        var shown = vm.Rooms;
        feature.Update(Frame(8, 3, [0, 136]));
        Check(ReferenceEquals(shown, vm.Rooms), "an unchanged publication preserves the visible room list");
        filter.IsChecked = true;
        Layout();
        Check(vm.OnlyUnopened && !vm.Rooms.Any(r => r.Heading.StartsWith("Bambus-Hain"))
            && vm.Rooms.Sum(r => r.Contents.Count) == 7, "completed room and opened chests disappear from the filter");
        Directory.CreateDirectory(output);
        var preview = new RenderTargetBitmap(580, (int)Math.Ceiling(view.ActualHeight), 96, 96, PixelFormats.Pbgra32);
        preview.Render(view);
        var encoder = new PngBitmapEncoder();
        encoder.Frames.Add(BitmapFrame.Create(preview));
        using (var file = File.Create(Path.Combine(output, "materialtruhe-de.png"))) encoder.Save(file);
        feature.Update(Frame(11, 0));
        Check(vm.Rooms.Count == 0 && vm.Summary.Contains("Atlantica"), "empty world does not borrow other worlds' treasure");
        combos["Checklist world"].SelectedValue = 8;
        foreach (var i in new[] { 0, 39, 40, 79, 80, 119, 120, 159 })
        {
            var chest = chests[i];
            var room = rooms.Single(r => r.Chests.Contains(chest));
            vm.World = room.Place.World;
            vm.OnlyUnopened = false;
            feature.Update(Frame(8, 0, [i]));
            var row = vm.Rooms.Single(r => r.Heading.StartsWith(room.Place.De + " ·", StringComparison.Ordinal));
            Check(row.Contents.Contains($"Truhe #{chest.Id} · {chest.Material.De} · geöffnet") &&
                vm.Rooms.SelectMany(r => r.Contents).Count(c => c.EndsWith(" · geöffnet")) == 1, "all four words and their boundary bits map to the right chest");
        }
        vm.World = 8;
        vm.OnlyUnopened = true;
        var partial = Frame(8, 0);
        partial.Supported[419 / 64] &= ~(1UL << (419 % 64));
        feature.Update(partial);
        Check(vm.World == 8 && !vm.HasProgress && !vm.OnlyUnopened && vm.Rooms.Count == 6,
            "incomplete word set clears stale open/closed indications and preserves explicit browsing");
        feature.Update(new TrainerSnapshot());
        Check(!feature.IsAvailable && vm.Rooms[0].Contents.Contains("Truhe #245 · Finstersplitter"), "disconnect leaves original content browseable");
        return new { checks, worlds = MaterialChestChecklist.Worlds.Count, rooms = rooms.Length, chests = chests.Length };
    }
}
