using System.IO;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Threading;
using KH2Trainer;
using KH2Trainer.Core;

internal static class MerchantGuideUiChecks
{
    public static object Run(string? output=null)
    {
        int checks=0;
        void Check(bool state,string text){++checks;if(!state)throw new InvalidDataException(text);}
        var items=MerchantGuide.Items; var shops=MerchantGuide.Shops;
        Check(items.Count==59 && shops.Count==21 && shops.Sum(s=>s.Groups.Length)==333 && shops.Sum(s=>s.Groups.Sum(g=>g.Items.Length))==404,"retail catalogue totals");
        Check(shops.All(s=>s.Places.Length>0 && s.Places.All(p=>p.World>0 && p.En.Length>0 && p.De.Length>0)),"every merchant has confirmed rooms in both languages");
        Check(MerchantGuide.Location(shops[10],true)=="Das Land der Drachen · Bambus-Hain / Dorf","equal room names deduplicated across alternate area IDs");
        Check(items.All(i=>i.Buy>0 && i.Sell>=0 && !i.De.Contains("{:") && !i.En.Contains("{:")) &&
            items.Count(i=>i.Sell==0)==24 && items.Where(i=>i.Sell==0).All(i=>i.Type==16),"24 sale-blocked materials and original unit prices");
        foreach(ulong flags in new ulong[]{0,(1UL<<45)-1,4,1UL<<20,1UL<<21,1UL<<44,0x155555555555UL,0xaaaaaaaaaaaUL})
        {
            // Recreate the retail insertion order from direct rows and unlocked donor groups.
            foreach(var shop in shops)
            {
                var ids=shop.Groups.Where(g=>g.Flag<0 || MerchantGuide.HasFlag(flags,g.Flag)).SelectMany(g=>g.Items).ToHashSet();
                if((shop.Mask&128)!=0)
                    foreach(var donor in shops.Where(d=>d.Id!=shop.Id && d.Mask<128 && MerchantGuide.HasFlag(flags,d.Visit)))
                        foreach(int id in donor.Groups.Where(g=>g.Flag<0).SelectMany(g=>g.Items))
                        {
                            int category=items.Single(i=>i.Id==id).Type switch {0 or 1=>8,>=2 and <=13=>1,14=>2,15=>4,16=>16,_=>0};
                            if((category&shop.Mask)!=0) ids.Add(id);
                        }
                var shown=items.Where(i=>MerchantGuide.Offers(i).Any(o=>o.Store.Id==shop.Id && o.Available(flags))).Select(i=>i.Id).ToHashSet();
                Check(ids.SetEquals(shown),"retail assortment for this visit/material-mask combination");
            }
        }
        var vm=new MerchantGuideVm {Language=1,Query="blazing shard"};
        Check(vm.Choices.Count==1 && vm.Results.Count==13 && vm.RowsPreserveConditions() && vm.Price.Contains("Cannot be sold"),"every material vendor shows the delivery condition and sale restriction");
        var frame=new TrainerSnapshot {Connected=true,Status=2,SceneReady=true,ProtocolVersion=BridgeProtocol.Version};
        void Set(int slot,double v){frame.Values[slot]=v;frame.Supported[slot/64]|=1UL<<(slot%64);frame.Valid[slot/64]|=1UL<<(slot%64);}
        Set(GameplayState.PublicationTickSlot,unchecked((uint)Environment.TickCount)); Set(362,(1UL<<24)|(1UL<<20));
        vm.Publish(frame);
        Check(vm.Results[0].Store.StartsWith("Mog´") && vm.Results[0].Rule=="Material unlocked" && vm.Results[0].Visit=="Visited","visited shop and collection reward use independent flag bits");
        vm.VisitedOnly=true;Check(vm.Results.Count==1 && vm.Results[0].Visit=="Visited","show only visited shops carrying a currently unlocked material");
        Set(362,1UL<<20);vm.Publish(frame);Check(vm.Results.Count==0 && vm.NoVisitedOffers,"a visited shop with a locked material is excluded and an empty result explained");
        Set(362,0.25);vm.Publish(frame); Check(!vm.HasShopStatus && !vm.VisitedOnly && vm.Results.Count==13 && vm.Results.All(r=>r.Visit==""),"partial or malformed snapshot returns to full offline preview");
        Set(362,4);Set(GameplayState.PublicationTickSlot,unchecked((uint)Environment.TickCount-9000));vm.Publish(frame);
        Check(!vm.HasShopStatus,"stale snapshot suppresses visit/unlock claims");
        vm.Language=0;vm.Query="ether";
        Check(vm.Choices.Single().Name=="Äther" && vm.Price.Contains("120 Taler") && vm.Price.Contains("30 Taler"),"cross-language search preserves original buy and sell prices");
        vm.Query="engineer's";Check(vm.Choices.Single().Item.De=="Ingenieurs-Ring","plain apostrophes match retail glyphs");
        vm.Query="nonsense 468";Check(vm.Selected==null && vm.Results.Count==0,"empty search clears previous merchant");
        vm.Query="Hammer Staff";
        var view=new MerchantGuideView{DataContext=vm,Width=570};
        void Layout(){view.Measure(new Size(570,2000));view.Arrange(new Rect(0,0,570,view.DesiredSize.Height));view.UpdateLayout();view.Dispatcher.Invoke(()=>{},DispatcherPriority.ContextIdle);}
        Layout();Layout();
        IEnumerable<DependencyObject> Descendants(DependencyObject host)
        {
            for(int i=0;i<VisualTreeHelper.GetChildrenCount(host);i++){var c=VisualTreeHelper.GetChild(host,i);yield return c;foreach(var n in Descendants(c))yield return n;}
        }
        var language=Descendants(view).OfType<ComboBox>().Single(x=>AutomationProperties.GetName(x)=="Language");
        var picker=Descendants(view).OfType<ComboBox>().Single(x=>AutomationProperties.GetName(x)=="Select merchant item");
        language.SelectedIndex=1;Layout();Layout();
        Check(vm.Selected?.Item.En=="Hammer Staff" && vm.Results.Any(r=>r.Store=="Wallace´s Weapon Shop" && r.Location=="Twilight Town · Market Street: Station Heights"),"original shop name and room through actual bilingual selection");
        Check(Descendants(picker).OfType<TextBlock>().Any(x=>x.Text=="Hammer Staff"),"selected item remains visible in the actual combobox after switching language");
        var search=Descendants(view).OfType<TextBox>().Single(x=>AutomationProperties.GetName(x)=="Search merchant items");
        search.SetCurrentValue(TextBox.TextProperty,"engineer");Layout();Layout();
        Check(vm.Query=="engineer" && picker.SelectedItem is MerchantChoice {Item.Id:9} && Descendants(picker).OfType<TextBlock>().Any(x=>x.Text=="Engineer´s Ring"),
            $"typed search selection: query={vm.Query}, selected={vm.Selected?.Name}, picker={picker.SelectedIndex}, label={string.Join("|",Descendants(picker).OfType<TextBlock>().Select(x=>x.Text))}");
        search.SetCurrentValue(TextBox.TextProperty,"Hammer Staff");Layout();Layout();
        var labels=Descendants(view).OfType<TextBlock>().Select(x=>x.Text).ToHashSet();
        Check(vm.Results.All(r=>labels.Contains(r.Store) && labels.Contains(r.Location)),"all merchant names and locations visible in WPF");
        if(output!=null)
        {
            Directory.CreateDirectory(output);var image=new RenderTargetBitmap(570,(int)Math.Ceiling(view.ActualHeight),96,96,PixelFormats.Pbgra32);
            image.Render(view);var png=new PngBitmapEncoder();png.Frames.Add(BitmapFrame.Create(image));
            using var f=File.Create(Path.Combine(output,"merchant-guide.png"));png.Save(f);
        }
        return new {success=true, checks, stores=21,items=59,collectionUnlocks=24};
    }

    private static bool RowsPreserveConditions(this MerchantGuideVm vm) =>
        vm.Results.All(r=>r.Rule.Contains("30") && r.Rule.Contains("Blazing Shards") && r.Visit=="");
}
