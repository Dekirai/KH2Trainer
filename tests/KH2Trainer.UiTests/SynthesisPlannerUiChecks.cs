using System.IO;
using System.Text.Json;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Threading;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using KH2Trainer;
using KH2Trainer.Core;

internal static class SynthesisPlannerUiChecks
{
    public static object Run(string? output=null)
    {
        int checks=0;
        void Check(bool ok,string label) { ++checks; if(!ok)throw new InvalidDataException(label); }
        using var resource=typeof(SynthesisPlannerVm).Assembly.GetManifestResourceStream("KH2Trainer.Data.synthesis-recipes.json");
        var db=JsonSerializer.Deserialize<SynthesisData>(resource!)!;
        var vm=new SynthesisPlannerVm {Language=0};
        Check(vm.Recipes.Count==30 && db.Materials.Length==60 && !vm.Recipes.Any(i=>i.Label.Contains("Dummy")),"All original recipes have readable names");
        Check(vm.Recipes[5].Label.Contains("Mogry, übernehmen Sie!"),"German workshop category uses the original menu title");
        Check(db.Items.All(i=>!i.De.Contains("{:") && !i.En.Contains("{:")),"all localized display names omit console formatting commands");
        Check(db.Items.Any(i=>i.De=="Sternenglücksbringer") && db.Items.Any(i=>i.En=="Strength Beyond Strength") &&
            db.Items.Any(i=>i.De=="Experimentierfreude-Formel") && db.Items.Any(i=>i.En=="Remembrance Crystal"),"item, recipe and material labels preserve the original words in both languages");
        var view = new SynthesisPlannerView {DataContext=vm,Width=560};
        foreach(var recipe in db.Recipes.Select((x,i)=>(row:x,index:i)))
        {
            vm.RecipeIndex=recipe.index;
            vm.Level=0;
            Check(vm.Rows.All(x=>x.Stock is null) && vm.Rows.Count==recipe.row.Ingredients.Length,"offline preview uses original ingredients");
            foreach(var ingredient in recipe.row.Ingredients)
                Check(vm.Rows.Single(r=>r.ItemId==ingredient.Id).Quantity==ingredient.Count,"offline base quantity");
            vm.Level=9;
            vm.RegularMode=true;
            vm.Energy=true;
            foreach(var ingredient in recipe.row.Ingredients)
                Check(vm.Rows.Single(r=>r.ItemId==ingredient.Id).Quantity==(ingredient.Count+3)/4+
                    (ingredient.Id==353+recipe.row.Rank?1:0),"per-ingredient rounding in doubly discounted plan");
            Check(vm.Rows.Any(r=>r.ItemId==353+recipe.row.Rank),"rank-specific energy material included");
            vm.Upgrade=true;
            Check(vm.Upgrade==(recipe.row.Upgrade!=0),"upgraded output requires a defined variant");
            if(vm.Upgrade)
            {
                var required=recipe.row.Ingredients.FirstOrDefault(x=>x.Id==357+recipe.row.Rank);
                Check(vm.Rows.Single(x=>x.ItemId==357+recipe.row.Rank).Quantity==1+((required?.Count??0)+3)/4,"extra Serenity merged with material of same kind");
                vm.Brightness=true; Check(!vm.Brightness,"at most two extra materials");
            }
            vm.Upgrade=false; vm.Energy=false;
        }
        vm.RecipeIndex=29; vm.Level=1; vm.RegularMode=true;
        Check(vm.Rows.Single(x=>x.ItemId==361).Quantity==13,"Ultima original cost");
        vm.Level=2; vm.Energy=true;
        Check(vm.Rows.Single(x=>x.ItemId==361).Quantity==7 && !vm.UpgradeEnabled,"Ultima energy-only cost and absent extra variant");
        vm.Level=9; Check(vm.Rows.Single(x=>x.ItemId==361).Quantity==4,"Ultima S-rank and energy cost");
        vm.RegularMode=false; Check(vm.Rows.Single(x=>x.ItemId==361).Quantity==7,"rank eligibility toggle models alternate menu condition");
        vm.Level=0;vm.RegularMode=true;vm.RecipeIndex=0;
        var f=new TrainerSnapshot {Connected=true,Status=1,ProtocolVersion=BridgeProtocol.Version,SceneReady=true};
        void Set(int slot,double v){f.Supported[slot/64]|=1UL<<(slot%64);f.Valid[slot/64]|=1UL<<(slot%64);f.Values[slot]=v;}
        Set(GameplayState.PublicationTickSlot,unchecked((uint)Environment.TickCount)); Set(307,(1UL<<10)|0x3ff);
        for(int word=0;word<12;++word)
        {
            ulong packed=0;
            for(int j=0;j<5;++j) packed|=(ulong)(word*5+j)<<(10*j);
            Set(308+word,packed);
        }
        vm.Publish(f);vm.Energy=true;
        Check(vm.Details.Contains("registriert") && vm.Rows.All(r=>r.Stock==Array.IndexOf(db.Materials,r.ItemId)),"valid save and all warehouse columns");
        Check(vm.Rows.Where(r=>r.Stock.HasValue).All(r=>r.MissingText==Math.Max(0,r.Quantity-r.Stock!.Value).ToString()),"missing amount excludes ordinary bag stock");
        vm.Language=1; Check(vm.Recipes[5].Label.Contains("Free Development") && vm.Details.Contains("Registered"),"English names and unlock status");
        Set(319,double.NaN);vm.Publish(f);Check(vm.Rows.All(r=>r.Stock is null),"one malformed word suppresses the complete warehouse");
        Set(319,1000);vm.Publish(f);Check(vm.Rows.All(r=>r.Stock is null),"over-limit workshop quantity rejected");
        Set(319,0);Set(GameplayState.PublicationTickSlot,unchecked((uint)Environment.TickCount-60000));vm.Publish(f);
        Check(vm.Rows.All(r=>r.Stock is null),"stale save is not displayed");
        vm.Publish(TrainerSnapshot.Disconnected);vm.Level=9;vm.Energy=true;vm.RecipeIndex=29;
        void Layout()
        {
            view.Measure(new Size(560,1000));
            view.Arrange(new Rect(0,0,560,view.DesiredSize.Height));
            view.UpdateLayout();
            view.Dispatcher.Invoke(()=>{}, DispatcherPriority.ContextIdle);
        }
        Layout(); Layout();
        IEnumerable<DependencyObject> Descendants(DependencyObject parent)
        {
            for(int i=0;i<VisualTreeHelper.GetChildrenCount(parent);++i)
            {
                var child=VisualTreeHelper.GetChild(parent,i);
                yield return child;
                foreach(var descendant in Descendants(child))yield return descendant;
            }
        }
        var widgets=Descendants(view).OfType<ComboBox>().ToDictionary(AutomationProperties.GetName);
        widgets["Language"].SelectedIndex=0;
        Layout();
        Check(vm.Language==0 && widgets["Synthesis recipe"].SelectedIndex==29 && widgets["Moogle level"].SelectedIndex==9,"switch language with a selected recipe and level");
        widgets["Synthesis recipe"].SelectedIndex=1;
        Layout();
        Check(vm.RecipeIndex==1 && vm.Result==db.Items.Single(i=>i.Id==db.Recipes[1].Product).De,"select a different German recipe through the actual picker");
        widgets["Language"].SelectedIndex=1;
        widgets["Synthesis recipe"].SelectedIndex=29;
        Layout(); Layout();
        Check(vm.Level==9 && widgets["Moogle level"].SelectedItem is SynthesisChoice {Label:"Level 9"} && Descendants(widgets["Moogle level"]).OfType<TextBlock>().Any(x=>x.Text=="Level 9"),"English level remains visible after changing languages and recipes");
        Check(view.ActualHeight>=250 && view.ActualWidth==560,"planner renders in a bounded window");
        var materialTexts=Descendants(view).OfType<TextBlock>().Select(t=>t.Text).ToHashSet();
        Check(vm.Rows.All(row=>materialTexts.Contains(row.Material)),"all material names rendered in the actual table");
        foreach (var pair in db.Recipes.Select((row, i) => (row, i)))
        {
            vm.RecipeIndex = pair.i;
            var source = RecipeSources.ForRecipe(pair.i);
            Check((source != null) == (pair.row.Method == 0) && (source == null || source.Id == pair.row.Id),
                "only original recipe-item rows show a source, using the original 30-row order");
        }
        vm.RecipeIndex=29;
        Layout();
        var origin = Descendants(view).OfType<TextBlock>().Single(x=>AutomationProperties.GetName(x)=="Recipe item source");
        Check(origin.IsVisible || origin.Visibility==Visibility.Visible, "recipe source has a visible line in the rendered planner");
        Check(origin.Text.Contains("Mansion: Basement Corridor") && origin.Text.Contains("Treasure chest"), "Ultimate Recipe shows its original chest");
        widgets["Language"].SelectedIndex=0;
        widgets["Synthesis recipe"].SelectedIndex=23;
        Layout();
        Check(origin.Text.Contains("Zexion") && origin.Text.Contains("Höhle der Toten: Innere Kammer") &&
            AutomationProperties.GetName(origin)=="Fundort der Rezeptschrift", "German silhouette source follows language and original recipe selector");
        widgets["Synthesis recipe"].SelectedIndex=22;
        Layout();
        Check(origin.Text.Contains("Zwiespalt") && origin.Text.Contains("12-teilige"), "puzzle instructions replace the previous boss route");
        widgets["Synthesis recipe"].SelectedIndex=5;
        Layout();
        Check(vm.RecipeOrigin==null && ((FrameworkElement)VisualTreeHelper.GetParent(origin)).Visibility==Visibility.Collapsed,
            "free development hides the recipe-item source and leaves no previous location");
        widgets["Language"].SelectedIndex=1;widgets["Synthesis recipe"].SelectedIndex=29;Layout();Layout();
        if(output is not null)
        {
            Directory.CreateDirectory(output);
            var image=new RenderTargetBitmap(560,(int)Math.Ceiling(view.ActualHeight),96,96,PixelFormats.Pbgra32);
            image.Render(view);var png=new PngBitmapEncoder();png.Frames.Add(BitmapFrame.Create(image));
            var sample=new byte[4];
            image.CopyPixels(new Int32Rect(1,image.PixelHeight-4,1,1),sample,4,0);
            Check(sample[3]==255 && sample[2]<64,"the dark planner card renders to the bottom of the material table");
            using var file=File.Create(Path.Combine(output,"synthesis-planner.png"));png.Save(file);
        }
        return new {success=true, checks, recipes=30, warehouseSlots=60, scope="Original resource, synthetic snapshots and offscreen WPF control."};
    }
}
