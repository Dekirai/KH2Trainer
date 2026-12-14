namespace KH2Trainer.Core;

/// <summary>Next regular movement reward at form level 3, 5 or 7, potentially two levels away.</summary>
public sealed record MovementTraining
{
    public int Form { get; }
    public int Level { get; }
    public int Target { get; }
    public int ExpLeft { get; }
    public int Cap { get; }
    public bool ExpAllowed { get; }
    public bool Reachable => Target != 0 && Target <= Cap && ExpAllowed;

    private MovementTraining(TrainingState state, int form)
    {
        Form = form;
        Cap = state.DriveCap;
        ExpAllowed = state.ExpAllowed;
        if (form is < 1 or > 5) return;
        var step = state.Get(form);
        Level = step.Level;
        if (Level is 0 or >= 7) return;
        Target = Level <= 2 ? 3 : Level <= 4 ? 5 : 7;
        int left = -step.Exp;
        for (int i = Level; i < Target; i++) left += FormTraining.Requirement(form, i);
        ExpLeft = left;
    }
    public static MovementTraining ForMove(TrainingState state, GrowthMove move)
        => new(state, MovementLevels.FormId(move));

    public static MovementTraining? FromSnapshot(TrainerSnapshot frame, uint now)
    {
        if (MovementGrowth.FromSnapshot(frame, now) is not { Roxas: false } growth ||
            TrainingState.FromSnapshot(frame, now) is not { } state) return null;
        // The training publisher uses 0 for summons and 6 for no regular Drive (including base Sora).
        if (growth.Form is >= 1 and <= 5 ? state.Active != growth.Form :
            state.Active != 6 && !(growth.Form == 0 && state.Active == 0)) return null;
        return new(state, state.Active);
    }
    public static string Describe(int form, int level, int expLeft, bool de)
    {
        string goal = $"{FormTraining.Name(form, de)} Lv. {level}";
        string reward = FormTraining.Reward(form, level, de, false);
        return de ? $"{goal} · noch {expLeft} EXP · {reward}" : $"{goal} · {expLeft} EXP left · {reward}";
    }
    public string Tip(bool de) => Reachable ? Describe(Form, Target, ExpLeft, de)
        : throw new InvalidOperationException("No attainable growth reward.");
}
