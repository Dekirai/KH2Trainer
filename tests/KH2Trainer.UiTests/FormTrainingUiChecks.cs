using System.IO;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using KH2Trainer;
using KH2Trainer.Core;

internal static class FormTrainingUiChecks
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

    private sealed class PromotionHost : IFeatureHost
    {
        public bool Busy => false;
        public bool ShowDescriptions => true;
        public bool IsFavorite(string id) => false;
        public void ToggleFavorite(FeatureVm feature) { }
        public List<(int Command, double[] Args)> Calls { get; } = [];
        public Task Execute(int command, IReadOnlyList<double> args, string label)
        {
            Calls.Add((command,args.ToArray()));
            return Task.CompletedTask;
        }
    }

    private static TrainerSnapshot Frame(int id, int level, int exp, int mask=511, bool held=false, bool blocked=false,
        int ticketSlot=0, bool stale=false)
    {
        var s = new TrainerSnapshot { Connected=true, Status=1, SceneReady=true, ProtocolVersion=BridgeProtocol.Version };
        void Put(int slot,ulong n)
        {
            s.Values[slot]=n;
            s.Valid[slot/64]|=1UL<<(slot%64);
            s.Supported[slot/64]|=1UL<<(slot%64);
        }
        Put(463,unchecked((uint)Environment.TickCount)); Put(22,held ? 1UL : 0UL);
        ulong header = (ulong)(mask | (id<<9) | (blocked?0:4096))<<39;
        ulong[] words=[header,header];
        for (int i=0;i<6;i++) if ((mask & (i==0 ? 15 : 1<<(i+3)))!=0)
            words[i/3]|=(i==id?(ulong)(level | (exp<<3)):1UL)<<(13*(i%3));
        Put(171,words[0]);Put(172,words[1]);
        if (ticketSlot != 0)
        {
            Put(456,1); Put(457,(ulong)PlayerRole.Sora); Put(458,0); Put(459,1); Put(ticketSlot,412);
            if (stale) Put(463,unchecked((uint)Environment.TickCount-1100));
        }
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
        var catalog = FeatureCatalog.Load(stream);
        foreach (var form in new[] { 0,1,2,3,4,5 })
        {
            var host = new PromotionHost();
            int slot = form==0 ? 175 : 174;
            var action = new FeatureVm(catalog.Single(f => f.CapabilitySlot==slot && f.Kind==FeatureKind.Action),
                host, new Dictionary<string, IReadOnlyList<FeatureChoice>>());
            Check(action.ChangesProgression && !action.Definition.CanSaveInProfile && !action.HasArguments,
                "fixed level action warns about progression and cannot be saved in profiles");
            foreach (var invalid in new[] { Frame(form,2,1), Frame(form,7,0,ticketSlot:slot),
                Frame(form,2,1,mask:0,ticketSlot:slot), Frame(form,2,1,blocked:true,ticketSlot:slot),
                Frame(form,2,1,ticketSlot:slot,stale:true), Frame(form,2,1,ticketSlot:form==0 ? 174 : 175) })
            {
                action.Update(invalid);
                Check(!action.IsAvailable && !action.ApplyCommand.CanExecute(null), "unsafe target disables manual action");
            }
            action.Update(Frame(form,2,1,ticketSlot:slot));
            Check(action.IsAvailable && action.ShowLiveValue && action.LiveValue==new TrainingGift(412,form,2).Detail(false) &&
                action.ApplyLabel=="Lv. 3" && action.Availability.Contains(FormTraining.Name(form,false)),
                "exact route and level on the action");
            action.ApplyCommand.Execute(null);
            action.ApplyCommand.Execute(null);
            Check(host.Calls.Count==1 && host.Calls[0].Command==1000+slot &&
                host.Calls[0].Args.SequenceEqual(new double[]{412,form,2}), "one click consumes the offer and never sends an XP amount");
        }
        var feature = new FeatureVm(catalog.Single(f => f.Id == "form.training"),
            new Host(), new Dictionary<string, IReadOnlyList<FeatureChoice>>());
        var vm = feature.Training!;
        vm.Language=0;
        Check(!vm.HasProgress && vm.Choices.Count==7 && vm.Lines.Count==6 && vm.Lines.All(l=>!l.Next),"offline route selector");
        var view = new FormTrainingView { DataContext = vm, Width = 580 };
        void Layout()
        {
            view.Measure(new Size(580, double.PositiveInfinity));
            view.Arrange(new Rect(0, 0, 580, view.DesiredSize.Height));
            view.UpdateLayout();
            view.Dispatcher.Invoke(() => {}, System.Windows.Threading.DispatcherPriority.DataBind);
        }
        Layout();
        var combos = Children<ComboBox>(view).ToDictionary(AutomationProperties.GetName);
        var selection=combos["Form or summons"];
        var language=combos["Language"];
        foreach (var de in new[]{true,false})
        {
            language.SelectedIndex=de ? 0 : 1;
            for(int i=0;i<=5;i++)
            {
                selection.SelectedValue=i;
                Layout();
                Check(vm.Selected==i && vm.Language==language.SelectedIndex && vm.Method.Length>20 &&
                    vm.Summary.Contains(FormTraining.Name(i,de)), "manual selection and live label binding");
                Check(vm.Lines.Count==6 && vm.Lines.All(l=>l.Cost.Contains("EXP") && (i==0)==(l.Ability.Length==0)),
                    "six transitions, summons have no fictitious grants");
            }
        }
        selection.SelectedValue=-1;
        language.SelectedIndex=0;
        for(int i=0;i<=5;i++) for(int level=1;level<7;level++)
        {
            int cost=FormTraining.Requirement(i,level);
            feature.Update(Frame(i,level,cost-1));
            Check(feature.IsAvailable && vm.Summary.Contains("Noch 1 EXP") && vm.Summary.StartsWith(FormTraining.Name(i,true)) &&
                vm.Lines.Single(l=>l.Next).Cost.Contains($"{cost-1}/{cost} EXP"),"current route, progress and remaining points");
        }
        feature.Update(Frame(5,2,18));
        Layout();
        Check(vm.Lines[1].Ability.Contains("Sora · Gleiter LV. 1") && vm.Lines[1].Ability.Contains("Form · Gleiter LV. 2") &&
            vm.Lines[2].Ability=="Form-Boost" && vm.Lines[4].Ability=="Form-Boost" && vm.Lines[5].Ability.EndsWith("Gleiter LV. MAX"),$"Sora and form ranks differ {vm.Summary}, {vm.Selected}, {vm.Language}, {string.Join(" ~ ",vm.Lines.Select(x=>x.Ability))}");
        Directory.CreateDirectory(output);
        var preview = new RenderTargetBitmap(580, (int)Math.Ceiling(view.ActualHeight), 96, 96, PixelFormats.Pbgra32);
        preview.Render(view);
        var encoder = new PngBitmapEncoder();
        encoder.Frames.Add(BitmapFrame.Create(preview));
        using (var file = File.Create(Path.Combine(output, "training-de.png"))) encoder.Save(file);
        feature.Update(Frame(5,2,0,255));
        Check(vm.Summary.Contains("regulär gesperrt") && vm.Lines.All(l=>!l.Next),"forced Final stays locked");
        feature.Update(Frame(0,5,0,7));
        Check(vm.Notice.Contains("Amulett") && vm.Summary.Contains("5/5"),"third charm caps summons at 5");
        feature.Update(Frame(0,5,0,15,held:true));
        Check(vm.Notice.Contains("Keep Summon Timer Full") && vm.Summary.Contains("5/7"),"fourth charm raises limit to 7, frozen timer warning");
        feature.Update(Frame(1,3,0,16));
        Check(vm.Notice.Contains("Drive-Form") && vm.Summary.Contains("3/3"),"Drive cap depends on form items");
        feature.Update(Frame(3,3,0,blocked:true));
        Check(vm.Notice.Contains("EXP-Gewinn") && vm.Method.Contains("Hypernova"),"map and limit finisher");
        feature.Update(Frame(4,7,0));
        Check(vm.Summary.Contains("Höchststufe") && vm.Lines.All(l=>!l.Next),"max level");
        selection.SelectedValue=2;
        Layout();
        feature.Update(TrainerSnapshot.Disconnected);
        Check(!feature.IsAvailable && vm.Selected==2 && !vm.HasProgress && vm.Summary.Contains("Originalwerte") &&
            vm.Lines[2].Ability=="Esprit" && vm.Lines[4].Ability=="MP-Hast","disconnect retains reference only");
        return new { checks, routes=6, transitions=36 };
    }
}
