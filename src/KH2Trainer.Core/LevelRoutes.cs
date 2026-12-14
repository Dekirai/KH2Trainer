using System.Globalization;
using System.Text.Json;

namespace KH2Trainer.Core;

public enum DreamPath { Sword, Shield, Staff }

public sealed record LevelAbility(int Id, string En, string De)
{
    public string Name(bool german) => german ? De : En;
}

public sealed record LevelStep(int Level, int Total, IReadOnlyList<LevelAbility> Abilities);

/// <summary>Thresholds are cumulative EXP on entry, not EXP to leave the displayed level.</summary>
public static class LevelRoutes
{
    public const int RouteSlot = 47;
    public static IReadOnlyList<LevelStep> Steps { get; } = Load();
    public static IReadOnlyList<LevelStep> Rewards { get; } =
        Array.AsReadOnly(Steps.Where(r => r.Abilities.Count != 0).ToArray());

    public static string PathName(DreamPath path, bool de) => path switch
    {
        DreamPath.Sword => de ? "Schwert" : "Sword",
        DreamPath.Shield => de ? "Schild" : "Shield",
        DreamPath.Staff => de ? "Stab" : "Staff",
        _ => throw new ArgumentOutOfRangeException(nameof(path))
    };

    public static string Number(int value, bool de) =>
        value.ToString("N0", CultureInfo.GetCultureInfo(de ? "de-DE" : "en-US"));

    private static IReadOnlyList<LevelStep> Load()
    {
        using var data = typeof(LevelRoutes).Assembly.GetManifestResourceStream("KH2Trainer.Core.LevelRoutes.json")!;
        var rows = JsonSerializer.Deserialize<LevelStep[]>(data)!;
        if (rows.Length != 99 || rows[0].Total != 0 || rows.Count(step => step.Abilities.Count != 0) != 23)
            throw new InvalidDataException("Unexpected Sora level table.");
        for (int i = 0; i < rows.Length; i++)
        {
            var step = rows[i];
            if (step.Level != i + 1 || (i > 0 && step.Total <= rows[i - 1].Total) ||
                step.Abilities.Count is not (0 or 3) ||
                step.Abilities.Any(a => a.Id <= 0 || string.IsNullOrWhiteSpace(a.En) || string.IsNullOrWhiteSpace(a.De)))
                throw new InvalidDataException($"Invalid level row {i + 1}.");
            rows[i] = step with { Abilities = Array.AsReadOnly(step.Abilities.ToArray()) };
        }
        return Array.AsReadOnly(rows);
    }
}

/// <summary>One coherent, supported, fresh observation of Sora and the original lvup table.</summary>
public sealed record SoraProgress
{
    public int Level { get; }
    public int Experience { get; }
    public DreamPath Path { get; }
    public LevelStep? Next => LevelRoutes.Rewards.FirstOrDefault(row => row.Level > Level);

    private SoraProgress(int level, int experience, DreamPath path)
        => (Level, Experience, Path) = (level, experience, path);

    public static SoraProgress? FromSnapshot(TrainerSnapshot frame, uint now)
    {
        var state = GameplayState.FromSnapshot(frame, now);
        if (!state.Known || state.Role != PlayerRole.Sora || !frame.SceneReady ||
            (state.Blockers & (GameplayBlockers.Unknown | GameplayBlockers.Loading | GameplayBlockers.Transition |
                               GameplayBlockers.NoPlayer | GameplayBlockers.Dead)) != 0)
            return null;
        bool Valid(int slot, int lower, int upper) => frame.Supports(slot) && frame.HasValue(slot)
            && frame.Values[slot] >= lower && frame.Values[slot] <= upper && double.IsInteger(frame.Values[slot]);
        if (!Valid(LevelRoutes.RouteSlot, 0, 2) || !Valid(40, 1, 99) || !Valid(81, 0, 9_999_999)) return null;
        int level = (int)frame.Values[40], exp = (int)frame.Values[81];
        // An EXP edit or level-up may briefly expose inconsistent values. Wait for the settled pair.
        if (exp < LevelRoutes.Steps[level - 1].Total || level < 99 && exp >= LevelRoutes.Steps[level].Total) return null;
        return new SoraProgress(level, exp, (DreamPath)frame.Values[LevelRoutes.RouteSlot]);
    }

    public string Tip(bool de)
    {
        if (Next is not { } target) return de ? "Stufe 99 erreicht." : "Level 99 reached.";
        string path = LevelRoutes.PathName(Path, de), ability = target.Abilities[(int)Path].Name(de);
        string total = LevelRoutes.Number(target.Total, de), left = LevelRoutes.Number(target.Total - Experience, de);
        return de
            ? $"{path} · {ability} auf Stufe {target.Level} · Noch {left} EXP ({total} gesamt)"
            : $"{path} · {ability} at level {target.Level} · {left} EXP left ({total} total)";
    }
}
