using System.Globalization;
using System.Text.Json;

namespace KH2Trainer.Core;

/// <summary>Indices follow the five runtime rank bytes, not the order of the Drive form IDs.</summary>
public enum GrowthMove { HighJump, QuickRun, AerialDodge, Glide, DodgeRoll }

public static class MovementLevels
{
    private static readonly float[][] Rows = Load();
    private static float[][] Load()
    {
        using var stream = typeof(MovementLevels).Assembly.GetManifestResourceStream("KH2Trainer.Core.MovementLevels.json")!;
        var rows = JsonSerializer.Deserialize<float[][]>(stream);
        if (rows is not { Length: 5 } || rows.Any(row => row is not { Length: 17 } || row.Any(v => !float.IsFinite(v))) ||
            !rows.Select(r => r[0]).SequenceEqual(new float[] { 235, 310, 385, 585, 585 }))
            throw new InvalidDataException("Invalid Steam movement table.");
        return rows;
    }
    public static float Value(int rank, int offset)
    {
        if (rank is < 1 or > 5) throw new ArgumentOutOfRangeException(nameof(rank));
        if (offset is < 0 or > 64 || offset % 4 != 0) throw new ArgumentOutOfRangeException(nameof(offset));
        return Rows[rank - 1][offset / 4];
    }
    public static string Name(GrowthMove move, bool de) => move switch
    {
        GrowthMove.HighJump => de ? "Sportsfreund" : "High Jump",
        GrowthMove.QuickRun => de ? "Sprint" : "Quick Run",
        GrowthMove.AerialDodge => de ? "Luftsprung" : "Aerial Dodge",
        GrowthMove.Glide => de ? "Gleiter" : "Glide",
        GrowthMove.DodgeRoll => de ? "Ausweichrolle" : "Dodge Roll",
        _ => throw new ArgumentOutOfRangeException(nameof(move))
    };
    public static int FirstId(GrowthMove move) => move switch
    {
        GrowthMove.HighJump => 94, GrowthMove.QuickRun => 98, GrowthMove.AerialDodge => 102,
        GrowthMove.Glide => 106, GrowthMove.DodgeRoll => 564, _ => throw new ArgumentOutOfRangeException(nameof(move))
    };
    public static int FormId(GrowthMove move) => move switch
    {
        GrowthMove.HighJump => 1, GrowthMove.QuickRun => 2, GrowthMove.AerialDodge => 4,
        GrowthMove.Glide => 5, GrowthMove.DodgeRoll => 3, _ => throw new ArgumentOutOfRangeException(nameof(move))
    };
    public static string Rank(int value, bool de) => value switch
    {
        0 => de ? "Aus" : "Off", 1 or 2 or 3 => value.ToString(CultureInfo.InvariantCulture), 4 => "MAX",
        5 => de ? "Sonderstufe 5" : "Special rank 5", _ => throw new ArgumentOutOfRangeException(nameof(value))
    };
    public static string N(float value, bool de) => value.ToString("0.#", CultureInfo.GetCultureInfo(de ? "de-DE" : "en-US"));
}

/// <summary>One read-only observation. A jump selection is not a prediction of input, animation or landing.</summary>
public sealed record MovementGrowth
{
    public const string Feature = "movement.growth";
    public const int Slot = 597;
    private readonly int header;
    public float Basis { get; }
    public float Selected { get; }
    public int Form => (header >> 17) & 15;
    public bool Roxas => Bit(21);
    public bool RoomOverride => Bit(15);
    public bool FlagOverride => Bit(16);
    public bool Special => RoomOverride || FlagOverride;
    public bool HighJump => Bit(23);
    public int Motion => Bit(22) ? 201 : 3;
    public bool JumpAllowed => Bit(24);
    public bool JumpBlocked => Bit(25);
    private bool Bit(int bit) => (header & (1 << bit)) != 0;
    private MovementGrowth(int word, float basis, float selected) => (header, Basis, Selected) = (word, basis, selected);
    public int Stored(GrowthMove move)
    {
        if ((uint)move > 4) throw new ArgumentOutOfRangeException(nameof(move));
        return (header >> (3 * (int)move)) & 7;
    }
    public int Effective(GrowthMove move) => Special ? 5 : Stored(move);

    public static MovementGrowth? FromSnapshot(TrainerSnapshot frame, uint now)
    {
        if (!frame.SceneReady || frame.ProtocolVersion != BridgeProtocol.Version) return null;
        var state = GameplayState.FromSnapshot(frame, now);
        if (!state.Known || state.Role is not (PlayerRole.Sora or PlayerRole.Roxas) ||
            (state.Blockers & (GameplayBlockers.Unknown | GameplayBlockers.Loading | GameplayBlockers.NoPlayer |
                               GameplayBlockers.Dead | GameplayBlockers.Transition)) != 0) return null;
        for (int i = Slot; i < Slot + 3; i++)
            if (!frame.Supports(i) || !frame.HasValue(i)) return null;
        static bool Height(double d) => d is >= 0 and <= 1000 && d == (float)d;
        double packed = frame.Values[Slot], basis = frame.Values[Slot+1], selected = frame.Values[Slot+2];
        if (!double.IsInteger(packed) || packed < 0 || packed >= (1 << 26) || !Height(basis) || !Height(selected)) return null;
        var g = new MovementGrowth((int)packed, (float)basis, (float)selected);
        if (g.Roxas != (state.Role == PlayerRole.Roxas) || (g.Roxas ? g.Form is not (0 or 10) : g.Form > 6) ||
            g.JumpBlocked && !g.JumpAllowed) return null;
        for (int i = 0; i < 5; i++)
            if (g.Stored((GrowthMove)i) > 4) return null;
        int rank = g.Effective(GrowthMove.HighJump);
        bool table = rank > 0 && g.JumpAllowed && !g.JumpBlocked;
        if (g.HighJump != table || g.Bit(22) != table || selected != (table ? MovementLevels.Value(rank, 0) : basis)) return null;
        return g;
    }

    public string Tip(bool de) => Describe(Effective(GrowthMove.HighJump), Effective(GrowthMove.QuickRun),
        Effective(GrowthMove.AerialDodge), Effective(GrowthMove.Glide), Effective(GrowthMove.DodgeRoll), Special, de);
    public string JumpTip(bool de) => DescribeJump(Effective(GrowthMove.HighJump), HighJump, Basis, de);
    public static string Describe(int jump, int run, int aerial, int glide, int roll, bool special, bool de)
    {
        if (special) return de ? "Alle fünf Bewegungen · Sonderstufe 5" : "All five moves · Special rank 5";
        string R(int rank) => rank == 4 ? "MAX" : rank.ToString(CultureInfo.InvariantCulture);
        return de ? $"Sprung {R(jump)} · Sprint {R(run)} · Luft {R(aerial)} · Gleiter {R(glide)} · Rolle {R(roll)}"
                  : $"Jump {R(jump)} · Run {R(run)} · Air {R(aerial)} · Glide {R(glide)} · Roll {R(roll)}";
    }
    public static string DescribeJump(int effectiveJump, bool highJump, float basis, bool de)
    {
        string start = MovementLevels.N(basis, de);
        string name = MovementLevels.Name(GrowthMove.HighJump, de);
        if (!highJump)
        {
            string reason = effectiveJump == 0 ? (de ? "aus" : "off") : (de ? "pausiert" : "inactive");
            return de ? $"Grundsprung {start} · {name} {reason}" : $"Base jump {start} · {name} {reason}";
        }
        string rank = MovementLevels.Rank(effectiveJump, de);
        string height = MovementLevels.N(MovementLevels.Value(effectiveJump, 0), de);
        return de ? $"{name} {rank} · {height} (Basis {start})" : $"{name} {rank} · {height} (base {start})";
    }
}
