using KH2Trainer;
using KH2Trainer.Core;
using System.IO;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Documents;
using System.Windows.Automation;
using System.Windows.Media;
using System.Windows.Media.Imaging;

internal static class ShortcutUiChecks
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

    private static TrainerSnapshot Frame(int form=0,int source=0,long ticket=42,bool stale=false,bool blocked=false,bool roxas=false)
    {
        var s=new TrainerSnapshot { Connected=true, Status=1, SceneReady=true, ProtocolVersion=BridgeProtocol.Version };
        void Put(int slot, long n)
        {
            s.Values[slot]=n;
            s.Valid[slot/64]|=1UL<<(slot%64);
            s.Supported[slot/64]|=1UL<<(slot%64);
        }
        Put(463,unchecked((uint)Environment.TickCount-(stale?1500u:0)));
        Put(456,1); Put(457,roxas?2:1); Put(458,blocked?4:0); Put(459,blocked?0:1);
        Put(2,50); Put(3,100); Put(19,0); Put(23,0); Put(501,0);
        Put(662,0x555L|(50L<<18)|(100L<<26)|((long)form<<35)|(roxas?1L<<39:0));
        Put(663,0); Put(665,0);
        long layout=49|(51L<<10)|(23L<<20);
        Put(667,layout);
        Put(668,form==3?698|(701L<<10)|(23L<<20)|(683L<<30):layout);
        Put(669,0x40000012); Put(670,12+4*128+99*128*128);
        Put(671,form==3?0:5L<<24);
        Put(672,0);
        if(source==0 && !roxas && form==0 && !blocked) { Put(673,ticket); Put(679,ticket+10); }
        Put(674,source==0?0:source==1?258:609);
        Put(675,source==2?77:0); Put(676,0); Put(677,42); Put(678,23);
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
            if (!ok) throw new InvalidDataException("Shortcut UI: "+label);
        }
        using var stream=typeof(FeatureVm).Assembly.GetManifestResourceStream("KH2Trainer.Data.features.json")!;
        var catalog=FeatureCatalog.Load(stream);
        var host=new Host();
        var vm = new ShortcutLoadoutVm();
        FeatureVm Row(string id)=>new(catalog.Single(f=>f.Id==id),host,new Dictionary<string,IReadOnlyList<FeatureChoice>>(),shortcutView:vm);
        var feature=Row(ShortcutLoadout.Feature);
        var edit=Row(ShortcutLoadout.Edit);
        var challenge=Row(ShortcutLoadout.Challenge);
        var status=Row(ShortcutLoadout.Owned);
        var rows=new[]{feature,edit,challenge,status};
        vm.Language=0;
        var panel=new StackPanel { Width=610,
            Background=(Brush)Application.Current.FindResource("CardBrush") };
        panel.SetValue(TextElement.ForegroundProperty,Application.Current.FindResource("TextBrush"));
        foreach(var row in rows)
            panel.Children.Add(new ContentControl{ Content=row,HorizontalContentAlignment=HorizontalAlignment.Stretch,
                ContentTemplate=(DataTemplate)Application.Current.FindResource((row==feature || row==status)?"FeatureReadoutTemplate":"FeatureControlTemplate") });
        void Layout()
        {
            panel.Measure(new Size(panel.Width,double.PositiveInfinity));
            panel.Arrange(new Rect(0,0,panel.Width,panel.DesiredSize.Height));
            panel.UpdateLayout();
            panel.Dispatcher.Invoke(()=>{},System.Windows.Threading.DispatcherPriority.DataBind);
        }
        void Publish(TrainerSnapshot frame) { foreach(var row in rows) row.Update(frame); Layout(); }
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
        var language=Find<ComboBox>("Shortcut language");
        var slot=Find<ComboBox>("Shortcut slot");
        var assignment=Find<ComboBox>("Shortcut assignment");
        var action=Find<ComboBox>("Shortcut challenge");
        Check(!vm.Live && !edit.IsAvailable && !challenge.IsAvailable && !status.IsEditable,"offline protection");
        Capture("offline-de.png");
        Publish(Frame());
        Check(vm.Live && vm.Rows.Count==4 && vm.Rows[0].Active=="Feuer" && vm.Rows[2].Bag=="12" &&
            vm.Rows[2].Equipped=="2" && !vm.Rows[3].Usable,"live loadout, equipped stock and bag");
        Check(slot.Items.Count==4 && !edit.IsAvailable && !challenge.IsAvailable && edit.ChangesProgression &&
            !challenge.ChangesProgression,"selection required, only manual edits may persist");
        slot.SelectedIndex=3; Layout();
        var choices=assignment.Items.Cast<ShortcutChoice>().ToArray();
        Check(choices.Any(x=>x.Command==23) && !choices.Any(x=>x.Command==21) &&
            choices.Any(x=>x.Command==49) && choices.All(x=>x.Slot==3),"no bag-only item or stale slot");
        assignment.SelectedItem=choices.Single(x=>x.Command==23); Layout();
        Check(edit.IsAvailable,"equipped Potion");
        var active=action.Items.Cast<ShortcutChoice>().ToArray();
        Check(active.Count(x=>x.Mode==ShortcutMode.Swap)==3 && active.Count(x=>x.Mode==ShortcutMode.Lock)==1,"valid pairs only");
        action.SelectedItem=active.Single(x=>x.Mode==ShortcutMode.Swap && x.Pair==2); Layout();
        Check(challenge.IsAvailable && host.Calls.Count==0,"no implicit action");
        Capture("shortcuts-de.png");
        edit.ApplyCommand.Execute(null); edit.ApplyCommand.Execute(null);
        Check(host.Calls.Count==1 && host.Calls[0].Id==1673 && host.Calls[0].Args.SequenceEqual(new double[]{42,3,23,0}),"assign once");
        challenge.ApplyCommand.Execute(null); challenge.ApplyCommand.Execute(null);
        Check(host.Calls.Count==2 && host.Calls[1].Id==1672 && host.Calls[1].Args.SequenceEqual(new double[]{1,52,2}),"bounded swap once");
        Publish(Frame(ticket:52));
        slot.SelectedIndex=0; Layout();
        assignment.SelectedItem=assignment.Items.Cast<ShortcutChoice>().Single(x=>x.SwapTarget==3); Layout();
        edit.ApplyCommand.Execute(null);
        Check(host.Calls.Count==3 && host.Calls[2].Args.SequenceEqual(new double[]{52,0,0,3}),"manual two-slot swap");
        Publish(Frame(ticket:53));
        assignment.SelectedItem=assignment.Items.Cast<ShortcutChoice>().Single(x=>x.SwapTarget==0 && x.Command==0);
        action.SelectedItem=action.Items.Cast<ShortcutChoice>().Single(x=>x.Mode==ShortcutMode.Lock); Layout();
        Check(edit.IsAvailable && challenge.IsAvailable,"clear and lock ready");
        Publish(Frame(ticket:54));
        Check(!edit.IsAvailable && !challenge.IsAvailable,"expired choice never carries to a new ticket");
        Publish(Frame(form:3));
        Check(vm.Rows[0].Active=="Limitklatsche" && vm.Rows[2].Active=="Potion" && vm.Rows[3].Active=="Ragnarök" &&
            vm.Rows[3].Saved=="Leer" && !edit.IsAvailable && !challenge.IsAvailable,"Limit Form with equipped and empty slots");
        Capture("limit-de.png");
        language.SelectedIndex=1; Layout();
        Check(!vm.German && vm.Rows[0].Active=="Sonic Rave" && vm.Rows[3].Active=="Infinity" && vm.Rows[0].Saved=="Fire","English");
        Check(slot.SelectedIndex==0 && slot.SelectedItem is ShortcutSlot { Label: "1 · Fire" },"language preserves selected slot");
        Capture("limit-en.png");
        Publish(Frame(source:2));
        Check(vm.Owner=="Twitch" && vm.Mode.Contains("1 ↔ 3") && vm.Round.Effective &&
            !challenge.IsAvailable && !edit.IsAvailable,"owned by Twitch");
        Capture("twitch-en.png");
        Publish(Frame(source:1,blocked:true));
        Check(challenge.IsAvailable && challenge.ApplyLabel=="Stop" && !edit.IsAvailable,"manual stop while blocked");
        challenge.ApplyCommand.Execute(null);
        Check(host.Calls.Count==4 && host.Calls[3].Args.SequenceEqual(new double[]{0,0,0}),"release only the manual round");
        Publish(Frame(ticket:55));
        slot.SelectedIndex=1; Layout();
        language.SelectedIndex=0; Layout();
        Check(slot.SelectedIndex==1 && slot.SelectedItem is ShortcutSlot { Label: "2 · Eis" } &&
            assignment.Items.Cast<ShortcutChoice>().All(o=>o.Slot==1),"translated slot agrees with the active editor");
        Publish(Frame(roxas:true));
        Check(vm.Summary.Contains("Roxas") && !challenge.IsAvailable && !edit.IsAvailable,"Roxas read only");
        Publish(Frame(stale:true));
        Check(!vm.Live && !challenge.IsAvailable && !edit.IsAvailable && !vm.Round.Available,"stale frame");
        Publish(TrainerSnapshot.Disconnected);
        Check(!vm.Live && host.Calls.Count==4,"disconnect leaves no action");
        return new {checks};
    }
}
