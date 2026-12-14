using KH2Trainer.Core;

namespace KH2Trainer;

public sealed class EnemyExperienceVm : Observable
{
    private EnemyExperience? forecast;
    private int language = TreasureHints.GermanUi ? 0 : 1;
    private int goal;
    private bool De => language == 0;
    public int Language
    {
        get => language;
        set { if (value is 0 or 1 && Set(ref language, value)) Refresh(); }
    }
    public int GoalIndex
    {
        get => goal;
        set { if (value is 0 or 1 && Set(ref goal, value)) Refresh(); }
    }
    public bool HasTarget => forecast != null;
    public bool CanCompare => forecast is { HasAward:true, Player.Level: < 99 };
    public string NextLevel => De ? "Nächste Stufe" : "Next level";
    public string NextAbility => De ? "Nächste Fähigkeit" : "Next ability";
    public string Summary { get; private set; } = "";
    public string Calculation { get; private set; } = "";
    public string Description { get; private set; } = "";
    public string Goal { get; private set; } = "";

    public EnemyExperienceVm() => Refresh();
    public void Publish(TrainerSnapshot frame)
    {
        var next = EnemyExperience.FromSnapshot(frame, unchecked((uint)Environment.TickCount));
        if (next == forecast) return;
        forecast = next;
        Refresh();
    }
    private void Refresh()
    {
        bool de = De;
        Calculation = Description = Goal = "";
        if (forecast is not {} xp)
            Summary = de ? "Visiere mit Sora oder Roxas einen Gegner manuell an." : "Manually lock on to an enemy as Sora or Roxas.";
        else
        {
            Summary = $"{xp.Name(de)} · {LevelRoutes.Number(xp.Ordinary,de)} EXP";
            if (xp.QualifyingBonus)
                Summary += de ? $" · mit Boost bis {LevelRoutes.Number(xp.WithBoost,de)} EXP" :
                                $" · up to {LevelRoutes.Number(xp.WithBoost,de)} EXP with boost";
            Calculation = de ? $"Kampfstufe {xp.BattleLevel} · Basis {xp.BaseExp} × {xp.Rate} %" :
                               $"Battle level {xp.BattleLevel} · Base {xp.BaseExp} × {xp.Rate}%";
            if (xp.Critical) Calculation += de ? " · Veteran × 75 %" : " · Critical × 75%";
            if (!xp.HasAward) Description = xp.Reason(de);
            else if (xp.Factor > 1)
            {
                if (xp.LowHp) Description = de
                    ? $"Erfahrungs-Boost ×{xp.Factor} bei höchstens halben HP und gewertetem Spielertreffer zum Schluss."
                    : $"Experience Boost ×{xp.Factor} at half HP or less when the final hit counts as a player hit.";
                else Description = de
                    ? $"Erfahrungs-Boost ×{xp.Factor} ist ausgerüstet. Die HP liegen über der Hälfte."
                    : $"Experience Boost ×{xp.Factor} equipped. HP is above half.";
            }
            if (xp.Capped)
                Description += (Description.Length > 0 ? " " : "") +
                    (de ? "Die Vorschau berücksichtigt das EXP-Maximum." : "Forecast includes the EXP limit.");
            Goal = xp.Goal(de,goal == 1);
        }
        Changed(nameof(HasTarget),nameof(CanCompare),nameof(NextLevel),nameof(NextAbility),nameof(Summary),
            nameof(Calculation),nameof(Description),nameof(Goal));
    }
}
