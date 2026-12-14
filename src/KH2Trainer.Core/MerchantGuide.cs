using System.Text.Json;

namespace KH2Trainer.Core;

public sealed record MerchantGroup(int Flag, int[] Items);
public sealed record MerchantPlace(int World, string Room, string En, string De);
public sealed record MerchantStore(int Id, int Command, int Visit, int Mask, int Message, string En, string De, MerchantGroup[] Groups, MerchantPlace[] Places);
public sealed record MerchantItem(int Id, int Type, int Buy, int Sell, int Message, string En, string De);
public sealed record MerchantCondition(int Flag, int Count, int Message, string En, string De);
public sealed record MerchantTables(MerchantStore[] Shops, MerchantItem[] Items, MerchantCondition[] Conditions);
public sealed record MerchantOffer(MerchantStore Store, int? Condition, MerchantStore[] Donors)
{
    public bool Available(ulong flags) => Condition switch
    {
        -1 => true,
        int material => MerchantGuide.HasFlag(flags, material),
        null => Donors.Any(d=>MerchantGuide.HasFlag(flags,d.Visit))
    };
}

public static class MerchantGuide
{
    public const int StatusSlot = 362;
    private static readonly MerchantTables Tables = Load();
    private static readonly Dictionary<int,IReadOnlyList<MerchantOffer>> ItemOffers=Tables.Items.ToDictionary(i=>i.Id,BuildOffers);
    public static IReadOnlyList<MerchantItem> Items => Tables.Items;
    public static IReadOnlyList<MerchantStore> Shops => Tables.Shops;
    public static IReadOnlyList<MerchantCondition> Conditions => Tables.Conditions;
    public static MerchantCondition Condition(int flag) => Tables.Conditions.Single(c=>c.Flag==flag);

    private static MerchantTables Load()
    {
        using var source=typeof(MerchantGuide).Assembly.GetManifestResourceStream("KH2Trainer.Core.MerchantStores.json")
            ?? throw new InvalidDataException("Missing merchant catalogue.");
        var db=JsonSerializer.Deserialize<MerchantTables>(source) ?? throw new InvalidDataException("Invalid merchant catalogue.");
        if(db.Shops.Length!=21 || db.Items.Length!=59 || db.Conditions.Length!=24 ||
           db.Shops.Select(s=>s.Visit).Distinct().Count()!=21 || db.Shops.Any(s=>FlagIndex(s.Visit) is <0 or >20 || s.Places is not {Length:>0}) ||
           db.Conditions.Any(c=>c.Flag is <73 or >96) || db.Conditions.Select(c=>c.Flag).Distinct().Count()!=24)
            throw new InvalidDataException("Invalid Steam merchant tables.");
        return db;
    }

    private static int FlagIndex(int flag) => flag switch {
        >=41 and <=56=>flag-41, >=63 and <=66=>16+flag-63, 72=>20,
        >=73 and <=96=>21+flag-73, _=>-1
    };

    public static bool HasFlag(ulong value, int flag)
    {
        int index=FlagIndex(flag);
        return index>=0 && (value&(1UL<<index))!=0;
    }

    public static bool TryStatus(double? value, out ulong flags)
    {
        flags=0;
        if(value is not double v || !double.IsFinite(v) || v<0 || v>=(1UL<<45) || v!=Math.Truncate(v)) return false;
        flags=(ulong)v;
        return true;
    }

    private static int Category(int type) => type switch {
        0 or 1=>8, >=2 and <=13=>1, 14=>2, 15=>4, 16=>16, _=>0
    };

    public static IReadOnlyList<MerchantOffer> Offers(MerchantItem item) => ItemOffers[item.Id];

    public static string Location(MerchantStore store,bool german)
    {
        return string.Join(" / ",store.Places.GroupBy(p=>p.World).Select(g=>
            TreasureHints.WorldName(g.Key,german)+" · "+string.Join(" / ",g.Select(p=>german?p.De:p.En).Distinct())));
    }

    private static IReadOnlyList<MerchantOffer> BuildOffers(MerchantItem item)
    {
        var offers=new List<MerchantOffer>();
        var donors=Shops.Where(s=>(s.Mask&128)==0 && s.Groups.Any(g=>g.Flag==-1 && g.Items.Contains(item.Id))).ToArray();
        foreach (var shop in Shops)
        {
            var group=shop.Groups.FirstOrDefault(g=>g.Items.Contains(item.Id));
            if(group!=null)
                offers.Add(new MerchantOffer(shop,group.Flag,[]));
            else if ((shop.Mask&128)!=0 && (shop.Mask&Category(item.Type))!=0 && donors.Length>0)
                offers.Add(new MerchantOffer(shop,null,donors));
        }
        return offers;
    }

    public static IReadOnlyList<(MerchantItem Item, MerchantStore Store)> VisitedOffers(ulong flags)
    {
        var available=new List<(MerchantItem, MerchantStore)>();
        foreach(var item in Items)
        {
            var offer=Offers(item).FirstOrDefault(o=>HasFlag(flags,o.Store.Visit) && o.Available(flags));
            if(offer!=null) available.Add((item,offer.Store));
        }
        return available;
    }
}
