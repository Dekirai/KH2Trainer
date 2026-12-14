using KH2Trainer.Core;

internal static class ShortcutCatalogTests
{
    private static bool Rejected(Action action)
    {
        try { action(); return false; }
        catch (ArgumentOutOfRangeException) { return true; }
    }

    public static void Run(Action<bool,string> check)
    {
        int[] itemIds=[23,20,21,22,242,243,244], limits=[698,701,704,683], cost=[60,75,65,80];
        string[] itemDe=["Potion","Hi-Potion","Äther","Elixier","Mega-Potion","Mega-Äther","Final-Elixier"];
        string[] itemEn=["Potion","Hi-Potion","Ether","Elixir","Mega-Potion","Mega-Ether","Megalixir"];
        string[] limitDe=["Limitklatsche","Amok-Arkana","Tontaube","Ragnarök"];
        string[] limitEn=["Sonic Rave","Last Arcanum","Strike Raid","Infinity"];
        ulong[] masks=[0x01000000UL,0x02000000UL,0x04000000UL,0x08000000UL];
        int[] magic=[49,119,120,51,121,122,50,123,124,52,125,126,174,175,176,177,178,179];
        var saved=new HashSet<int>([0,..itemIds,..magic]);
        var known=new HashSet<int>([..saved,..limits]);
        check(ShortcutCatalog.Count==4 && ShortcutCatalog.Items.Count==7 && ShortcutCatalog.Limits.Count==4 &&
            ShortcutCatalog.Choices.Count==26 && ShortcutCatalog.All.Count==30 &&
            saved.SetEquals(ShortcutCatalog.Choices.Select(x=>x.Command)) &&
            known.SetEquals(ShortcutCatalog.All.Select(x=>x.Command)),
            "Shortcut catalog: 26 distinct assignments and four read-only Limit commands");
        var empty=ShortcutCatalog.Empty;
        check(empty is { Command:0, Kind:ShortcutKind.Empty, Item:0, Family:-1, Level:0, Cost:0, Spell:null } &&
            empty.Name(true)=="Leer" && empty.Name(false)=="Empty" && ShortcutCatalog.ByCommand(0)==empty &&
            ShortcutCatalog.IsAssignable(0),"Shortcut catalog: command zero clears any slot");

        bool items=true;
        for(int i=0;i<7;++i)
        {
            var row=ShortcutCatalog.ByItem(i+1);
            items &= row==ShortcutCatalog.Items[i] && row==ShortcutCatalog.ByCommand(itemIds[i]) &&
                row is { Kind:ShortcutKind.Item, Spell:null, Cost:0, Family:-1, Level:0 } &&
                row.Item==i+1 && row.Command==itemIds[i] && row.Name(true)==itemDe[i] && row.Name(false)==itemEn[i];
        }
        check(items && ShortcutCatalog.Find(554)==null && ShortcutCatalog.ByItem(4).Command==22,
            "Shortcut catalog: seven bilingual item commands and regular Elixir only");
        bool spells=true;
        for(int i=0;i<18;++i)
        {
            var row=ShortcutCatalog.ByCommand(magic[i]);
            var spell=MagicCatalog.Get(i/3,i%3+1);
            spells &= row.Kind==ShortcutKind.Magic && ReferenceEquals(row.Spell,spell) &&
                row.Family==i/3 && row.Level==i%3+1 && row.Item==spell.Item && row.Cost==spell.Cost &&
                row.Name(false)==spell.Name(false) && row.Name(true)==spell.Name(true);
        }
        check(spells && ShortcutCatalog.ByCommand(126).Spell is { Special:true },
            "Shortcut catalog: all 18 active spell levels reference the original magic catalog");
        bool order=true;
        for(int i=0;i<4;++i)
        {
            var limit=ShortcutCatalog.Limit(i);
            order &= limit==ShortcutCatalog.Limits[i] && limit==ShortcutCatalog.ByCommand(limits[i]) &&
                limit is { Kind:ShortcutKind.Limit, Item:0, Spell:null, Family:-1, Level:0 } &&
                limit.Command==limits[i] && limit.Cost==cost[i] && limit.Name(true)==limitDe[i] &&
                limit.Name(false)==limitEn[i] && ShortcutCatalog.Mask(i)==masks[i] &&
                ShortcutCatalog.SlotName(i,true)=="Platz "+(i+1) && ShortcutCatalog.SlotName(i,false)=="Slot "+(i+1);
        }
        check(order,"Shortcut catalog: PE command order, 64-bit masks, bilingual names and base costs");

        bool mapping=true;
        for(int slot=0;slot<4;++slot)
        foreach(int id in saved)
        foreach(bool limit in new[] {false,true})
        {
            var actual=ShortcutCatalog.Effective(slot,id,limit);
            int expected=limit && !itemIds.Contains(id) ? limits[slot] : id;
            mapping &= actual.Command==expected && actual==ShortcutCatalog.Find(expected) &&
                ShortcutCatalog.ByCommand(id).Command==id;
        }
        check(mapping,"Shortcut catalog: 208 slot previews, including empty replacement and item preservation");

        bool lookup=true;
        for(int id=0;id<=ushort.MaxValue;++id)
            lookup &= ShortcutCatalog.IsAssignable(id)==saved.Contains(id) &&
                (ShortcutCatalog.Find(id)?.Command==id)==known.Contains(id);
        check(lookup,"Shortcut catalog: fail closed for every unsupported 16-bit command");
        bool invalid=true;
        foreach(int i in new[] {int.MinValue,-1,4,5,int.MaxValue})
            invalid &= Rejected(()=>ShortcutCatalog.Limit(i)) && Rejected(()=>ShortcutCatalog.Mask(i)) &&
                Rejected(()=>ShortcutCatalog.SlotName(i,true)) && Rejected(()=>ShortcutCatalog.Effective(i,23,true)) &&
                Rejected(()=>ShortcutCatalog.Effective(i,0,false));
        foreach(int item in new[] {int.MinValue,-1,0,8,21,24,87,88,int.MaxValue})
            invalid &= Rejected(()=>ShortcutCatalog.ByItem(item));
        foreach(int command in new[] {int.MinValue,-1,1,2,3,554,707,65536,int.MaxValue})
            invalid &= Rejected(()=>ShortcutCatalog.ByCommand(command)) && !ShortcutCatalog.IsAssignable(command) &&
                ShortcutCatalog.Find(command)==null && Rejected(()=>ShortcutCatalog.Effective(0,command,true));
        foreach(int command in limits)
            invalid &= Rejected(()=>ShortcutCatalog.Effective(0,command,true)) &&
                Rejected(()=>ShortcutCatalog.Effective(3,command,false));
        check(invalid,"Shortcut catalog: reject invalid indices, items, menu commands and saved Limit entries");
    }
}
