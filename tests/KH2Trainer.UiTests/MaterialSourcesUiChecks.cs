using System.IO;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Threading;
using KH2Trainer;
using KH2Trainer.Core;

internal static class MaterialSourcesUiChecks
{
    private static readonly int[] ChestSlots = [367,374,375,419];
    private const ulong FullWord = (1UL << 40) - 1;
    private static int checks;

    private sealed class Host : IFeatureHost
    {
        public bool Busy => false;
        public bool ShowDescriptions => true;
        public bool IsFavorite(string id) => false;
        public void ToggleFavorite(FeatureVm feature) { }
        public Task Execute(int command, IReadOnlyList<double> values, string label) =>
            throw new InvalidOperationException("The read-only source guide submitted a gameplay command.");
    }

    private static void Check(bool success, string description)
    {
        ++checks;
        if (!success) throw new InvalidDataException(description);
    }

    private static void Set(TrainerSnapshot frame, int slot, double value)
    {
        frame.Values[slot] = value;
        frame.Valid[slot/64] |= 1UL << (slot%64);
        frame.Supported[slot/64] |= 1UL << (slot%64);
    }

    private static TrainerSnapshot Frame(int world = 8, int room = 0)
    {
        var frame = new TrainerSnapshot { Connected=true, Status=1, SceneReady=true, ProtocolVersion=BridgeProtocol.Version };
        Set(frame,GameplayState.PublicationTickSlot,unchecked((uint)Environment.TickCount));
        Set(frame,GameplayState.KnownSlot,1); Set(frame,GameplayState.RoleSlot,(int)PlayerRole.Sora);
        Set(frame,GameplayState.BlockersSlot,0); Set(frame,GameplayState.ControllableSlot,1);
        Set(frame,66,world); Set(frame,67,room); Set(frame,307,0);
        foreach (int slot in ChestSlots) Set(frame,slot,0);
        for (int slot=308;slot<320;slot++) Set(frame,slot,0);
        return frame;
    }

    private static MaterialField Read(TrainerSnapshot frame) => MaterialField.FromSnapshot(frame,unchecked((uint)Environment.TickCount));

    private static IEnumerable<T> Descendants<T>(DependencyObject root) where T: DependencyObject
    {
        for(int i=0;i<VisualTreeHelper.GetChildrenCount(root);i++)
        {
            var child=VisualTreeHelper.GetChild(root,i);
            if(child is T value) yield return value;
            foreach(var value2 in Descendants<T>(child)) yield return value2;
        }
    }

    private static void Layout(FrameworkElement element)
    {
        element.Measure(new Size(580,double.PositiveInfinity));
        element.Arrange(new Rect(0,0,580,element.DesiredSize.Height));
        element.UpdateLayout();
        element.Dispatcher.Invoke(()=>{},DispatcherPriority.DataBind);
    }

    private static void Capture(FrameworkElement element,string file)
    {
        var bitmap=new RenderTargetBitmap(580,Math.Min(1250,(int)Math.Ceiling(element.ActualHeight)),96,96,PixelFormats.Pbgra32);
        bitmap.Render(element);
        var encoder=new PngBitmapEncoder();encoder.Frames.Add(BitmapFrame.Create(bitmap));
        using var stream=File.Create(file);encoder.Save(stream);
    }

    public static object Run(string output)
    {
        checks=0;
        Directory.CreateDirectory(output);
        var dark=MaterialSources.Materials.Single(i=>i.Id==280);
        var bright=MaterialSources.Materials.Single(i=>i.Id==349);
        var offline=MaterialSources.Describe(dark,true,MaterialField.Offline,false);
        Check(offline.Any(x=>x.Kind=="Gegner" && x.Name.Contains("Klappersoldat") && x.Name.Contains("8 %")) &&
              offline.Any(x=>x.Name.Contains("Schattenlurch") && x.Name.Contains("4 %")) &&
              MaterialSources.Describe(bright,false,MaterialField.Offline,false).Any(x=>x.Name.Contains("Soldier") && x.Name.Contains("4%")),
              "original independent English/German ordinary drop slots");
        var local=MaterialSources.Describe(dark,false,Read(Frame(7,7)),false);
        Check(local.Single(x=>x.Kind=="Enemy" && x.Name.StartsWith("Soldier")).Detail.StartsWith("Agrabah — The Cave of Wonders: Entrance"),
            "current world and room lead even if their key sorts later");
        Check(MaterialSources.Describe(dark,false,Read(Frame()),false).First(x=>x.Kind=="Chest").Name.EndsWith("Bamboo Grove"),
            "current-room bamboo grove chest is first");

        var frame=Frame();
        foreach(bool allOpen in new[]{ false,true })
        {
            foreach(int slot in ChestSlots) Set(frame,slot,allOpen?FullWord:0);
            Set(frame,GameplayState.PublicationTickSlot,unchecked((uint)Environment.TickCount));
            var field=Read(frame);
            var chests=MaterialSources.Materials.SelectMany(m=>MaterialSources.Describe(m,false,field,false)).Where(row=>row.Kind=="Chest").ToList();
            var hidden=MaterialSources.Materials.SelectMany(m=>MaterialSources.Describe(m,false,field,true)).Count(row=>row.Kind=="Chest");
            Check(chests.Count==160 && chests.All(c=>c.Detail.StartsWith(allOpen?"Opened ·":"Unopened ·")) && hidden==(allOpen?0:160),
                "all original chest sources are accounted for in the visible and filtered views");
        }
        foreach(var entry in MaterialSources.Chests.Select((chest,pos)=>(chest,pos)))
        {
            frame=Frame();Set(frame,ChestSlots[entry.pos/40],1UL<<(entry.pos%40));
            var item=MaterialSources.Materials.Single(i=>i.Id==entry.chest.Item);
            var opened=MaterialSources.Describe(item,false,Read(frame),false).Where(r=>r.Kind=="Chest" && r.Detail.StartsWith("Opened ·")).ToArray();
            Check(opened.Length==1 && opened[0].Detail.EndsWith("#"+entry.chest.Id), "packing maps exactly the selected physical chest");
        }
        frame=Frame();Set(frame,308+dark.StockIndex/5,72UL<<(10*(dark.StockIndex%5)));
        Check(Read(frame).Stock(dark)==72,"real selected Mogry shelf entry");
        foreach(double malformed in new[]{1000.0,1023.0,double.NaN,-1.0,0.5,(double)(1UL<<50)})
        {
            frame=Frame(); Set(frame,319,malformed);
            var invalid=Read(frame);
            Check(!invalid.HasWarehouse && invalid.Stock(dark)==null && invalid.Chests!=null &&
                MaterialSources.LocalHunts(invalid).Count==0,"invalid last shelf never recommends materials based on partial stock");
        }
        frame=Frame();frame.Valid[319/64]&=~(1UL<<(319%64));
        Check(!Read(frame).HasWarehouse,"missing shelf invalidates the complete warehouse");
        frame=Frame();Set(frame,ChestSlots[3],FullWord+1);
        Check(Read(frame).Chests==null && Read(frame).HasWarehouse,"overwide fourth chest word disables only original chest status");
        frame=Frame();frame.Supported[ChestSlots[1]/64]&=~(1UL<<(ChestSlots[1]%64));
        Check(Read(frame).Chests==null,"present unsupported chest slot is rejected");

        using var stream=typeof(FeatureVm).Assembly.GetManifestResourceStream("KH2Trainer.Data.features.json")!;
        var catalog=FeatureCatalog.Load(stream);
        var feature=new FeatureVm(catalog.Single(c=>c.Id=="materials.sources"),new Host(),new Dictionary<string,IReadOnlyList<FeatureChoice>>());
        var vm=feature.MaterialGuide ?? throw new InvalidDataException("material source feature");
        vm.ShowFor(dark.Id,0);
        var view=new MaterialSourcesView { DataContext=vm,Width=580 };
        Layout(view);
        var combos=Descendants<ComboBox>(view).ToDictionary(AutomationProperties.GetName);
        var input=Descendants<TextBox>(view).Single(t=>AutomationProperties.GetName(t)=="Search materials");
        var checkboxes=Descendants<CheckBox>(view).ToDictionary(AutomationProperties.GetName);
        var hide=checkboxes["Hide opened chests"];
        var worldOnly=checkboxes["Current world only"];
        var kinds=combos["Source type"];
        var gear=MaterialSources.SearchItems.First(c=>c.StockIndex<0);
        Check(combos["Select material"].Items.Count==MaterialSources.SearchItems.Count && !hide.IsEnabled && !worldOnly.IsEnabled &&
            vm.Rows.Any(x=>x.Detail.Contains("Originalinhalt")),"all materials browseable in standalone preview");
        vm.ShowFor(gear.Id,1); Layout(view);
        Check(vm.Selected?.Name==gear.En && vm.Rows.Any(r=>r.Kind=="Enemy") && vm.Summary=="Sources in the original game","gear with an enemy drop remains searchable without a workshop stock index");
        vm.ShowFor(dark.Id,0);
        feature.Update(Frame());Layout(view);
        Check(feature.IsAvailable && hide.IsEnabled && vm.Summary!.Contains("Mogry-Lager"),"fresh Sora view available");
        var partyFrame=Frame();
        Set(partyFrame,PartyDropOdds.EnabledSlot,1); Set(partyFrame,PartyDropOdds.FactorSlot,1.5);
        feature.Update(partyFrame); Layout(view);
        bool Visible(string txt) => Descendants<TextBlock>(view).Any(x=>x.Text.Contains(txt));
        Check(Visible("Basischance 8 % · Mit Gruppe 12 %"),"party and base roll are both rendered");
        Set(partyFrame,PartyDropOdds.FactorSlot,3); feature.Update(partyFrame); Layout(view);
        Check(Visible("Basischance 8 % · Mit Gruppe 24 %") && !Visible("Basischance 8 % · Mit Gruppe 12 %"),"factor changes refresh the existing selection");
        Set(partyFrame,PartyDropOdds.EnabledSlot,0); feature.Update(partyFrame); Layout(view);
        Check(Visible("Itemwürfe derzeit aus") && !Visible("Mit Gruppe"),"suppressed drops replace previously advertised odds");
        Set(partyFrame,PartyDropOdds.EnabledSlot,1);
        foreach (double invalid in new[]{double.NaN,double.PositiveInfinity,1.1})
        {
            Set(partyFrame,PartyDropOdds.FactorSlot,invalid); feature.Update(partyFrame); Layout(view);
            Check(!Visible("Mit Gruppe") && Visible("Basischance 8 %"),"invalid or non-Float32 factors preserve the base text");
        }
        var boosted=new PartyDropOdds(true,2.5f);
        Check(boosted.Describe("base",[60,5],false)=="base · With party 100% + 12.5%","distinct slots stay distinct when a threshold saturates");
        Check(new PartyDropOdds(true,-1).Describe("Basis",[8],true)=="Basis · Mit Gruppe 0 %","negative factors never win a roll");
        Set(partyFrame,PartyDropOdds.FactorSlot,1.5);
        Set(partyFrame,GameplayState.PublicationTickSlot,unchecked((uint)Environment.TickCount-5000));
        feature.Update(partyFrame); Layout(view);
        Check(!Visible("Mit Gruppe") && Visible("Basischance 8 %"),"expired snapshots clear party rates");
        feature.Update(Frame()); Layout(view);
        Check(worldOnly.IsEnabled && kinds.Items.Cast<ComboBoxItem>().Select(c=>(string)c.Content)
            .SequenceEqual(new[]{"Alle Quellen","Gegner","Truhen","Händler","Minispiele","Synthese"}),"German controls expose all six source filters");
        kinds.SelectedIndex=(int)MaterialSourceKind.Enemy;worldOnly.IsChecked=true;Layout(view);
        Check(vm.Rows.Count>0 && vm.Rows.All(r=>r.Kind=="Gegner" && r.Detail.StartsWith("Das Land der Drachen — ") &&
            !r.Detail.Contains("Agrabah") && !r.Detail.Contains(" · ")),"enemy listings contain only rooms in the current world");
        feature.Update(Frame(7,7));Layout(view);
        Check(vm.CurrentWorldOnly && vm.Rows.Single(r=>r.Name.StartsWith("Klappersoldat")).Detail.StartsWith("Agrabah — Die Wunderhöhle: Eingang"),
            "active world filter follows a world change and prefers the current room");
        kinds.SelectedIndex=(int)MaterialSourceKind.Chest;Layout(view);
        Check(vm.Rows.Count>0 && vm.Rows.All(r=>r.Kind=="Truhe" && r.Name.StartsWith("Agrabah · ")),"chest filter isolates the selected world");
        kinds.SelectedIndex=(int)MaterialSourceKind.Merchant;Layout(view);
        Check(vm.Rows.Count==1 && vm.Rows[0].Detail.Contains("Agrabah") && !vm.Rows[0].Detail.Contains("Twilight Town"),
            "local merchant displays the native local store and its actual places");
        feature.Update(Frame(9));Layout(view);
        Check(vm.Rows.Count==0 && vm.EmptyMessage!=null,"world without a documented local shop does not borrow a shop elsewhere");
        vm.ShowFor(583,1); feature.Update(Frame(18));Layout(view);
        kinds.SelectedIndex=(int)MaterialSourceKind.Minigame;worldOnly.IsChecked=true;Layout(view);
        Check(vm.Rows.Count>0 && vm.Rows.All(r=>r.Kind=="Minigame" && r.Detail.StartsWith("The World That Never Was")),"Mushroom XIII material challenges filter by their journal world");
        vm.ShowFor(345,1);kinds.SelectedIndex=(int)MaterialSourceKind.Synthesis;Layout(view);
        Check(vm.Rows.Count>0 && vm.Rows.All(r=>r.Kind=="Synthesis"),"workshop recipes appear under the synthesis filter");
        worldOnly.IsChecked=true; Layout(view);
        Check(vm.Rows.Count==0 && vm.EmptyMessage!=null,"world-specific results omit recipes without a location");
        feature.Update(Frame(0));Layout(view);
        Check(!worldOnly.IsEnabled && !vm.CurrentWorldOnly && vm.Rows.Count>0,"invalid world clears the restriction and restores craft recipes");
        vm.ShowFor(dark.Id,0);feature.Update(Frame());Layout(view);
        input.SetCurrentValue(TextBox.TextProperty,"Dark Shard"); Layout(view);
        Check(vm.Choices.Count==1 && vm.Selected?.Name=="Finstersplitter","English search in German interface");
        combos["Language"].SelectedIndex=1;Layout(view);
        input.SetCurrentValue(TextBox.TextProperty,"Finstersplitter");Layout(view);
        Check(vm.Choices.Count==1 && vm.Selected?.Name=="Dark Shard","German search in English interface");
        input.SetCurrentValue(TextBox.TextProperty,"qxz-absent");Layout(view);
        Check(vm.Selected==null && vm.Rows.Count==0 && vm.Summary==null &&
              Descendants<TextBlock>(view).Any(t=>t.Text=="No matching item."),"empty query result clears old detail and renders message");
        combos["Language"].SelectedIndex=0;
        Check(vm.EmptyMessage=="Kein passender Gegenstand.","German empty hint");
        vm.ShowFor(dark.Id,0);Layout(view);
        frame=Frame();foreach(int slot in ChestSlots) Set(frame,slot,FullWord);
        feature.Update(frame);hide.IsChecked=true;Layout(view);
        Check(vm.HideOpened && !vm.Rows.Any(r=>r.Kind=="Truhe"),"actual checkbox filters all opened chests");
        Set(frame,GameplayState.PublicationTickSlot,unchecked((uint)Environment.TickCount-60000));feature.Update(frame);Layout(view);
        Check(!feature.IsAvailable && !vm.HideOpened && !hide.IsEnabled && vm.Rows.Any(r=>r.Detail.StartsWith("Originalinhalt")) &&
            vm.Summary=="Fundorte im Originalspiel","stale publication clears live quantities, status and stale filter");
        feature.Update(TrainerSnapshot.Disconnected);Layout(view);
        Check(vm.Rows.Any(r=>r.Name.Contains("Klappersoldat")) && !vm.HasChestStatus,"disconnected preview retains original sources");
        vm.ShowFor(bright.Id,0);feature.Update(Frame(7,7));worldOnly.IsChecked=true;Layout(view);
        Capture(view,Path.Combine(output,"sources-de.png"));

        var planner=new SynthesisPlannerVm{Language=1};
        var plannerView=new SynthesisPlannerView {DataContext=planner,Width=580};
        Layout(plannerView);
        var ingredient=planner.Rows.Last();
        var button=Descendants<Button>(plannerView).Single(b=>AutomationProperties.GetName(b)==ingredient.Material && Equals(b.Content,"Sources"));
        button.RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
        Layout(plannerView);
        var linked=Descendants<MaterialSourcesView>(plannerView).Single();
        Check(planner.SourcesExpanded && planner.IngredientSources?.Selected?.Material.Id==ingredient.ItemId &&
            ReferenceEquals(linked.DataContext,planner.IngredientSources) && planner.IngredientSources.Language==1,
            "actual recipe ingredient button opens only its material in the embedded English guide");
        var second=planner.Rows.First();
        planner.IngredientSources!.SourceType=(int)MaterialSourceKind.Minigame;
        var secondButton=Descendants<Button>(plannerView).Single(b=>AutomationProperties.GetName(b)==second.Material && Equals(b.Content,"Sources"));
        secondButton.RaiseEvent(new RoutedEventArgs(Button.ClickEvent));Layout(plannerView);
        Check(planner.IngredientSources.Selected?.Material.Id==second.ItemId && planner.IngredientSources.SourceType==(int)MaterialSourceKind.All,
            "clicking a different recipe ingredient clears filters from its predecessor");
        return new {checks};
    }
}

