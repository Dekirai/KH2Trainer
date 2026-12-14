using KH2Trainer.Core;

namespace KH2Trainer;

public sealed record LevelAbilityRow(int Level, string Target, string Ability, string Experience);

public sealed class LevelRoadmapVm : Observable
{
    private SoraProgress? progress;
    private int language = TreasureHints.GermanUi ? 0 : 1;
    private int selection;
    private bool includePast;
    private bool De => Language == 0;
    public bool HasProgress => progress is not null;
    public string Summary { get; private set; } = "";
    public string Status { get; private set; } = "";
    public string AllPaths => De ? "Alle Pfade vergleichen" : "Compare all paths";
    public string Sword => LevelRoutes.PathName(DreamPath.Sword, De);
    public string Shield => LevelRoutes.PathName(DreamPath.Shield, De);
    public string Staff => LevelRoutes.PathName(DreamPath.Staff, De);
    public string PastLabel => De ? "Frühere Stufen zeigen" : "Include past levels";
    public IReadOnlyList<LevelAbilityRow> Rows { get; private set; } = [];

    public int Selection
    {
        get => selection;
        set { if (value is >= 0 and <= 3 && Set(ref selection, value)) Rebuild(); }
    }
    public bool IncludePast
    {
        get => includePast;
        set { if (Set(ref includePast, value)) Rebuild(); }
    }
    public int Language
    {
        get => language;
        set { if (value is 0 or 1 && Set(ref language, value)) { Rebuild(); Changed(string.Empty); } }
    }

    public LevelRoadmapVm() => Rebuild();

    public void Publish(TrainerSnapshot snapshot)
    {
        var next = SoraProgress.FromSnapshot(snapshot, unchecked((uint)Environment.TickCount));
        if (next == progress) return;
        progress = next;
        Rebuild();
        Changed(nameof(HasProgress));
    }

    private void Rebuild()
    {
        string Number(int n) => LevelRoutes.Number(n, De);
        string Level(int n) => De ? $"Stufe {n}" : $"Lv. {n}";
        if (progress is { } live)
        {
            Status = $"Sora · {Level(live.Level)} · {Number(live.Experience)} EXP · {LevelRoutes.PathName(live.Path, De)}";
            Summary = live.Tip(De);
        }
        else
        {
            Status = De ? "Originaltabelle · 99 Stufen" : "Original table · 99 levels";
            Summary = De ? "Soras Pfad und fehlende EXP erscheinen bei gültigen Spieldaten mit originaler Stufentabelle."
                : "Sora’s path and remaining EXP appear with valid gameplay data and the original level table.";
        }
        var rows = new List<LevelAbilityRow>();
        foreach (var target in LevelRoutes.Rewards)
        {
            bool reached = progress is not null && progress.Level >= target.Level;
            if (reached && !IncludePast) continue;
            string names = Selection switch
            {
                > 0 => target.Abilities[Selection - 1].Name(De),
                _ when target.Abilities.All(a => a.Id == target.Abilities[0].Id) =>
                    (De ? "Alle Pfade – " : "All paths – ") + target.Abilities[0].Name(De),
                _ => string.Join("   ·   ", target.Abilities.Select((a, i) => $"{LevelRoutes.PathName((DreamPath)i, De)} – {a.Name(De)}"))
            };
            string exp = De ? $"{Number(target.Total)} EXP gesamt" : $"{Number(target.Total)} total EXP";
            if (progress is not null)
            {
                if (reached) exp += De ? " · Stufe erreicht" : " · Level reached";
                else exp += De ? $" · Noch {Number(target.Total - progress.Experience)} EXP" : $" · {Number(target.Total - progress.Experience)} EXP left";
            }
            rows.Add(new(target.Level, Level(target.Level), names, exp));
        }
        Rows = rows;
        Changed(nameof(Rows), nameof(Status), nameof(Summary));
    }
}
