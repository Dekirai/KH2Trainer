using System.Text.Json;

namespace KH2Trainer.Core;

/// <summary>Regular levels are recomputed from BTLV bits. Neither a level nor a chest is an access check.</summary>
public static class WorldLevels
{
    public const int Slot = 1015, MaxGap = 5;
    internal const uint Mask = 0x1ffdff;
    private sealed record Row(int Bit, int[] Values);
    private sealed record Area(int World, string Key);
    private sealed record Tables(Row[] Rows, int[] BaseXp, Area[] Places);
    private static readonly Tables Data = Load();
    public static IReadOnlyList<SourceRoom> Places { get; } = Array.AsReadOnly(
        Data.Places.OrderBy(p => p.World).Select(p => MaterialSources.Place(p.Key)).ToArray());

    private static Tables Load()
    {
        using var stream = typeof(WorldLevels).Assembly.GetManifestResourceStream("KH2Trainer.Core.WorldLevels.json")
            ?? throw new InvalidDataException("Missing world level tables.");
        var data = JsonSerializer.Deserialize<Tables>(stream);
        if (data is not { Rows.Length: 20, BaseXp.Length: 99, Places.Length: 13 } ||
            !data.Rows.Select(r => r.Bit).SequenceEqual(Enumerable.Range(0, 21).Except([9])) ||
            data.Rows.Any(r => r.Values.Length != 19 || r.Values.Any(v => v is < 0 or > 99)) ||
            data.BaseXp[0] != 4 || data.BaseXp[48] != 381 || data.BaseXp.Skip(49).Any(x => x != 400) ||
            !data.Places.Select(p => p.World).Order().SequenceEqual([2,4,5,6,7,8,10,12,13,14,16,17,18]) ||
            data.Places.Any(p => MaterialSources.Place(p.Key).World != p.World))
            throw new InvalidDataException("Invalid world level tables.");
        return data;
    }

    public static int BaseXp(int level) => level is >= 1 and <= 99
        ? Data.BaseXp[level - 1] : throw new ArgumentOutOfRangeException(nameof(level));

    internal static int Sum(uint flags, int world)
    {
        int value = 0;
        foreach (var row in Data.Rows)
            if ((flags & (1u << row.Bit)) != 0) value += row.Values[world];
        // Retail column sums never exceed 207, so the native byte never wraps.
        return value;
    }

    public static string Tip(SourceRoom place, int level, bool de)
    {
        string area = place.Location(de);
        return de ? $"{area} · Kampfstufe {level} · Zugang und Gegner hängen von der Story ab."
                  : $"{area} · Battle level {level} · Access and enemies depend on story progress.";
    }
}

public sealed record WorldLevelRow(SourceRoom Place, int RawLevel, bool Current, bool OpenedChest)
{
    public int Level => Math.Max(1, RawLevel);
    public int BaseXp => WorldLevels.BaseXp(Level);
    public string Tip(bool de) => WorldLevels.Tip(Place, Level, de);
}

/// <summary>One coherent, fresh bridge observation. A missing original chest table only removes chest evidence.</summary>
public sealed record WorldLevelField
{
    public int World { get; }
    public int Room { get; }
    public int Active { get; }
    public bool Fixed { get; }
    public int? Sora { get; }
    private readonly uint flags;
    private readonly MaterialChestFlags? chests;
    private WorldLevelField(int world, int room, int active, bool fixedLevel, uint flags, int? sora, MaterialChestFlags? chests)
    {
        World = world; Room = room; Active = active; Fixed = fixedLevel; Sora = sora;
        this.flags = flags; this.chests = chests;
    }
    public int Regular => Math.Max(1, WorldLevels.Sum(flags, World));
    public bool CombatWorld => WorldLevels.Places.Any(p => p.World == World);

    public static WorldLevelField? FromSnapshot(TrainerSnapshot frame, uint now)
    {
        bool Read(int slot) => frame.Supports(slot) && frame.HasValue(slot);
        var game = GameplayState.FromSnapshot(frame, now);
        if (frame.ProtocolVersion != BridgeProtocol.Version || !frame.SceneReady || !game.Known ||
            game.Role is not (PlayerRole.Sora or PlayerRole.Roxas) ||
            (game.Blockers & (GameplayBlockers.Unknown | GameplayBlockers.Loading | GameplayBlockers.Transition |
                              GameplayBlockers.Dead | GameplayBlockers.NoPlayer)) != 0 ||
            !Read(WorldLevels.Slot) || !Read(66) || !Read(67)) return null;
        double number = frame.Values[WorldLevels.Slot];
        if (!double.IsInteger(number) || number < 0 || number >= (1UL << 40)) return null;
        ulong value = (ulong)number;
        uint flags = (uint)(value & 0x1fffff);
        int level = (int)(value >> 21 & 127), world = (int)(value >> 29 & 31), room = (int)(value >> 34);
        bool fixedLevel = (value & (1UL << 28)) != 0;
        if ((flags & ~WorldLevels.Mask) != 0 || level is < 1 or > 99 || world is < 2 or 3 or 15 or > 18 ||
            frame.Values[66] != world || frame.Values[67] != room) return null;
        foreach (var p in WorldLevels.Places)
            if (WorldLevels.Sum(flags, p.World) > 99) return null;
        var sora = SoraProgress.FromSnapshot(frame, now);
        var evidence = MaterialField.FromSnapshot(frame, now, chestsOnly: true);
        return new(world, room, level, fixedLevel, flags, sora?.Level, evidence.Chests);
    }

    public IEnumerable<WorldLevelRow> Compare()
    {
        foreach (var p in WorldLevels.Places)
        {
            bool opened = chests is {} observed && MaterialChestChecklist.Rooms(p.World).Any(room => room.Opened(observed) > 0);
            yield return new(p, WorldLevels.Sum(flags, p.World), p.World == World, opened);
        }
    }

    public WorldLevelRow? Nearest()
    {
        if (Sora is not int level || level >= 99 || !CombatWorld) return null;
        // An unopened chest does not mean a world is locked. No evidence simply removes it from the suggestion list.
        return Compare().Where(r => r.RawLevel > 0 && Math.Abs(r.Level - level) <= WorldLevels.MaxGap &&
                (r.Current ? !Fixed && r.Level == Active : r.OpenedChest))
            .OrderBy(r => Math.Abs(r.Level - level)).ThenByDescending(r => r.Current)
            .ThenBy(r => r.Level).ThenBy(r => r.Place.World).FirstOrDefault();
    }
}
