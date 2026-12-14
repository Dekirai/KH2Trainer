using System.IO;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using KH2Trainer;
using KH2Trainer.Core;

internal static class PartyLevelUiChecks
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

    private static TrainerSnapshot Frame(int exp=618,int group=0xf321,int flag=0)
    {
        var s=new TrainerSnapshot { Connected=true,Status=1,SceneReady=true,ProtocolVersion=BridgeProtocol.Version };
        void Put(int slot,ulong n)
        {
            s.Values[slot]=n;
            s.Valid[slot/64]|=1UL<<(slot%64);
            s.Supported[slot/64]|=1UL<<(slot%64);
        }
        Put(463,unchecked((uint)Environment.TickCount));Put(456,1);Put(457,1);Put(458,0);Put(459,1);
        Put(66,8);Put(81,(uint)exp);
        ulong low=0,high=(1UL<<42)|(1UL<<46);
        for(int i=0;i<13;i++)
        {
            int rank=1;
            while(rank<99 && exp>=PartyLevels.Total(i+1,rank+1)) rank++;
            ulong slot=(ulong)(uint)rank<<(7*(i%7));
            if(i<7)low|=slot;
            else high|=slot;
        }
        Put(363,low);Put(364,high);Put(365,(uint)(group|(8<<18)|flag));
        Put(294,1);
        Put(173,302UL|(50UL<<16)|(150UL<<23)|(2UL<<33)|(1UL<<41)|(1UL<<42));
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
        var feature = new FeatureVm(FeatureCatalog.Load(stream).Single(f => f.Id == "party.next_levels"),
            new Host(), new Dictionary<string, IReadOnlyList<FeatureChoice>>());
        var vm = feature.PartyPlanner!;
        vm.Language=0;
        Check(!vm.Live && vm.Rows.Count==0 && vm.Characters.Count==15 && vm.Ranks.Count==98,"offline party tables");
        var view = new PartyLevelView { DataContext = vm, Width = 580 };
        void Layout()
        {
            view.Measure(new Size(580, double.PositiveInfinity));
            view.Arrange(new Rect(0, 0, 580, view.DesiredSize.Height));
            view.UpdateLayout();
            view.Dispatcher.Invoke(() => {}, System.Windows.Threading.DispatcherPriority.DataBind);
        }
        Layout();
        var combos = Children<ComboBox>(view).ToDictionary(AutomationProperties.GetName);
        var who=combos["Character"];
        var rank=combos["Target level"];
        var language=combos["Language"];
        var veteran=Children<CheckBox>(view).Single(t=>AutomationProperties.GetName(t)=="Critical preview");
        foreach(bool de in new[]{false,true})
        {
            language.SelectedIndex=de ? 0 : 1;
            foreach(int id in Enumerable.Range(1,15))
            {
                who.SelectedValue=id;
                foreach(int n in new[]{2,3,7,50,99})
                {
                    rank.SelectedItem=n;
                    Layout();
                    Check(vm.Who==id && vm.Rank==n && vm.Preview.Contains(LevelRoutes.Number(PartyLevels.Total(id,n),de)) &&
                         vm.Preview.Contains(PartyLevels.Gain(id,n,false).Label(de)), $"bound member {id}, level {n}");
                }
            }
        }
        who.SelectedValue=14;rank.SelectedItem=3;veteran.IsChecked=true;Layout();
        Check(vm.Who==14 && vm.Values.Contains("AP 3") && vm.Preview.Contains("AP +3"), "Roxas Critical preview");
        who.SelectedValue=1;rank.SelectedItem=7;
        feature.Update(Frame());Layout();
        Check(feature.IsAvailable && vm.Live && vm.Summary.Contains("618 EXP") && vm.Summary.Contains("Veteran") &&
            vm.Rows.Count==4 && vm.Rows[0].Name=="Sora" && vm.Rows[0].First && vm.Rows[0].Left=="2 EXP","Sora next at 620");
        Check(vm.Rows[0].Gain.Contains("Combo-Boost") && vm.Rows.Any(x=>x.Name=="Ping") && vm.Values.Contains("Noch 2 EXP"),
              "skill, alias and cumulative goal");
        Check(vm.Target.Contains("Schattenlurch") && vm.Target.Contains("1 Sieg bis"), "integrated enemy forecast");
        Check(Children<TextBlock>(view).Any(t=>t.Text=="Ping" && t.ActualWidth>0),"saved members visible");
        Directory.CreateDirectory(output);
        var preview = new RenderTargetBitmap(580, (int)Math.Ceiling(view.ActualHeight), 96, 96, PixelFormats.Pbgra32);
        preview.Render(view);
        var encoder = new PngBitmapEncoder();
        encoder.Frames.Add(BitmapFrame.Create(preview));
        using (var file = File.Create(Path.Combine(output, "party-de.png"))) encoder.Save(file);
        feature.Update(Frame(0));Layout();
        Check(vm.Rows.All(r=>r.First) && vm.Rows.All(r=>r.Left=="40 EXP"),"all four tied at start");
        feature.Update(Frame(100_000));Layout();
        Check(vm.Rows[0].Name=="Donald" && vm.Rows[0].Left=="1.780 EXP" && vm.Target.Contains("2–4"),"Donald nearest and optional boost range");
        feature.Update(Frame(flag:1<<17));Layout();
        Check(vm.Note.Contains("Keine Erfahrung") && vm.Target=="","EXP disabled");
        feature.Update(Frame(2_900_000));Layout();
        Check(vm.Rows.All(row=>row.Left=="MAX") && vm.Note.Contains("99"),"all at cap");
        language.SelectedIndex=1;Layout();
        Check(vm.Language==1 && vm.Who==1 && vm.Rank==7 && vm.Critical && vm.Summary.Contains("Saved world party") &&
             vm.Note.Contains("level 99") && vm.Values.Contains("Level reached"), "language change preserves preview");
        feature.Update(TrainerSnapshot.Disconnected);Layout();
        Check(!feature.IsAvailable && !vm.Live && vm.Rows.Count==0 && vm.Note=="" && vm.Target=="" &&
            vm.Values.StartsWith("Base at Lv. 7") && !vm.Values.Contains("Level reached"),"clear world state and retain offline preview");
        return new { checks };
    }
}
