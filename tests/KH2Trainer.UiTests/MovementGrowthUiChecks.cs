using KH2Trainer;
using KH2Trainer.Core;
using System.IO;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Automation;
using System.Windows.Media;
using System.Windows.Media.Imaging;

internal static class MovementGrowthUiChecks
{
    private sealed class Host : IFeatureHost
    {
        public bool Busy => false;
        public bool ShowDescriptions => true;
        public bool IsFavorite(string id) => false;
        public void ToggleFavorite(FeatureVm feature) { }
        public Task Execute(int command, IReadOnlyList<double> args, string name)
            => throw new InvalidOperationException("Movement preview must not issue a game command.");
    }

    private static TrainerSnapshot Frame(bool special=false, bool blocked=false, bool roxas=false, bool stale=false)
    {
        var s = new TrainerSnapshot { Connected=true, Status=1, SceneReady=true, ProtocolVersion=BridgeProtocol.Version };
        void Put(int slot, ulong n)
        {
            s.Values[slot]=n;
            s.Valid[slot/64]|=1UL<<(slot%64);
            s.Supported[slot/64]|=1UL<<(slot%64);
        }
        Put(463,unchecked((uint)Environment.TickCount-(stale ? 1100u : 0u)));
        Put(456,1); Put(457,roxas?2UL:1UL); Put(458,0); Put(459,1);
        ulong flags=1UL<<24;
        if(!blocked) flags|=3UL<<22;
        else flags|=1UL<<25;
        if(special)flags|=1UL<<15;
        if(roxas)flags|=1UL<<21;
        Put(597,flags|1UL|(3UL<<3)|(2UL<<6)|(4UL<<9));
        Put(598,160);Put(599,blocked?160UL:special?585UL:235UL);
        if(!roxas)
        {
            Put(22,0);
            ulong header=(511UL|(6UL<<9)|4096UL)<<39;
            Put(171,header|1UL|((1UL|(15UL<<3))<<13)|(1UL<<26));
            Put(172,header|1UL|(1UL<<13)|(1UL<<26));
        }
        return s;
    }

    private static IEnumerable<T> Children<T>(DependencyObject root) where T : DependencyObject
    {
        for(int i=0;i<VisualTreeHelper.GetChildrenCount(root);i++)
        {
            var child=VisualTreeHelper.GetChild(root,i);
            if(child is T t)yield return t;
            foreach(var next in Children<T>(child)) yield return next;
        }
    }

    internal static object Run(string output)
    {
        int checks=0;
        void Check(bool ok,string label)
        {
            checks++;
            if (!ok) throw new InvalidDataException("Movement UI: "+label);
        }
        using var stream=typeof(FeatureVm).Assembly.GetManifestResourceStream("KH2Trainer.Data.features.json")!;
        var feature=new FeatureVm(FeatureCatalog.Load(stream).Single(f=>f.Id==MovementGrowth.Feature),
            new Host(),new Dictionary<string,IReadOnlyList<FeatureChoice>>());
        var vm=feature.Movement!;
        vm.Language=0;
        var panel=new ContentControl { Width=585, Content=feature, HorizontalContentAlignment=HorizontalAlignment.Stretch,
            Background=(Brush)Application.Current.FindResource("CardBrush"), Foreground=(Brush)Application.Current.FindResource("TextBrush"),
            ContentTemplate=(DataTemplate)Application.Current.FindResource("FeatureReadoutTemplate") };
        void Layout()
        {
            panel.Measure(new Size(panel.Width,double.PositiveInfinity));
            panel.Arrange(new Rect(0,0,panel.Width,panel.DesiredSize.Height));
            panel.UpdateLayout();
            panel.Dispatcher.Invoke(()=>{},System.Windows.Threading.DispatcherPriority.DataBind);
        }
        void Publish(TrainerSnapshot frame) { feature.Update(frame); Layout(); }
        void Capture(string name)
        {
            Directory.CreateDirectory(output);
            var view=new RenderTargetBitmap((int)panel.Width,(int)Math.Ceiling(panel.ActualHeight),96,96,PixelFormats.Pbgra32);
            var scene=new DrawingVisual();
            using(var paint=scene.RenderOpen())
            {
                var rect=new Rect(0,0,panel.ActualWidth,panel.ActualHeight);
                paint.DrawRectangle(panel.Background,null,rect);
                paint.DrawRectangle(new VisualBrush(panel),null,rect);
            }
            view.Render(scene);
            var encoder=new PngBitmapEncoder();
            encoder.Frames.Add(BitmapFrame.Create(view));
            using var file=File.Create(Path.Combine(output,name));
            encoder.Save(file);
        }
        Publish(TrainerSnapshot.Disconnected);
        T Find<T>(string name) where T:DependencyObject => Children<T>(panel).Single(x=>AutomationProperties.GetName(x)==name);
        var move=Find<ComboBox>("Movement reference");
        var language=Find<ComboBox>("Language");
        var height=Find<Slider>("Preview height");
        var speed=Find<Slider>("Preview speed");
        Check(!vm.Live && vm.Rows.Count==0 && move.Items.Count==5 && move.Text=="Sportsfreund" &&
              vm.Examples.Count==5 && vm.Examples[4].First=="585","offline table and initial selection");
        Publish(Frame());
        Check(vm.Live && vm.Rows.Count==5 && vm.Rows[3].Effective=="MAX" && vm.Rows[4].Effective=="Aus" &&
              vm.Summary.Contains("235") && vm.Summary.Contains("160") && vm.Detail.Contains("Mondsprung"),"normal jump and active ranks");
        Check(vm.Next.Contains("225 EXP") && vm.Next.Contains("Sportsfreund LV. 1") && vm.Examples[0].Highlight,"cumulative route");
        Capture("movement-de.png");
        move.SelectedIndex=1;Layout();
        Check(vm.Examples[0].Second=="0" && vm.Examples[4].Second=="40" && vm.Next.Contains("Weisen-Form"),"Quick Run timer");
        move.SelectedIndex=2;Layout();
        Check(vm.Examples[4].First=="1700" && vm.Next.Contains("Meister-Form"),"Aerial Dodge maps to Master");
        move.SelectedIndex=4;Layout();
        Check(vm.Examples[3].First=="32" && vm.Next.Contains("Limit-Form") && vm.Rows[4].Highlight,"Dodge Roll maps to Limit");
        move.SelectedIndex=3;Layout();
        Check(vm.IsGlide && vm.Next.Contains("Über-Form") && vm.Examples[3].Highlight,"Glide maps to Final");
        height.Value=60;speed.Value=20;Layout();
        Check(vm.Height==60 && vm.Speed==20 && vm.Examples[0].First.StartsWith("Nein") &&
              vm.Examples[4].First.StartsWith("Ja") && vm.Examples[4].Third=="0","strict glide boundary");
        height.Value=100;speed.Value=12;Layout();
        Check(vm.Examples[0].Second=="12,36" && vm.Examples[0].Third=="1,5","German numeric format");
        language.SelectedIndex=1;Layout();
        Check(move.SelectedIndex==3 && move.Text=="Glide" && vm.Examples[0].Second=="12.36" &&
              vm.Examples[0].Third=="1.5" && vm.Next.Contains("Final Form"),$"preserve preview in English {move.SelectedIndex} / {move.Text} / {vm.Examples[0].Second} / {vm.Next}");
        Publish(Frame(special:true));
        Check(vm.Override.Contains("Room") && vm.Rows.All(r=>r.Effective.Contains("5")) &&
              vm.Rows[4].Stored=="Off" && vm.Summary.Contains("585") && vm.Examples[4].Highlight,"override preserves stored ranks");
        Capture("glide-en.png");
        Publish(Frame(blocked:true));
        Check(vm.Override=="" && vm.Summary.Contains("Base jump 160") && vm.Detail.Contains("despite"),"blocked High Jump");
        Publish(Frame(roxas:true));
        Check(vm.Summary.Contains("Roxas") && !vm.Next.Contains("EXP") && vm.Rows.Count==5,"no Sora goal retained for Roxas");
        panel.Width=360;Layout();
        Check(move.ActualWidth<=360 && panel.ActualWidth==360 && vm.Height==100 && vm.Speed==12,"narrow layout and persistent preview");
        Publish(Frame(stale:true));
        Check(!vm.Live && vm.Rows.Count==0 && vm.Examples.All(e=>!e.Highlight) && vm.Detail=="" && vm.Override=="","expiry clears live state");
        Publish(TrainerSnapshot.Disconnected);
        Check(vm.Examples.Count==5 && !feature.ApplyCommand.CanExecute(null) && !feature.IsEditable &&
              move.Text=="Glide" && feature.LiveValue=="—","no action on disconnect");
        return new {checks};
    }
}
