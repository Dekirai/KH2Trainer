namespace KH2Trainer.Core;

/// <summary>One specific, game-thread-authorized promotion. EXP is recomputed by KH2's bridge.</summary>
public readonly record struct TrainingGift(ulong Ticket, int Form, int Level)
{
    public const int DriveSlot = 174, SummonSlot = 175;
    public const string DriveFeature = "form.next_level", SummonFeature = "summon.next_level";
    public string Feature => Form == 0 ? SummonFeature : DriveFeature;
    public double[] Arguments => [Ticket, Form, Level];
    public string Detail(bool de) => $"{FormTraining.Name(Form, de)} · Lv. {Level} → {Level+1}";

    public static TrainingGift? FromSnapshot(TrainerSnapshot frame, uint now)
    {
        if (TrainingState.FromSnapshot(frame, now) is not { ExpAllowed: true } state ||
            GameplayState.FromSnapshot(frame, now) is not { IsControllable: true, Role: PlayerRole.Sora }) return null;
        bool drive = frame.HasValue(DriveSlot);
        if (drive == frame.HasValue(SummonSlot)) return null;
        int slot = drive ? DriveSlot : SummonSlot;
        if (!frame.Supports(slot)) return null;
        double ticket = frame.Values[slot];
        if (!double.IsInteger(ticket) || ticket <= 0 || ticket >= (1UL << 52)) return null;
        if (drive ? state.Active is < 1 or > 5 : state.Active is not (0 or 6)) return null;
        var target = state.Get(drive ? state.Active : 0);
        if (!target.CanAdvance) return null;
        return new TrainingGift((ulong)ticket, target.Id, target.Level);
    }
}
