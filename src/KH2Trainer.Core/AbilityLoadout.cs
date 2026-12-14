using System.Text.Json;

namespace KH2Trainer.Core;

public sealed record AbilityInfo(int Code, int Id, string En, string De, int Cost, int Class, bool Support)
{
    public string Name(bool de) => de ? De : En;
    public bool CarriesOver => Class == 0;
}

public static class AbilityCatalog
{
    public static IReadOnlyList<AbilityInfo> All { get; } = Load();
    private static readonly Dictionary<int, AbilityInfo> Lookup = All.ToDictionary(row => row.Id);
    public static AbilityInfo ById(int id) => Lookup[id];

    private static IReadOnlyList<AbilityInfo> Load()
    {
        using var stream = typeof(AbilityCatalog).Assembly.GetManifestResourceStream("KH2Trainer.Core.Abilities.json")!;
        var rows = JsonSerializer.Deserialize<AbilityInfo[]>(stream);
        if (rows is not { Length: 171 } || rows.Count(row => row.Support) != 19 ||
            rows.Select((row, i) => row.Code == i + 1 && row.Id is > 0 and < 32768 &&
                row.Class is >= 0 and <= 3 && row.Cost is >= 0 and <= 5 &&
                !string.IsNullOrWhiteSpace(row.En) && !string.IsNullOrWhiteSpace(row.De) &&
                (!row.Support || row.CarriesOver && row.Cost >= 2)).Contains(false))
            throw new InvalidDataException("Invalid ability catalog.");
        return Array.AsReadOnly(rows);
    }
}

public sealed record LearnedAbility(int Index, AbilityInfo Ability, bool Enabled);

/// <summary>Free is the AP balance before enabling this exact learned copy.</summary>
public sealed record SupportOffer(ulong Ticket, int Index, AbilityInfo Ability, int Free)
{
    public double[] Arguments() => [Ticket, Index, Ability.Id];
    public string Tip(bool de) => $"{Ability.Name(de)} · {Ability.Cost} AP · {Free-Ability.Cost} AP {(de ? "frei" : "left")}";
}

/// <summary>Only the 80 regular slots charge AP. Form and equipment grants use separate lists.</summary>
public sealed class AbilityLoadout
{
    public const int Slot = 579, ActionSlot = 596, Capacity = 80;
    public const string Feature = "player.ability_planner", Action = "player.support_activate";
    public int Maximum { get; }
    public int Base { get; }
    public int Boost { get; }
    public int Used { get; }
    public int Free => Math.Max(0, Maximum - Used);
    public bool Roxas { get; }
    public int Form { get; }
    public ulong Ticket { get; }
    public IReadOnlyList<LearnedAbility> Entries { get; }
    public IReadOnlyList<SupportOffer> Offers { get; }
    public int Learned => Entries.Count;
    public int Empty => Capacity - Learned;
    public int Enabled { get; }
    public int Suppressed { get; }
    public SoraProgress? Route { get; }
    public LevelStep? FirstOverflow => Route is { } route
        ? LevelRoutes.Rewards.Where(s => s.Level > route.Level).Skip(Empty).FirstOrDefault() : null;

    private AbilityLoadout(ulong header, ulong ticket, List<LearnedAbility> entries, SoraProgress? route)
    {
        Maximum = (int)(header & 65535);
        Base = (int)((header >> 16) & 65535);
        Used = (int)((header >> 32) & 511);
        int form = (int)((header >> 41) & 7);
        Form = form == 7 ? 10 : form;
        Roxas = (header & (1UL << 44)) != 0;
        Boost = (int)(header >> 45);
        Ticket = ticket;
        Route = route;
        Entries = entries.AsReadOnly();
        Enabled = entries.Count(x => x.Enabled);
        Suppressed = form == 0 ? 0 : entries.Count(x => x.Enabled && !x.Ability.CarriesOver);
        Offers = ticket == 0 ? Array.Empty<SupportOffer>() :
            Array.AsReadOnly(entries.Where(x => !x.Enabled && x.Ability.Support && x.Ability.Cost <= Free)
                .Select(x => new SupportOffer(ticket, x.Index, x.Ability, Free)).ToArray());
    }

    public static string Describe(bool roxas, int used, int maximum, int learned, bool de)
    {
        string suffix = learned == Capacity ? (de ? "voll" : "full") : (de ? "Plätze" : "slots");
        return $"{(roxas ? "Roxas" : "Sora")} · {used}/{maximum} AP · {learned}/80 {suffix}";
    }

    public string Tip(bool de) => Describe(Roxas, Used, Maximum, Learned, de);

    public static AbilityLoadout? FromSnapshot(TrainerSnapshot frame, uint now)
    {
        if (!frame.SceneReady || frame.ProtocolVersion != BridgeProtocol.Version) return null;
        var state = GameplayState.FromSnapshot(frame, now);
        if (!state.Known || state.Role is not (PlayerRole.Sora or PlayerRole.Roxas) ||
            (state.Blockers & (GameplayBlockers.Unknown | GameplayBlockers.NoPlayer | GameplayBlockers.Dead |
                               GameplayBlockers.Loading | GameplayBlockers.Transition)) != 0) return null;
        bool Word(int slot, int bits) => frame.Supports(slot) && frame.HasValue(slot) &&
            frame.Values[slot] >= 0 && frame.Values[slot] < (1UL << bits) && double.IsInteger(frame.Values[slot]);
        if (!Word(Slot, 52)) return null;
        ulong header = (ulong)frame.Values[Slot];
        int form = (int)((header >> 41) & 7);
        bool roxas = (header & (1UL << 44)) != 0;
        if (roxas != (state.Role == PlayerRole.Roxas) || (roxas ? form is not (0 or 7) : form == 7)) return null;
        ulong ticket = state.IsControllable && !roxas && form == 0 && Word(ActionSlot, 52)
            ? (ulong)frame.Values[ActionSlot] : 0;
        var entries = new List<LearnedAbility>(Capacity);
        int used = 0;
        for (int part = 0; part < 16; part++)
        {
            int slot = Slot + 1 + part;
            if (!Word(slot, 45)) return null;
            ulong word = (ulong)frame.Values[slot];
            for (int j = 0; j < 5; j++, word >>= 9)
            {
                int code = (int)(word & 255);
                bool enabled = (word & 256) != 0;
                if (code > AbilityCatalog.All.Count || code == 0 && enabled) return null;
                if (code == 0) continue;
                var ability = AbilityCatalog.All[code - 1];
                entries.Add(new(part * 5 + j, ability, enabled));
                if (enabled) used += ability.Cost;
            }
        }
        var result = new AbilityLoadout(header, ticket, entries, SoraProgress.FromSnapshot(frame, now));
        if (used != result.Used || result.Boost > 100 || result.Base < result.Boost || result.Base > 199 ||
            result.Maximum < result.Base || result.Maximum - result.Base > 240) return null;
        return result;
    }
}
