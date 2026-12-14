using KH2Trainer;
using KH2Trainer.Core;
using System.IO;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Automation;
using System.Windows.Media;
using System.Windows.Media.Imaging;

internal static class AbilityUiChecks
{
    private sealed class Host : IFeatureHost
    {
        public bool Busy => false;
        public bool ShowDescriptions => true;
        public bool IsFavorite(string id) => false;
        public void ToggleFavorite(FeatureVm feature) { }
        public List<(int Command, double[] Args)> Calls { get; } = [];
        public Task Execute(int command, IReadOnlyList<double> args, string label)
        {
            Calls.Add((command, args.ToArray()));
            return Task.CompletedTask;
        }
    }

    private static TrainerSnapshot Frame(uint ticket=100, bool full=false, bool form=false)
    {
        var s = new TrainerSnapshot { Connected=true, Status=1, SceneReady=true, ProtocolVersion=BridgeProtocol.Version };
        void Put(int slot, ulong n)
        {
            s.Values[slot]=n;
            s.Valid[slot/64]|=1UL<<(slot%64);
            s.Supported[slot/64]|=1UL<<(slot%64);
        }
        Put(463,unchecked((uint)Environment.TickCount)); Put(456,1); Put(457,1); Put(458,0); Put(459,1);
        Put(40,1);Put(47,0);Put(81,0);
        Put(579,21UL|(14UL<<16)|(7UL<<32)|((form?1UL:0UL)<<41)|(2UL<<45));
        for (int i=0;i<16;++i)
        {
            ulong word=0;
            for (int j=0;j<5;++j)
            {
                int index=5*i+j;
                int id=index switch { 0 or 4 or 79=>407, 3=>94, 10=>412, _=>full ? 94 : 0 };
                if(id!=0)word|=((ulong)(uint)AbilityCatalog.ById(id).Code | (index is 0 or 3 ? 256UL : 0UL))<<(j*9);
            }
            Put(580+i,word);
        }
        if(!form && ticket!=0)Put(596,ticket);
        return s;
    }

    private static IEnumerable<T> Children<T>(DependencyObject root) where T : DependencyObject
    {
        for (int i=0; i<VisualTreeHelper.GetChildrenCount(root); i++)
        {
            var child=VisualTreeHelper.GetChild(root,i);
            if(child is T t)yield return t;
            foreach(var next in Children<T>(child))yield return next;
        }
    }

    internal static object Run(string output)
    {
        int checks=0;
        void Check(bool ok,string label)
        {
            checks++;
            if (!ok) throw new InvalidDataException("Ability UI: "+label);
        }
        var host=new Host();
        using var stream=typeof(FeatureVm).Assembly.GetManifestResourceStream("KH2Trainer.Data.features.json")!;
        var catalog=FeatureCatalog.Load(stream);
        FeatureVm Row(string id) => new(catalog.Single(f=>f.Id==id),host,new Dictionary<string,IReadOnlyList<FeatureChoice>>());
        var planner=Row(AbilityLoadout.Feature);
        var action=Row(AbilityLoadout.Action);
        var vm=planner.AbilityPlanner!;
        vm.Language=0;
        var panel=new StackPanel { Width=585, Background=(Brush)Application.Current.FindResource("CardBrush") };
        void Add(FeatureVm value,string template) => panel.Children.Add(new ContentControl
        {
            Content=value, ContentTemplate=(DataTemplate)Application.Current.FindResource(template),
            HorizontalContentAlignment=HorizontalAlignment.Stretch, Foreground=(Brush)Application.Current.FindResource("TextBrush")
        });
        Add(planner,"FeatureReadoutTemplate");Add(action,"FeatureControlTemplate");
        void Layout()
        {
            panel.Measure(new Size(panel.Width,double.PositiveInfinity));
            panel.Arrange(new Rect(0,0,panel.Width,panel.DesiredSize.Height));
            panel.UpdateLayout();
            panel.Dispatcher.Invoke(()=>{},System.Windows.Threading.DispatcherPriority.DataBind);
        }
        void Publish(TrainerSnapshot frame)
        {
            planner.Update(frame);action.Update(frame); Layout();
        }
        void Capture(string name)
        {
            Directory.CreateDirectory(output);
            var view=new RenderTargetBitmap(585,(int)Math.Ceiling(panel.ActualHeight),96,96,PixelFormats.Pbgra32);
            view.Render(panel);
            var encoder=new PngBitmapEncoder();
            encoder.Frames.Add(BitmapFrame.Create(view));
            using var file=File.Create(Path.Combine(output,name));
            encoder.Save(file);
        }
        Publish(TrainerSnapshot.Disconnected);
        ComboBox Pick(string name) => Children<ComboBox>(panel).Single(x=>AutomationProperties.GetName(x)==name);
        var search=Children<TextBox>(panel).Single(b=>AutomationProperties.GetName(b)=="Ability search");
        var copy=Pick("Support copy");
        var filter=Pick("Filter");
        var ability=Pick("Ability");
        var run=Children<Button>(panel).Single(b=>b.Content as string=="Enable");
        Check(ability.Items.Count==171 && !filter.IsEnabled && !run.IsEnabled,"offline catalog");
        search.Text="lucky lucky"; Layout();
        Check(vm.Choices.Any(e=>e.Ability.Id==407) && !vm.Choices.Any(e=>e.Ability.Id==94),"English search in German");
        search.Text="invalidterm";Layout();
        Check(vm.Selected==null && vm.Choices.Length==0 && vm.Detail.Contains("Keine"),"no results");
        search.Text=""; Publish(Frame());
        Check(filter.SelectedIndex==1 && vm.Choices.Length==5 && vm.Summary.Contains("7/21 AP") &&
            vm.Forecast.Contains("Combo-Boost") && vm.Warning=="","learned and expected next ability");
        Check(copy.Items.Count==3 && !run.IsEnabled && host.Calls.Count==0,"explicit selection only");
        filter.SelectedIndex=3;Layout();
        Check(ability.Items.Count==3 && vm.Detail.Contains("9 AP"),"account for enabled cost");
        Check(ability.SelectedIndex==0 && (string?)ability.SelectedItem==vm.Selected?.Label && ability.Text.Contains("Glücks-Boost"),$"selected copy is visible after filter change {ability.SelectedIndex}, {ability.SelectedItem}, {vm.ChoiceIndex}, {ability.Text}, {vm.Selected?.Label}");
        ability.SelectedIndex=1;Layout();
        Check(vm.Selected?.Index==10 && vm.Detail.Contains("11 AP"),"selection and AP preview change together");
        ability.SelectedIndex=0;Layout();
        copy.SelectedIndex=2;Layout();
        Check(run.IsEnabled && action.SupportPicker!.Selected?.Offer.Index==79,"choose second duplicate");
        Publish(Frame());
        Check(copy.SelectedIndex==2 && run.IsEnabled,"same ticket keeps selection");
        Capture("abilities-de.png");
        Publish(Frame(101));
        Check(!run.IsEnabled && copy.SelectedIndex==-1 && host.Calls.Count==0,"replacement ticket clears selection");
        copy.SelectedIndex=2;Layout();
        run.Command.Execute(null);Layout();
        Check(host.Calls.Count==1 && host.Calls[0].Command==1596 && host.Calls[0].Args.SequenceEqual(new double[]{101,79,407}),"exact argument binding");
        Publish(Frame(101));
        Check(!run.IsEnabled && copy.Items.Count==0 && host.Calls.Count==1,"consumed offer cannot replay");
        Publish(Frame(form:true));
        Check(!run.IsEnabled && vm.Breakdown.Contains("1 durch Form") && vm.Summary.Contains("7/21 AP"),"Drive inherited budget");
        Publish(Frame(102,full:true));
        Check(vm.Warning.Contains("Combo-Boost") && vm.Summary.Contains("80/80 voll"),"full list warning");
        Check(ability.SelectedIndex>=0 && (string?)ability.SelectedItem==vm.Selected?.Label,"selected copy survives refresh");
        Capture("abilities-full-de.png");
        Pick("Language").SelectedIndex=1;Layout();
        Check(vm.Warning.Contains("Combo Boost") && vm.Summary.Contains("80/80 full") && filter.SelectedIndex==3,"English keeps filter");
        copy.SelectedIndex=1;Layout();
        Publish(TrainerSnapshot.Disconnected);
        Check(vm.Warning=="" && vm.Forecast=="" && vm.Choices.Length==171 && !run.IsEnabled && copy.Items.Count==0,"loss of scene");
        return new {checks};
    }
}
