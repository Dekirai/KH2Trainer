using System.Globalization;
using System.ComponentModel;
using System.Windows.Data;
using KH2Trainer.Core;

namespace KH2Trainer;

public sealed class MerchantChoice(MerchantItem item) : Observable
{
    private string name="";
    public MerchantItem Item {get;}=item;
    public string Name {get=>name;set=>Set(ref name,value);}
}
public sealed record MerchantRow(string Store, string Location, string Rule, string Visit);

public sealed class MerchantGuideVm : Observable
{
    private int language=CultureInfo.CurrentUICulture.TwoLetterISOLanguageName=="de"?0:1;
    private string query="";
    private ulong? flags;
    private bool visitedOnly;
    private readonly MerchantChoice[] allChoices=MerchantGuide.Items.Select(i=>new MerchantChoice(i)).ToArray();
    public bool HasShopStatus=>flags.HasValue;
    private string T(string german,string english)=>language==0?german:english;
    private string StoreName(MerchantStore store)=>T(store.De,store.En);
    public int Language
    {
        get=>language;
        set { if(value is <0 or >1 || !Set(ref language,value))return; Refilter(); Changed(string.Empty); }
    }
    public string Query
    {
        get=>query;
        set { if(Set(ref query,value??"")) Refilter(); }
    }
    public MerchantChoice? Selected=>ItemView.CurrentItem as MerchantChoice;
    public ListCollectionView ItemView { get; }
    public IReadOnlyList<MerchantChoice> Choices {get; private set;}=[];
    public IReadOnlyList<MerchantRow> Results {get; private set;}=[];
    public string SearchLabel=>T("Gegenstand suchen","Search items");
    public string ResultsLabel=>T("Händler","Merchants");
    public bool NoVisitedOffers=>VisitedOnly && Selected is not null && Results.Count==0;
    public string NoOffersLabel=>T("Kein besuchter Händler bietet diesen Gegenstand derzeit an.","No visited merchant currently offers this item.");
    public string VisitedLabel=>T("Nur verfügbare Angebote besuchter Händler","Available offers at visited merchants only");
    public bool VisitedOnly
    {
        get=>visitedOnly;
        set{if(value && !HasShopStatus)return;if(Set(ref visitedOnly,value))Rebuild();}
    }
    public string Price {get; private set;}="";
    public string Status=>flags.HasValue ? T("Besuche und Freischaltungen aus dem Spielstand","Visits and unlocks from your save")
        : T("Vorschau aller möglichen Angebote","Preview of all possible offers");
    public MerchantGuideVm()
    {
        ItemView=new ListCollectionView(allChoices);
        ItemView.SortDescriptions.Add(new SortDescription(nameof(MerchantChoice.Name),ListSortDirection.Ascending));
        ItemView.CurrentChanged+=(_,_)=>{Changed(nameof(Selected));Rebuild();};
        Refilter();
    }

    private static string SearchKey(string text)=>text.Replace('´','\'').Replace('’','\'').Trim();
    private void Refilter()
    {
        var term=SearchKey(query);
        bool Match(string name)=>CultureInfo.InvariantCulture.CompareInfo.IndexOf(SearchKey(name),term,CompareOptions.IgnoreCase|CompareOptions.IgnoreNonSpace)>=0;
        var old=Selected;
        using(ItemView.DeferRefresh())
        {
            foreach(var choice in allChoices)choice.Name=T(choice.Item.De,choice.Item.En);
            ItemView.Culture=CultureInfo.GetCultureInfo(language==0?"de-DE":"en-US");
            ItemView.Filter=row=>row is MerchantChoice c && (Match(c.Item.En)||Match(c.Item.De));
        }
        Choices=ItemView.Cast<MerchantChoice>().ToArray();
        if(old is not null && ItemView.Contains(old))ItemView.MoveCurrentTo(old);
        else ItemView.MoveCurrentToFirst();
        Changed(nameof(Choices),nameof(Selected));
        Rebuild();
    }

    public void Publish(TrainerSnapshot snapshot)
    {
        int slot=MerchantGuide.StatusSlot;
        ulong? next=snapshot.SceneReady && snapshot.ProtocolVersion==BridgeProtocol.Version &&
            GameplayState.HasFreshPublication(snapshot,unchecked((uint)Environment.TickCount)) &&
            snapshot.Supports(slot) && snapshot.HasValue(slot) && MerchantGuide.TryStatus(snapshot.Values[slot],out ulong value) ? value : null;
        if(next==flags)return;
        flags=next;
        if(!next.HasValue)visitedOnly=false;
        Changed(nameof(HasShopStatus),nameof(VisitedOnly),nameof(Status));Rebuild();
    }

    private void Rebuild()
    {
        if(Selected is not MerchantChoice selected)
        {
            Price=T("Kein passender Gegenstand","No matching item"); Results=[];
        }
        else
        {
            var item=selected.Item;
            string buy=T($"Kaufpreis {item.Buy} Taler",$"Buy for {item.Buy} Munny");
            string sell=item.Sell>0 ? T($"Verkaufspreis {item.Sell} Taler",$"Sell for {item.Sell} Munny") : T("Unverkäuflich","Cannot be sold");
            Price=buy+" · "+sell;
            Results=MerchantGuide.Offers(item)
                .Where(o=>!visitedOnly || flags is ulong current && MerchantGuide.HasFlag(current,o.Store.Visit) && o.Available(current))
                .OrderByDescending(o=>flags is ulong f && MerchantGuide.HasFlag(f,o.Store.Visit) && o.Available(f))
                .ThenByDescending(o=>o.Condition==-1)
                .Select(o=>new MerchantRow(StoreName(o.Store),MerchantGuide.Location(o.Store,language==0),Rule(o),Visit(o.Store))).ToArray();
        }
        Changed(nameof(Price),nameof(Results),nameof(NoVisitedOffers));
    }

    private string Rule(MerchantOffer offer)
    {
        if(offer.Condition==-1)return T("Grundsortiment","Standard stock");
        if(offer.Condition is int id)
        {
            var condition=MerchantGuide.Condition(id);
            return flags is ulong f && MerchantGuide.HasFlag(f,id) ? T("Material freigeschaltet","Material unlocked")
                : T("Sammelziel · "+condition.De,"Collection List · "+condition.En);
        }
        if(flags is ulong mask)
        {
            var visited=offer.Donors.FirstOrDefault(s=>MerchantGuide.HasFlag(mask,s.Visit));
            if(visited!=null)return T("Über "+StoreName(visited)+" freigeschaltet","Unlocked via "+StoreName(visited));
        }
        return T("Nach Besuch eines Quellladens · ","After visiting any source shop · ")+string.Join(" / ",offer.Donors.Select(StoreName));
    }

    private string Visit(MerchantStore shop) => flags is not ulong f ? "" :
        MerchantGuide.HasFlag(f,shop.Visit) ? T("Besucht","Visited") : T("Noch nicht besucht","Unvisited");
}
