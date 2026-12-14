using System.Text.Json;

namespace KH2Trainer.Core;

/// <summary>Nominal award for a defeat using the standard enemy EXP path at the last publication.</summary>
public sealed record EnemyExperience
{
    private sealed record JournalName(int Id, string En, string De, int Title);
    private sealed record Reference(int[] BaseExp, JournalName[] Names, int[] Rates);
    private static readonly Reference Data = Load();
    private static readonly Dictionary<int, JournalName> Names = Data.Names.ToDictionary(row => row.Id);
    private static readonly Dictionary<int, int> Rates = Data.Rates.ToDictionary(row => row >> 16, row => row & 65535);
    public static IEnumerable<int> NamedObjects => Names.Keys;
    public const int Slot = 173;
    private const int Limit = 9_999_999;
    private static Reference Load()
    {
        using var stream = typeof(EnemyExperience).Assembly.GetManifestResourceStream("KH2Trainer.Core.EnemyExperience.json")!;
        var table = JsonSerializer.Deserialize<Reference>(stream)!;
        if (table.BaseExp.Length != 99 || table.BaseExp.Any(v => v < 1 || v > 400) ||
            table.Rates.Length != 229 || table.Rates.Any(v => (v & 65535) > 1000) ||
            table.Names.Length != 90 || table.Names.Any(n => n.Id < 1 || string.IsNullOrWhiteSpace(n.De) || string.IsNullOrWhiteSpace(n.En)))
            throw new InvalidDataException("Unexpected enemy experience reference.");
        return table;
    }

    private readonly ulong word;
    public int ObjectId => (int)(word & 65535);
    public int BattleLevel => (int)((word >> 16) & 127);
    public int Rate => (int)((word >> 23) & 1023);
    public int Factor => (int)((word >> 33) & 255);
    public bool Critical => (word & (1UL << 41)) != 0;
    public bool LowHp => (word & (1UL << 42)) != 0;
    public bool MapBlocked => (word & (1UL << 43)) != 0;
    public bool NoExperience => (word & (1UL << 44)) != 0;
    public bool CharacterMismatch => (word & (1UL << 45)) != 0;
    public int Total { get; }
    public SoraProgress? Player { get; }
    public int BaseExp => Data.BaseExp[BattleLevel - 1];
    public int Ordinary { get; }
    public int WithBoost { get; }
    public bool Capped { get; }
    public bool QualifyingBonus => LowHp && WithBoost > Ordinary;
    public bool HasAward => Ordinary > 0;
    public string Name(bool de) => Names.TryGetValue(ObjectId,out var row)
        ? de ? row.De : row.En
        : de ? "Anvisiertes Ziel" : "Locked target";

    private EnemyExperience(ulong bits, int total, SoraProgress? player)
    {
        word = bits;
        Total = total;
        Player = player;
        if (MapBlocked || NoExperience || CharacterMismatch || Rate == 0) return;
        int raw = (BaseExp * Rate + 99) / 100;
        int award = Critical ? Math.Max(1, raw * 3 / 4) : raw;
        Capped = award * (LowHp ? Factor : 1) > Limit - Total;
        Ordinary = Math.Min(award, Limit - Total);
        WithBoost = Math.Min(award * Factor, Limit - Total);
    }

    public static EnemyExperience? FromSnapshot(TrainerSnapshot frame, uint now)
    {
        if (!frame.SceneReady || frame.ProtocolVersion != BridgeProtocol.Version) return null;
        var state = GameplayState.FromSnapshot(frame, now);
        if (!state.Known || state.Role is not (PlayerRole.Sora or PlayerRole.Roxas) ||
            (state.Blockers & (GameplayBlockers.Unknown | GameplayBlockers.Loading | GameplayBlockers.Transition |
                               GameplayBlockers.NoPlayer | GameplayBlockers.Dead)) != 0) return null;
        bool Valid(int slot, double max) => frame.Supports(slot) && frame.HasValue(slot) &&
            frame.Values[slot] >= 0 && frame.Values[slot] <= max && double.IsInteger(frame.Values[slot]);
        if (!Valid(Slot,(1UL << 46)-1) || !Valid(81,Limit) || !Valid(294,65535)) return null;
        ulong bits = (ulong)frame.Values[Slot];
        if ((bits & 65535) == 0 || ((bits>>16) & 127) is < 1 or > 99 || ((bits>>33) & 255)==0 ||
            !Rates.TryGetValue((int)frame.Values[294],out int rate) || (int)((bits>>23)&1023) != rate)
            return null;
        return new EnemyExperience(bits,(int)frame.Values[81],SoraProgress.FromSnapshot(frame,now));
    }

    public string Reason(bool de)
    {
        if (MapBlocked) return de ? "Hier ist der EXP-Gewinn gesperrt." : "This area blocks EXP.";
        if (NoExperience) return de ? "Die Ability „Keine Erfahrung“ ist aktiv." : "No Experience is active.";
        if (CharacterMismatch) return de ? "Die Spielfigur stimmt nicht mit der Gruppenführung überein." : "The controlled character differs from the party lead.";
        if (Total == Limit) return de ? "EXP-Maximum erreicht." : "EXP limit reached.";
        if (Rate == 0) return de ? "Dieses Ziel hat einen EXP-Faktor von 0 %." : "The EXP rate for this target is 0%.";
        return "";
    }

    public string Tip(bool de)
    {
        string main = $"{Name(de)} · {LevelRoutes.Number(Ordinary,de)} EXP";
        if (!HasAward) return $"{main} · {Reason(de)}";
        if (QualifyingBonus)
            return main + (de ? $" · {LevelRoutes.Number(WithBoost,de)} EXP bei gewertetem Spielertreffer" :
                $" · {LevelRoutes.Number(WithBoost,de)} EXP for a qualifying player finish");
        if (Player is not { Level: < 99 } p) return main;
        int count = Needed(LevelRoutes.Steps[p.Level].Total, Ordinary);
        return main + (de ? $" · ca. {LevelRoutes.Number(count,de)}× bis Lv. {p.Level+1}" :
            $" · about {LevelRoutes.Number(count,de)}× to Lv. {p.Level+1}");
    }

    private int Needed(int total, int award) => (total - Total + award - 1) / award;

    public string Goal(bool de, bool ability)
    {
        if (!HasAward || Player == null) return "";
        if (Player.Level >= 99) return de ? "Sora hat Stufe 99 erreicht." : "Sora is already at level 99.";
        var goal = ability ? Player.Next! : LevelRoutes.Steps[Player.Level];
        string label = ability ? goal.Abilities[(int)Player.Path].Name(de) + " · " : "";
        string counts = LevelRoutes.Number(Needed(goal.Total, Ordinary),de);
        string remaining = LevelRoutes.Number(goal.Total - Total,de);
        if (QualifyingBonus)
        {
            string best = LevelRoutes.Number(Needed(goal.Total, WithBoost),de);
            if (best != counts) counts = best + "–" + counts;
        }
        return label + (de ? $"Lv. {goal.Level} · Noch {remaining} EXP · ca. {counts} Siege dieser Art" :
            $"Lv. {goal.Level} · {remaining} EXP left · about {counts} similar defeats");
    }
}
