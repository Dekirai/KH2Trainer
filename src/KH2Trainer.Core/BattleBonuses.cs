using System.Text.Json;

namespace KH2Trainer.Core;

public sealed record BonusItem(int Id, string En, string De);

public sealed record BattleReward(int Id, int Character, int MaxHp, int MaxMp, int CriticalMaxHp, int CriticalMaxMp,
    int Drive, int ItemSlots, int AccessorySlots, int ArmorSlots, BonusItem[] Items)
{
    public string Recipient(bool german) => Character switch
    {
        1 => "Sora", 2 => "Donald", 3 => "Goofy", 5 => "Auron", 6 => "Mulan", 7 => "Aladdin",
        8 => "Jack Sparrow", 9 => german ? "Biest" : "Beast", 10 => "Jack Skellington",
        11 => "Simba", 12 => "Tron", 13 => "Riku", 14 => "Roxas", 15 => "Ping",
        _ => throw new InvalidDataException("Unknown battle bonus recipient.")
    };

    public string Description(bool critical, bool german)
    {
        var parts = Items.Select(i => german ? i.De : i.En).ToList();
        void Stat(int amount, string label)
        {
            if (amount > 0) parts.Add($"{label} +{amount}");
        }
        Stat(critical ? CriticalMaxHp : MaxHp, german ? "Max. HP" : "Max HP");
        Stat(critical ? CriticalMaxMp : MaxMp, german ? "Max. MP" : "Max MP");
        if (Drive > 0) parts.Add(german ? $"Drive +{Drive} (bis 9)" : $"Drive +{Drive} (cap 9)");
        Stat(ItemSlots, german ? "Itemplätze" : "Item slots");
        Stat(AccessorySlots, german ? "Accessoireplätze" : "Accessory slots");
        Stat(ArmorSlots, german ? "Rüstungsplätze" : "Armor slots");
        return $"{Recipient(german)} · {string.Join(", ", parts)}";
    }
}

public sealed record BattleMission(string Archive, int Mission, int Bonus, string En, string De, string RoomEn, string RoomDe)
{
    public int World => Archive[..2] switch
    {
        "TT" => 2, "HB" => 4, "BB" => 5, "HE" => 6, "AL" => 7, "MU" => 8, "LK" => 10,
        "DC" => 12, "WI" => 13, "NM" => 14, "CA" => 16, "TR" => 17, "EH" => 18,
        _ => throw new InvalidDataException("Unmapped battle world.")
    };
    public string Name(bool german) => german ? De : En;
    public IEnumerable<BattleReward> Rewards => BattleBonuses.ForBonus(Bonus);
    public string Hint(bool critical, bool german)
    {
        var protagonist = Rewards.Single(r => r.Character is 1 or 14);
        return $"{Name(german)} · {protagonist.Description(critical, german)}";
    }
}

public static class BattleBonuses
{
    private sealed record Source(BattleMission[] Missions, BattleReward[] Rows);
    private static readonly Source Data = Load();
    private static readonly ILookup<int, BattleReward> Rows = Data.Rows.ToLookup(r => r.Id);
    private static readonly Dictionary<int, BattleMission> ById = Data.Missions.ToDictionary(m => m.Mission);
    public static IReadOnlyList<BattleMission> Missions => Data.Missions;
    public static BattleMission? Find(int id) => ById.GetValueOrDefault(id);
    internal static IEnumerable<BattleReward> ForBonus(int bonus) => Rows[bonus];

    private static Source Load()
    {
        using var stream = typeof(BattleBonuses).Assembly.GetManifestResourceStream("KH2Trainer.Core.BattleBonuses.json")
            ?? throw new InvalidDataException("Missing battle bonus table.");
        var data = JsonSerializer.Deserialize<Source>(stream, new JsonSerializerOptions { PropertyNameCaseInsensitive = true });
        if (data is not { Missions.Length: 62, Rows.Length: 179 } || data.Missions.Select(m => m.Bonus).Distinct().Count() != 60 ||
            data.Missions.Any(m => m.Mission is <= 0 or > 1023 || m.Bonus is <= 0 or > 73 || m.World <= 0 ||
                data.Rows.Count(r => r.Id == m.Bonus && r.Character is 1 or 14) != 1))
            throw new InvalidDataException("Invalid mission-to-bonus mapping.");
        return data;
    }
}

public readonly record struct BattleBonusField
{
    public const int LowSlot = 1013, HighSlot = 1014;
    private readonly ulong low, high;
    private BattleBonusField(ulong low, ulong high, BattleMission? active)
    {
        this.low = low;
        this.high = high;
        Difficulty = (int)((high >> 26) & 3);
        Active = active;
    }

    public int? Difficulty { get; }
    public BattleMission? Active { get; }
    public bool? Received(BattleMission mission)
    {
        if (Difficulty == null || mission.Bonus is < 1 or > 73) return null;
        return mission.Bonus < 48 ? (low & (1UL << mission.Bonus)) != 0 : (high & (1UL << (mission.Bonus - 48))) != 0;
    }

    public static BattleBonusField FromSnapshot(TrainerSnapshot frame, uint now)
    {
        bool Read(int slot, int bits, out ulong value)
        {
            value = 0;
            if (!frame.Supports(slot) || !frame.HasValue(slot)) return false;
            double n = frame.Values[slot];
            if (!double.IsFinite(n) || n < 0 || n >= (1UL << bits) || n != Math.Truncate(n)) return false;
            value = (ulong)n;
            return true;
        }

        if (frame.ProtocolVersion != BridgeProtocol.Version || !frame.SceneReady || !GameplayState.HasFreshPublication(frame, now)
            || !Read(LowSlot, 48, out var low) || !Read(HighSlot, 45, out var high)) return default;
        int mission = (int)((high >> 28) & 1023), bonus = (int)(high >> 38);
        if (mission == 0 && bonus == 0) return new(low, high, null);
        // Existing mission slots must agree with the twice-sampled descriptor and with the original archive.
        var active = BattleBonuses.Find(mission);
        if (active == null || active.Bonus != bonus || !Read(208, 10, out var liveId) || liveId != (ulong)mission ||
            !Read(209, 3, out var phase) || phase != 1) return default;
        return new(low, high, active);
    }
}
