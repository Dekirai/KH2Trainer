namespace KH2Trainer.Core;

public enum ShortcutKind { Empty, Item, Magic, Limit }

/// <summary>Original command and menu text. Cost is a CMD field, not a promise of the current debit.</summary>
public sealed record ShortcutEntry(int Command, ShortcutKind Kind, int Item, int Cost, string En, string De, MagicSpell? Spell=null)
{
    public int Family => Spell?.Family ?? -1;
    public int Level => Spell?.Level ?? 0;
    public string Name(bool de) => de ? De : En;
}

/// <summary>Zero-based slots. Limit commands replace a saved non-item only in the active shortcut list.</summary>
public static class ShortcutCatalog
{
    public const int Count = 4;
    public static ShortcutEntry Empty { get; } = new(0, ShortcutKind.Empty, 0, 0, "Empty", "Leer");

    // 03system.bin/item, type 0, in item-ID order. Command 554 is not the regular Elixir binding.
    public static IReadOnlyList<ShortcutEntry> Items { get; } = Array.AsReadOnly<ShortcutEntry>([
        new(23, ShortcutKind.Item, 1, 0, "Potion", "Potion"),
        new(20, ShortcutKind.Item, 2, 0, "Hi-Potion", "Hi-Potion"),
        new(21, ShortcutKind.Item, 3, 0, "Ether", "Äther"),
        new(22, ShortcutKind.Item, 4, 0, "Elixir", "Elixier"),
        new(242, ShortcutKind.Item, 5, 0, "Mega-Potion", "Mega-Potion"),
        new(243, ShortcutKind.Item, 6, 0, "Mega-Ether", "Mega-Äther"),
        new(244, ShortcutKind.Item, 7, 0, "Megalixir", "Final-Elixier"),
    ]);

    // RVA 5C9678, 4 x u16 in slot order.
    public static IReadOnlyList<ShortcutEntry> Limits { get; } = Array.AsReadOnly<ShortcutEntry>([
        new(698, ShortcutKind.Limit, 0, 60, "Sonic Rave", "Limitklatsche"),
        new(701, ShortcutKind.Limit, 0, 75, "Last Arcanum", "Amok-Arkana"),
        new(704, ShortcutKind.Limit, 0, 65, "Strike Raid", "Tontaube"),
        new(683, ShortcutKind.Limit, 0, 80, "Infinity", "Ragnarök"),
    ]);

    // A caller must still check the player's current learned level and available equipment.
    public static IReadOnlyList<ShortcutEntry> Choices { get; } = Array.AsReadOnly<ShortcutEntry>([
        Empty, ..Items, ..MagicCatalog.All.Select(s => new ShortcutEntry(
            s.Command, ShortcutKind.Magic, s.Item, s.Cost, s.En, s.De, s))
    ]);
    public static IReadOnlyList<ShortcutEntry> All { get; } = Array.AsReadOnly<ShortcutEntry>([..Choices, ..Limits]);
    private static readonly Dictionary<int,ShortcutEntry> Lookup = All.ToDictionary(x => x.Command);

    public static ShortcutEntry? Find(int command) => Lookup.GetValueOrDefault(command);
    public static ShortcutEntry ByCommand(int command) => Find(command) ?? throw new ArgumentOutOfRangeException(nameof(command));
    public static ShortcutEntry ByItem(int item) => item is >=1 and <=7 ? Items[item-1] : throw new ArgumentOutOfRangeException(nameof(item));
    public static bool IsAssignable(int command) => Find(command) is { Kind: not ShortcutKind.Limit };
    private static int Index(int index) => (uint)index < Count ? index : throw new ArgumentOutOfRangeException(nameof(index));
    public static ShortcutEntry Limit(int index) => Limits[Index(index)];

    // RVA 5C4EE0, 4 x u64. These are logical input masks, independent of the physical button mapping.
    public static ulong Mask(int index) => 1UL << (24 + Index(index));
    public static string SlotName(int index, bool de) => (de ? "Platz " : "Slot ") + (Index(index)+1);

    public static ShortcutEntry Effective(int index, int command, bool limitForm)
    {
        Index(index);
        var saved=ByCommand(command);
        if (saved.Kind == ShortcutKind.Limit) throw new ArgumentOutOfRangeException(nameof(command));
        return limitForm && saved.Kind != ShortcutKind.Item ? Limits[index] : saved;
    }
}
