using System.Text.Json;

namespace KH2Trainer.Core;

public sealed record SourceMaterial(int Id, string En, string De, int StockIndex)
{
    public string Name(bool german) => german ? De : En;
}
public sealed record SourceRoom(string Key, int World, int Room, string En, string De)
{
    public string Name(bool german) => german ? De : En;
    public string Location(bool german) => TreasureHints.WorldName(World, german) + " · " + Name(german);
}
public sealed record SourceChest(int Id, int OpenedBit, int Item, string RoomKey);
public sealed record EnemyMaterial(int Item, int[] Rates, string En, string De, string ConditionEn, string ConditionDe, string[] Rooms)
{
    public string Enemy(bool german) => german ? De : En;
    public string Condition(bool german) => german ? ConditionDe : ConditionEn;
    public string BaseRates(bool german) => string.Join(" + ", Rates.Select(rate => rate + (german ? " %" : "%")));
}
public sealed record SourceIngredient(int Id, int Count);
public sealed record SourceRecipe(int Item, int Base, int Rank, bool Upgraded, SourceIngredient[] Ingredients);
public sealed record MaterialTables(SourceMaterial[] Materials, SourceRoom[] Rooms, SourceChest[] Chests, EnemyMaterial[] Drops, SourceMaterial[] Equipment, SourceRecipe[] Recipes);
public sealed record MaterialSourceLine(string Kind, string Name, string Detail);
public enum MaterialSourceKind { All, Enemy, Chest, Merchant, Minigame, Synthesis }
public sealed record MaterialHunt(SourceMaterial Material, EnemyMaterial Enemy, SourceRoom Room, int Stock, PartyDropOdds Odds = default)
{
    public string Hint(bool german)
    {
        string place = Room.Location(german);
        string rate = german ? Enemy.BaseRates(true) + " Basis" : Enemy.BaseRates(false) + " base";
        rate = Odds.Describe(rate, Enemy.Rates, german);
        string condition = Enemy.Condition(german);
        string heading = german ? $"Mogry-Lager {Stock}× {Material.De}" : $"Workshop: {Stock}× {Material.En}";
        return $"{heading} · {Enemy.Enemy(german)} ({rate}) · {place}" +
            (condition.Length == 0 ? "" : " · " + condition);
    }
}

public sealed record RareGearHunt(SourceMaterial Item, EnemyMaterial Enemy, SourceRoom Room, PartyDropOdds Odds = default)
{
    public string Hint(bool german)
    {
        string rate = german ? $"{Enemy.BaseRates(true)} Basis" : $"{Enemy.BaseRates(false)} base";
        rate = Odds.Describe(rate, Enemy.Rates, german);
        return $"{Item.Name(german)} · {Enemy.Enemy(german)} ({rate}) · {Room.Location(german)}";
    }
}

public readonly record struct MaterialChestFlags(ulong First, ulong Second, ulong Third, ulong Fourth)
{
    public bool Open(int index)
    {
        ulong word = (index / 40) switch { 0 => First, 1 => Second, 2 => Third, 3 => Fourth, _ => throw new ArgumentOutOfRangeException(nameof(index)) };
        return (word & (1UL << (index % 40))) != 0;
    }
}

public sealed class MaterialField
{
    private readonly TrainerSnapshot? frame;
    public static readonly MaterialField Offline = new(null);
    public int? World { get; }
    public int? Room { get; }
    public MaterialChestFlags? Chests { get; }
    public ulong? Shops { get; }
    public uint? RegisteredRecipes { get; }
    public bool HasWarehouse { get; }
    public PartyDropOdds DropOdds { get; }
    public int? Stock(SourceMaterial item)
    {
        if (!HasWarehouse || frame == null || item.StockIndex is < 0 or >= 60) return null;
        ulong packed = (ulong)frame.Values[308 + item.StockIndex / 5];
        return (int)((packed >> (10 * (item.StockIndex % 5))) & 1023);
    }

    private MaterialField(TrainerSnapshot? snapshot, bool chestsOnly = false)
    {
        if (snapshot == null) return;
        frame = snapshot;
        if (Read(66, 18, out var world) && Read(67, 63, out var room)) { World = (int)world; Room = (int)room; }
        const ulong max = (1UL << 40) - 1;
        if (Read(367, max, out var a) && Read(374, max, out var b) && Read(375, max, out var c) && Read(419, max, out var d))
            Chests = new(a, b, c, d);
        if (chestsOnly) return;
        DropOdds = PartyDropOdds.Read(snapshot);
        if (Read(MerchantGuide.StatusSlot, (1UL << 45) - 1, out var shops)) Shops = shops;
        if (!Read(307, max, out var workshop)) return;
        RegisteredRecipes = (uint)(workshop >> 10);
        for (int i = 0; i < 12; i++)
        {
            if (!Read(308 + i, (1UL << 50) - 1, out var word)) return;
            for (int n = 0; n < 5; n++) if (((word >> (10 * n)) & 1023) > 999) return;
        }
        HasWarehouse = true;
    }

    private bool Read(int slot, ulong maximum, out ulong value)
    {
        value = 0;
        if (frame == null || !frame.Supports(slot) || !frame.HasValue(slot)) return false;
        double number = frame.Values[slot];
        if (!double.IsFinite(number) || number < 0 || number > maximum || number != Math.Truncate(number)) return false;
        value = (ulong)number;
        return true;
    }
    public static MaterialField FromSnapshot(TrainerSnapshot snapshot, uint now, bool chestsOnly = false) =>
        snapshot.ProtocolVersion == BridgeProtocol.Version && snapshot.SceneReady && GameplayState.HasFreshPublication(snapshot, now)
            ? new(snapshot, chestsOnly) : Offline;
}

public static class MaterialSources
{
    private static readonly MaterialTables Tables = Load();
    private static readonly Dictionary<string, SourceRoom> Rooms = Tables.Rooms.ToDictionary(r => r.Key);
    public static IReadOnlyList<SourceMaterial> SearchItems { get; } = Tables.Materials.Concat(Tables.Equipment).ToArray();
    private static readonly Dictionary<int, SourceMaterial> Items = SearchItems.ToDictionary(m => m.Id);
    private static readonly Dictionary<int, int> ChestIndices = Tables.Chests.Select((c, i) => (c.OpenedBit, i)).ToDictionary(x => x.OpenedBit, x => x.i);
    public static IReadOnlyList<SourceMaterial> Materials => Tables.Materials;
    public static IReadOnlyList<SourceChest> Chests => Tables.Chests;
    public static IReadOnlyList<EnemyMaterial> Drops => Tables.Drops;
    internal static SourceRoom Place(string key) => Rooms[key];

    private static MaterialTables Load()
    {
        using var stream = typeof(MaterialSources).Assembly.GetManifestResourceStream("KH2Trainer.Core.MaterialSources.json")
            ?? throw new InvalidDataException("Missing material sources.");
        var data = JsonSerializer.Deserialize<MaterialTables>(stream) ?? throw new InvalidDataException("Invalid material sources.");
        var materials = data.Materials.Select(m => m.Id).ToHashSet();
        var rooms = data.Rooms.Select(r => r.Key).ToHashSet();
        var equipment = data.Equipment.Select(e => e.Id).ToHashSet();
        if (materials.Count != 60 || data.Materials.Length != 60 || !data.Materials.Select(m => m.StockIndex).Order().SequenceEqual(Enumerable.Range(0,60))
            || rooms.Count != data.Rooms.Length || data.Chests.Length != 160 || !data.Chests.Select(c => c.OpenedBit).SequenceEqual(data.Chests.Select(c => c.OpenedBit).Distinct().Order())
            || data.Chests.Any(c => !rooms.Contains(c.RoomKey) || !materials.Contains(c.Item)) || data.Drops.Length == 0
            || equipment.Count != data.Equipment.Length || equipment.Overlaps(materials) || data.Equipment.Any(e => e.StockIndex != -1)
            || data.Recipes.Any(r => !materials.Contains(r.Base) || r.Ingredients.Any(i => !materials.Contains(i.Id) || i.Count < 1))
            || data.Drops.Any(d => !(materials.Contains(d.Item) || equipment.Contains(d.Item)) || d.Rates.Length == 0 || d.Rates.Any(r => r is < 1 or > 100)
                || d.Rooms.Any(r => !rooms.Contains(r)) || string.IsNullOrWhiteSpace(d.En) || string.IsNullOrWhiteSpace(d.De)))
            throw new InvalidDataException("Inconsistent original material sources.");
        return data;
    }

    public static List<MaterialSourceLine> Describe(SourceMaterial material, bool german, MaterialField field,
        bool hideOpened, MaterialSourceKind kind = MaterialSourceKind.All, int? world = null)
    {
        var lines = new List<MaterialSourceLine>();
        bool Include(MaterialSourceKind source) => kind == MaterialSourceKind.All || kind == source;
        int Priority(SourceRoom room) => field.World == room.World ? (field.Room == room.Room ? 0 : 1) : 2;
        if (Include(MaterialSourceKind.Enemy))
        {
            var matches = Tables.Drops.Where(d => d.Item == material.Id).Select(drop => new {
                Drop = drop, Places = drop.Rooms.Select(k => Rooms[k]).Where(r => world == null || r.World == world)
                    .OrderBy(Priority).ThenBy(r => r.World).ThenBy(r => r.Room).ToArray()
            }).Where(x => world == null || x.Places.Length > 0)
              .OrderBy(x => x.Places.Length == 0 ? 3 : Priority(x.Places[0])).ThenBy(x => x.Drop.Enemy(german));
            foreach (var match in matches)
            {
                var drop = match.Drop;
                string locations = string.Join(" · ", match.Places.GroupBy(r => r.World).Select(g =>
                    TreasureHints.WorldName(g.Key, german) + " — " + string.Join(", ", g.Select(r => r.Name(german)).Distinct())));
                string condition = drop.Condition(german);
                string rate = german ? $"Basischance {drop.BaseRates(true)}" : $"Base chance {drop.BaseRates(false)}";
                rate = field.DropOdds.Describe(rate, drop.Rates, german);
                if (condition.Length != 0) rate += " · " + condition;
                lines.Add(new(german ? "Gegner" : "Enemy", drop.Enemy(german) + " · " + rate, locations));
            }
        }
        if (Include(MaterialSourceKind.Chest))
        {
            foreach (var chest in Tables.Chests.Where(c => c.Item == material.Id && (world == null || Rooms[c.RoomKey].World == world))
                .OrderBy(c => Priority(Rooms[c.RoomKey])).ThenBy(c => Rooms[c.RoomKey].World).ThenBy(c => Rooms[c.RoomKey].Room).ThenBy(c => c.Id))
            {
                bool? opened = field.Chests?.Open(ChestIndices[chest.OpenedBit]);
                if (hideOpened && opened == true) continue;
                string state = opened switch { true => german ? "Geöffnet" : "Opened", false => german ? "Ungeöffnet" : "Unopened", _ => german ? "Originalinhalt" : "Original contents" };
                lines.Add(new(german ? "Truhe" : "Chest", Rooms[chest.RoomKey].Location(german), $"{state} · #{chest.Id}"));
            }
        }
        if (Include(MaterialSourceKind.Merchant) && MerchantGuide.Items.FirstOrDefault(i => i.Id == material.Id) is {} shopItem)
        {
            var offers = MerchantGuide.Offers(shopItem).Where(o => world == null || o.Store.Places.Any(p => p.World == world)).ToArray();
            if (offers.Length > 0)
            {
                var visited = field.Shops is ulong flags ? offers.FirstOrDefault(o => MerchantGuide.HasFlag(flags, o.Store.Visit) && o.Available(flags)) : null;
                var offer = visited ?? offers[0];
                string store = german ? offer.Store.De : offer.Store.En;
                string detail;
                if (world is int localWorld)
                {
                    var places = offer.Store.Places.Where(p => p.World == localWorld).Select(p => german ? p.De : p.En).Distinct();
                    detail = $"{store} · {TreasureHints.WorldName(localWorld,german)} · {string.Join(" / ",places)}";
                    if (visited == null && offer.Condition is >= 0)
                    {
                        var condition = MerchantGuide.Condition(offer.Condition.Value);
                        detail += " · " + (german ? condition.De : condition.En);
                    }
                    else if (visited == null && offer.Condition == null)
                    {
                        var donors = offer.Donors.Select(s => german ? s.De : s.En).Distinct();
                        detail += (german ? " · Nach einem Besuch bei " : " · After visiting ") + string.Join(" / ", donors);
                    }
                }
                else
                {
                    detail = visited != null ? store + " · " + MerchantGuide.Location(offer.Store, german) :
                        offer.Condition is >= 0 ? (german ? MerchantGuide.Condition(offer.Condition.Value).De : MerchantGuide.Condition(offer.Condition.Value).En) :
                        german ? "Händlersuche öffnen für die Freischaltung." : "See Merchant item search for availability.";
                }
                lines.Add(new(german ? "Kaufen" : "Shop", german ? $"{shopItem.Buy} Taler" : $"{shopItem.Buy} Munny", detail));
            }
        }
        if (Include(MaterialSourceKind.Minigame)) lines.AddRange(MushroomPrizes.Sources(material.Id, german, world));
        if (Include(MaterialSourceKind.Synthesis) && world == null) lines.AddRange(Crafting(material, german));
        return lines;
    }

    public static IEnumerable<MaterialSourceLine> Crafting(SourceMaterial material, bool german)
    {
        foreach (var recipe in Tables.Recipes.Where(r => r.Item == material.Id))
        {
            string product = Items[recipe.Base].Name(german);
            string name = recipe.Upgraded ? (german ? $"Verbesserte Variante von {product}" : $"Upgraded version of {product}") : product;
            string cost = string.Join(", ", recipe.Ingredients.Select(i => $"{i.Count}× {Items[i.Id].Name(german)}"));
            string detail = german ? "Grundbedarf · " + cost : "Base ingredients · " + cost;
            yield return new(german ? "Synthese" : "Synthesis", name, detail);
        }
    }

    public static IReadOnlyList<RareGearHunt> LocalRareGear(MaterialField field)
    {
        if (field.World == null) return [];
        var candidates = new List<RareGearHunt>();
        foreach (var drop in Tables.Drops)
        {
            var item = Items[drop.Item];
            if (item.StockIndex >= 0 || drop.ConditionEn.Length > 0 || drop.Rates.Any(rate => rate > 5)) continue;
            foreach (var room in drop.Rooms.Select(key => Rooms[key]).Where(room => room.World == field.World))
                candidates.Add(new(item, drop, room, field.DropOdds));
        }
        return candidates.Any(c => c.Room.Room == field.Room)
            ? candidates.Where(c => c.Room.Room == field.Room).ToArray()
            : candidates;
    }

    public static IReadOnlyList<MaterialHunt> LocalHunts(MaterialField field)
    {
        if (!field.HasWarehouse || field.World == null) return [];
        var candidates = new List<MaterialHunt>();
        foreach (var drop in Tables.Drops)
        {
            // A special unit argument must be established for that specific spawn before recommending it.
            if (drop.ConditionEn.Length > 0) continue;
            var material = Items[drop.Item];
            var stock = field.Stock(material);
            if (stock is null or >= 999) continue;
            foreach (var room in drop.Rooms.Select(k => Rooms[k]).Where(r => r.World == field.World))
                candidates.Add(new(material, drop, room, stock.Value, field.DropOdds));
        }
        if (candidates.Count == 0) return [];
        int least = candidates.Min(c => c.Stock);
        var scarce = candidates.Where(c => c.Stock == least).ToArray();
        return scarce.Any(c => c.Room.Room == field.Room) ? scarce.Where(c => c.Room.Room == field.Room).ToArray() : scarce;
    }
}
