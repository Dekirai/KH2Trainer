namespace KH2Trainer.Core;

/// <summary>Saved assignments and the corresponding active list. Status is optional during a list rebuild.</summary>
public sealed class ShortcutLoadout
{
    public const string Feature="shortcuts.loadout", Edit="shortcuts.edit", Challenge="shortcuts.challenge", Owned="shortcuts.owned";
    private readonly ulong saved, active, equipment, bag;
    private readonly ulong? statuses;
    public MagicPlanner Magic { get; }
    public int Capacity => (int)(equipment>>28);
    public long EditToken { get; }

    private ShortcutLoadout(MagicPlanner magic, ulong saved, ulong active, ulong equipment, ulong bag, ulong? statuses, long token)
    {
        Magic=magic;
        this.saved=saved;
        this.active=active;
        this.equipment=equipment;
        this.bag=bag;
        this.statuses=statuses;
        EditToken=token;
    }

    private static int Index(int i) => (uint)i<4 ? i : throw new ArgumentOutOfRangeException(nameof(i));
    private static int ItemIndex(int itemId) => itemId is >=1 and <=7 ? itemId-1 : throw new ArgumentOutOfRangeException(nameof(itemId));
    private static int Command(ulong word, int i) => (int)(word>>(10*Index(i)))&1023;
    public ShortcutEntry Saved(int i) => ShortcutCatalog.ByCommand(Command(saved,i));
    public ShortcutEntry Active(int i) => ShortcutCatalog.ByCommand(Command(active,i));
    public int Equipped(int itemId) => (int)(equipment>>(4*ItemIndex(itemId)))&15;
    public int Bag(int itemId) => (int)(bag>>(7*ItemIndex(itemId)))&127;
    public int? Status(int i)
    {
        int shift=8*Index(i);
        return statuses is ulong word ? (int)(word>>shift)&255 : null;
    }
    public bool Usable(int i)
    {
        if (Status(i) is not (>=0 and <4)) return false;
        var entry=Active(i);
        return entry.Command!=0 && (entry.Kind!=ShortcutKind.Item || Equipped(entry.Item)>0);
    }
    public bool CanLock => Usable(0) || Usable(1) || Usable(2) || Usable(3);
    public IEnumerable<int> Pairs
    {
        get
        {
            for (int a=0;a<3;++a)
                if (Usable(a))
                    for (int b=a+1;b<4;++b)
                        if (Usable(b) && Command(active,a)!=Command(active,b)) yield return 4*a+b;
        }
    }

    public bool CanAssign(int command) => ShortcutCatalog.Find(command) switch
    {
        { Kind:ShortcutKind.Empty } => true,
        { Kind:ShortcutKind.Item } item => Equipped(item.Item)>0,
        { Kind:ShortcutKind.Magic } spell => Magic.Level(spell.Family)==spell.Level,
        _ => false
    };

    public string Tip(bool de) => string.Join(" · ", Enumerable.Range(0,4).Select(i=>$"{i+1} {Active(i).Name(de)}"));

    public static ShortcutLoadout? FromSnapshot(TrainerSnapshot frame, uint now)
    {
        if (MagicPlanner.FromSnapshot(frame,now) is not { } magic ||
            !ShortcutFields.Read(frame,667,(1UL<<40)-1,out var saved) ||
            !ShortcutFields.Read(frame,668,(1UL<<40)-1,out var active) ||
            !ShortcutFields.Read(frame,669,uint.MaxValue,out var equipment) ||
            !ShortcutFields.Read(frame,670,(1UL<<49)-1,out var bag)) return null;

        ulong? statuses=null;
        if (frame.HasValue(671))
        {
            if (!ShortcutFields.Read(frame,671,uint.MaxValue,out var value)) return null;
            statuses=value;
        }
        bool writable=statuses.HasValue && !magic.Roxas && magic.Form==0 && !magic.MapBlocked &&
            GameplayState.FromSnapshot(frame,now).IsControllable &&
            (!frame.HasValue(674) || ShortcutRoundSnapshot.FromSnapshot(frame,now) is { Available:true, Mode:ShortcutMode.Off });
        var result=new ShortcutLoadout(magic,saved,active,equipment,bag,statuses,
            writable ? ShortcutFields.Ticket(frame,673) : 0);
        if (result.Capacity>8) return null;
        int equipped=0;
        for (int id=1;id<=7;++id)
        {
            if (result.Bag(id)>99) return null;
            equipped+=result.Equipped(id);
        }
        if (equipped>result.Capacity) return null;
        for (int i=0;i<4;++i)
        {
            int id=Command(saved,i);
            if (!ShortcutCatalog.IsAssignable(id)) return null;
            var entry=result.Saved(i);
            if (entry.Kind==ShortcutKind.Magic && !result.CanAssign(id)) return null;
            var effective=ShortcutCatalog.Effective(i,id,magic.Form==3);
            if (Command(active,i)!=effective.Command) return null;
            if (result.Status(i) is not int status) continue;
            if (status>6 || (effective.Command==0 && status!=5)) return null;
            // Group consumables can enter the target submenu even with no equipped copy.
            if (effective.Kind==ShortcutKind.Item && result.Equipped(effective.Item)==0 &&
                (effective.Item<=4 ? status!=6 : status is not (1 or 5 or 6))) return null;
        }
        return result;
    }
}
