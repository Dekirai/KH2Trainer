using KH2Trainer;
using KH2Trainer.Core;
using System.IO;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Documents;
using System.Windows.Automation;
using System.Windows.Media;
using System.Windows.Media.Imaging;

internal static class MagicUiChecks
{
    private sealed class Host : IFeatureHost
    {
        public bool Busy => false;
        public bool ShowDescriptions => true;
        public bool IsFavorite(string id) => false;
        public void ToggleFavorite(FeatureVm feature) { }
        public List<(int Id,double[] Args)> Calls {get;} = [];
        public Task Execute(int command, IReadOnlyList<double> args, string name)
        {
            Calls.Add((command,args.ToArray()));
            return Task.CompletedTask;
        }
    }

    private static TrainerSnapshot Frame(int mp=12, int remaining=-1, bool stale=false, bool roxas=false, int form=0, int flags=2, long ticket=42, int learned=4095)
    {
        var s=new TrainerSnapshot { Connected=true, Status=1, SceneReady=true, ProtocolVersion=BridgeProtocol.Version };
        void Put(int slot, long n)
        {
            s.Values[slot]=n;
            s.Valid[slot/64]|=1UL<<(slot%64);
            s.Supported[slot/64]|=1UL<<(slot%64);
        }
        Put(463,unchecked((uint)Environment.TickCount-(stale?1100u:0)));
        Put(456,1); Put(457,roxas?2:1); Put(458,0); Put(459,1);
        Put(2,mp); Put(3,100); Put(19,0); Put(23,Math.Max(0,remaining)); Put(501,0);
        Put(662,(uint)learned|((long)flags<<12)|((long)mp<<18)|(100L<<26)|(remaining>=0?1L<<34:0)|
            ((long)form<<35)|(roxas?1L<<39:0));
        Put(663,remaining>=0?3600:0); Put(665,Math.Max(0,remaining));
        Put(664,ticket); Put(666,ticket+10);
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
            if (!ok) throw new InvalidDataException("Magic UI: "+label);
        }
        using var stream=typeof(FeatureVm).Assembly.GetManifestResourceStream("KH2Trainer.Data.features.json")!;
        var catalog=FeatureCatalog.Load(stream);
        var host=new Host();
        var group = new MagicPlannerVm();
        FeatureVm Row(string id)=>new(catalog.Single(f=>f.Id==id),host,new Dictionary<string,IReadOnlyList<FeatureChoice>>(),group);
        var feature=Row(MagicPlanner.Feature);
        var rules=Row(MagicPlanner.Rule);
        var pulse=Row(MagicPlanner.Pulse);
        var vm=feature.Magic!;
        vm.Language=0;
        var panel=new StackPanel { Width=610,
            Background=(Brush)Application.Current.FindResource("CardBrush") };
        panel.SetValue(TextElement.ForegroundProperty,Application.Current.FindResource("TextBrush"));
        foreach(var row in new[]{rules,pulse,feature})
            panel.Children.Add(new ContentControl{ Content=row,HorizontalContentAlignment=HorizontalAlignment.Stretch,
                ContentTemplate=(DataTemplate)Application.Current.FindResource(row==feature?"FeatureReadoutTemplate":"FeatureControlTemplate") });
        void Layout()
        {
            panel.Measure(new Size(panel.Width,double.PositiveInfinity));
            panel.Arrange(new Rect(0,0,panel.Width,panel.DesiredSize.Height));
            panel.UpdateLayout();
            panel.Dispatcher.Invoke(()=>{},System.Windows.Threading.DispatcherPriority.DataBind);
        }
        void Publish(TrainerSnapshot frame) { feature.Update(frame); rules.Update(frame); pulse.Update(frame); Layout(); }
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
        var language=Find<ComboBox>("Spell language");
        var simulate=Find<CheckBox>("Simulate MP");
        var slider=Find<Slider>("MP budget");
        var actions=Children<ComboBox>(panel).Where(x=>AutomationProperties.GetName(x)=="MP action").ToList();
        var ruleBox=actions[0]; var pulseBox=actions[1];
        Check(!vm.Live && vm.Rows.Count==6 && vm.Rows[0].Name=="Feuer · Feura · Feuga" && vm.Rows[3].Cost=="Alle MP","offline reference");
        Check(!ruleBox.IsEnabled && !pulseBox.IsEnabled && !feature.IsEditable,"offline read only");
        slider.Value=11; Layout();
        Check(vm.Rows[0].Result=="Rest aufbrauchen" && vm.Rows[5].Result=="1 MP übrig","MP shortfall and allowance");
        Publish(Frame());
        Check(vm.Live && vm.Rows[0].Name=="Feuga" && vm.Rows[0].Result=="0 MP übrig" && vm.Rows[1].Result=="Zu wenig MP","menu comparison and equality");
        Check(!vm.Preview && vm.Rows[3].Rule=="Immer" && rules.ChangesProgression && !pulse.ChangesProgression,"Cure and save notice");
        Check(ruleBox.Items.Count==5 && pulseBox.Items.Count==2 && !pulse.IsAvailable && !rules.IsAvailable,"choose before applying");
        Check(ruleBox.Items.Cast<MagicChoice>().All(o=>o.Index!=3),"Cure preference absent");
        ruleBox.SelectedIndex=1; pulseBox.SelectedIndex=1; Layout();
        Check(rules.IsAvailable && pulse.IsAvailable && rules.MagicPicker!.Selected?.Allow==true,"both pickers active");
        Check(rules.Name=="MP-Aufladung pro Zauber" && pulse.ApplyLabel=="Anwenden" && ruleBox.Text.Contains("Eisga"),"German controls");
        Capture("magic-de.png");
        simulate.IsChecked=true; slider.Value=30; Layout();
        Check(vm.Rows[4].Result=="0 MP übrig" && host.Calls.Count==0 && vm.Preview,"simulation has no side effect");
        language.SelectedIndex=1; Layout();
        Check(rules.Name=="MP Charge by spell" && pulse.ApplyLabel=="Apply" && ruleBox.Text.Contains("Blizzaga") &&
            pulseBox.Text.Contains("Half MP") && rules.IsAvailable && pulse.IsAvailable,"live picker language and selection");
        Check(vm.Rows[1].Name=="Blizzaga" && vm.Rows[3].Cost=="All MP" && vm.PreviewMp==30,"localized preview");
        Publish(Frame());
        Check(pulseBox.SelectedIndex==1 && ruleBox.SelectedIndex==1,"same tickets retain selections");
        Publish(Frame(ticket:52));
        Check(!rules.IsAvailable && !pulse.IsAvailable && ruleBox.SelectedIndex==-1 && pulseBox.SelectedIndex==-1,"changed ticket clears both");
        ruleBox.SelectedIndex=1; Layout(); rules.ApplyCommand.Execute(null); rules.ApplyCommand.Execute(null);
        Check(host.Calls.Count==1 && host.Calls[0].Id==1664 && host.Calls[0].Args.SequenceEqual(new double[]{52,1,1}),"rule submits exact learned family and desired permission once");
        Publish(Frame(ticket:52));
        Check(!ruleBox.IsEnabled && !rules.IsAvailable,"consumed rule remains invalid");
        pulseBox.SelectedIndex=1; Layout(); pulse.ApplyCommand.Execute(null);
        Check(host.Calls.Count==2 && host.Calls[1].Id==1666 && host.Calls[1].Args.SequenceEqual(new double[]{62,1}),"half pulse payload");
        simulate.IsChecked=false; Publish(Frame(mp:0,remaining:1800,ticket:53));
        Check(pulseBox.Items.Count==1 && vm.Summary.Contains("50%") && vm.Ratio==0.5 && vm.Rows.All(r=>r.Result=="Charging"),"separate timer and duration");
        pulseBox.SelectedIndex=0; Layout();
        Capture("charging-en.png");
        Publish(Frame(mp:0,remaining:360,ticket:53));
        Check(pulse.IsAvailable && vm.Summary.Contains("10%"),"valid timer at threshold");
        Publish(Frame(mp:0,remaining:359,ticket:53));
        Check(!pulse.IsAvailable && pulseBox.Items.Count==0 && vm.Summary.Contains("9%"),"threshold crossed while selected");
        Publish(Frame(roxas:true,form:10));
        Check(vm.Live && vm.Summary.StartsWith("Roxas") && !pulseBox.IsEnabled && !ruleBox.IsEnabled,"Roxas inspection only");
        Publish(Frame(form:5));
        Check(vm.Live && !ruleBox.IsEnabled && !pulseBox.IsEnabled,"form inspection only");
        Publish(Frame(learned:3<<6));
        Check(!ruleBox.IsEnabled && vm.Rows.Count(r=>r.Muted)==5 && pulseBox.IsEnabled,"only Cure known");
        Publish(Frame(stale:true));
        Check(!vm.Live && !ruleBox.IsEnabled && !pulseBox.IsEnabled && host.Calls.Count==2,"stale frame fails closed");
        Publish(TrainerSnapshot.Disconnected);
        panel.Width=480; Layout();
        Check(vm.Preview && vm.Rows.All(r=>!r.Muted) && vm.Rows[1].Name=="Blizzard · Blizzara · Blizzaga","offline after disconnect");
        Capture("offline-en.png");
        return new {checks};
    }
}