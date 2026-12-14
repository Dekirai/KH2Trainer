// Generated from KH2 Steam archives by docs/research/magic-data-20261212/verify.ps1.
namespace KH2Trainer.Core;

public sealed record MagicVariant(int World, string FileName, int GroundMotion, int FinishMotion, int AirMotion)
{
    public bool HasFinisher => FinishMotion != ushort.MaxValue;
}

public sealed record MagicSpell(
    int Family, int Level, int Item, int Slot, int Command, int Cost, int Message,
    string En, string De, string ItemEn, string ItemDe, MagicVariant Standard, MagicVariant PrideLands)
{
    public bool Special => Cost == byte.MaxValue;
    public string Name(bool de) => de ? De : En;
    public string ItemName(bool de) => de ? ItemDe : ItemEn;
    public MagicVariant Variant(int world) => world == 10 ? PrideLands : Standard;
    public string CostLabel(bool de) => Special ? (de ? "Alle MP" : "All MP")
        : Cost.ToString(System.Globalization.CultureInfo.InvariantCulture) + " MP";
}

public static class MagicCatalog
{
    public static IReadOnlyList<MagicSpell> All { get; } = Array.AsReadOnly<MagicSpell>([
        new(0, 1, 21, 20, 49, 12, 34056, "Fire", "Feuer", "Fire Element", "Feuer-Element",
            new(0, "magic/FIRE_1.mag", 56, 57, 58), new(10, "magic/FIRE_1lk.mag", 56, 56, 56)),
        new(0, 2, 21, 20, 119, 12, 34057, "Fira", "Feura", "Fire Element", "Feuer-Element",
            new(0, "magic/FIRE_2.mag", 56, 57, 58), new(10, "magic/FIRE_2lk.mag", 56, 56, 56)),
        new(0, 3, 21, 20, 120, 12, 34058, "Firaga", "Feuga", "Fire Element", "Feuer-Element",
            new(0, "magic/FIRE_3.mag", 56, 57, 58), new(10, "magic/FIRE_3lk.mag", 56, 56, 56)),
        new(1, 1, 22, 21, 51, 15, 34062, "Blizzard", "Eis", "Blizzard Element", "Eis-Element",
            new(0, "magic/BLIZZARD_1.mag", 59, 60, 61), new(10, "magic/BLIZZARD_1lk.mag", 59, 59, 59)),
        new(1, 2, 22, 21, 121, 15, 34063, "Blizzara", "Eisra", "Blizzard Element", "Eis-Element",
            new(0, "magic/BLIZZARD_2.mag", 59, 60, 61), new(10, "magic/BLIZZARD_2lk.mag", 59, 59, 59)),
        new(1, 3, 22, 21, 122, 15, 34064, "Blizzaga", "Eisga", "Blizzard Element", "Eis-Element",
            new(0, "magic/BLIZZARD_3.mag", 59, 60, 61), new(10, "magic/BLIZZARD_3lk.mag", 59, 59, 59)),
        new(2, 1, 23, 22, 50, 18, 34059, "Thunder", "Blitz", "Thunder Element", "Blitz-Element",
            new(0, "magic/THUNDER_1.mag", 62, 63, 64), new(10, "magic/THUNDER_1lk.mag", 62, 62, 62)),
        new(2, 2, 23, 22, 123, 18, 34060, "Thundara", "Blitzra", "Thunder Element", "Blitz-Element",
            new(0, "magic/THUNDER_2.mag", 62, 63, 64), new(10, "magic/THUNDER_2lk.mag", 62, 62, 62)),
        new(2, 3, 23, 22, 124, 18, 34061, "Thundaga", "Blitzga", "Thunder Element", "Blitz-Element",
            new(0, "magic/THUNDER_3.mag", 62, 63, 64), new(10, "magic/THUNDER_3lk.mag", 62, 62, 62)),
        new(3, 1, 24, 23, 52, 255, 34065, "Cure", "Vita", "Cure Element", "Vita-Element",
            new(0, "magic/CURE_1.mag", 65, 65535, 67), new(10, "magic/CURE_1lk.mag", 65, 65535, 65)),
        new(3, 2, 24, 23, 125, 255, 34066, "Cura", "Vitra", "Cure Element", "Vita-Element",
            new(0, "magic/CURE_2.mag", 65, 65535, 67), new(10, "magic/CURE_2lk.mag", 65, 65535, 65)),
        new(3, 3, 24, 23, 126, 255, 34067, "Curaga", "Vigra", "Cure Element", "Vita-Element",
            new(0, "magic/CURE_3.mag", 65, 65535, 67), new(10, "magic/CURE_3lk.mag", 65, 65535, 65)),
        new(4, 1, 87, 79, 174, 30, 34068, "Magnet", "Magnet", "Magnet Element", "Magnet-Element",
            new(0, "magic/MAGNET_1.mag", 68, 65535, 70), new(10, "magic/MAGNET_1lk.mag", 68, 65535, 68)),
        new(4, 2, 87, 79, 175, 30, 34069, "Magnera", "Magnera", "Magnet Element", "Magnet-Element",
            new(0, "magic/MAGNET_2.mag", 68, 65535, 70), new(10, "magic/MAGNET_2lk.mag", 68, 65535, 68)),
        new(4, 3, 87, 79, 176, 30, 34070, "Magnega", "Magnega", "Magnet Element", "Magnet-Element",
            new(0, "magic/MAGNET_3.mag", 68, 65535, 70), new(10, "magic/MAGNET_3lk.mag", 68, 65535, 68)),
        new(5, 1, 88, 80, 177, 10, 34071, "Reflect", "Reflek", "Reflect Element", "Reflekt-Element",
            new(0, "magic/REFLECT_1.mag", 71, 72, 73), new(10, "magic/REFLECT_1lk.mag", 71, 71, 71)),
        new(5, 2, 88, 80, 178, 10, 34072, "Reflera", "Reflera", "Reflect Element", "Reflekt-Element",
            new(0, "magic/REFLECT_2.mag", 71, 72, 73), new(10, "magic/REFLECT_2lk.mag", 71, 71, 71)),
        new(5, 3, 88, 80, 179, 10, 34073, "Reflega", "Reflega", "Reflect Element", "Reflekt-Element",
            new(0, "magic/REFLECT_3.mag", 71, 72, 73), new(10, "magic/REFLECT_3lk.mag", 71, 71, 71)),
    ]);

    public static MagicSpell Get(int family, int level)
    {
        if (family is < 0 or > 5) throw new ArgumentOutOfRangeException(nameof(family));
        if (level is < 1 or > 3) throw new ArgumentOutOfRangeException(nameof(level));
        return All[3 * family + level - 1];
    }

    public static MagicSpell? Find(int command) => All.FirstOrDefault(x => x.Command == command);
    public static MagicSpell ByCommand(int command) => Find(command) ?? throw new ArgumentOutOfRangeException(nameof(command));

    public static string Menu(bool de) => de ? "Magie" : "Magic";
    public static string PrideLands(bool de) => de ? "Das Geweihte Land" : "Pride Lands";
    public static string Charge(bool enabled, bool de) => enabled
        ? (de ? "MP aufladen" : "MP Charge")
        : (de ? "MP nicht aufladen" : "Don't MP Charge");
}
