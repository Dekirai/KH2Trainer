using KH2Trainer.Core;

namespace KH2Trainer;

public sealed class TrainingChoice(int id) : Observable
{
    private string name = "";
    public int Id { get; } = id;
    public string Name { get => name; internal set => Set(ref name, value); }
}

public sealed record TrainingLine(string Cost, string Ability, bool Next);

public sealed class FormTrainingVm : Observable
{
    private TrainingState? state;
    private int selected = -1;
    private int language = TreasureHints.GermanUi ? 0 : 1;
    private bool De => language == 0;
    public IReadOnlyList<TrainingChoice> Choices { get; } = new[] {-1, 1, 2, 3, 4, 5, 0}.Select(i => new TrainingChoice(i)).ToArray();
    public int Selected
    {
        get => selected;
        set { if (value is >= -1 and <= 5 && Set(ref selected, value)) Rebuild(); }
    }
    public int Language
    {
        get => language;
        set { if (value is 0 or 1 && Set(ref language, value)) Rebuild(); }
    }
    public bool HasProgress => state.HasValue;
    public string Summary { get; private set; } = "";
    public string Method { get; private set; } = "";
    public string Notice { get; private set; } = "";
    public IReadOnlyList<TrainingLine> Lines { get; private set; } = [];
    public FormTrainingVm() => Rebuild();

    public void Publish(TrainerSnapshot snapshot)
    {
        var next = TrainingState.FromSnapshot(snapshot, unchecked((uint)Environment.TickCount));
        if (state == next) return;
        state = next;
        Rebuild();
    }

    private void Rebuild()
    {
        bool de = De;
        int target = 1;
        if (state is {} s)
        {
            if (s.Active < 6) target = s.Active;
            else target = Choices.Skip(1).Select(c => s.Get(c.Id))
                .OrderBy(p => p.CanAdvance ? 0 : p.Level != 0 ? 1 : 2).First().Id;
        }
        int id = selected == -1 ? target : selected;
        foreach (var choice in Choices)
        {
            if (choice.Id == -1) choice.Name = de ? "Automatisch" : "Automatic";
            else
            {
                string name = FormTraining.Name(choice.Id, de);
                if (state is {} save)
                {
                    var value = save.Get(choice.Id);
                    name += value.Level == 0 ? de ? " · gesperrt" : " · locked" : $" · Lv. {value.Level}/{value.Cap}";
                }
                choice.Name = name;
            }
        }
        Method = FormTraining.Method(id, de);
        Notice = "";
        Summary = FormTraining.Name(id, de);
        TrainingProgress? live = state?.Get(id);
        if (live is not {} p) Summary += de ? " · Originalwerte" : " · Original values";
        else if (p.Level == 0)
        {
            Summary += state?.Active == id
                ? de ? " · Aktiv, aber regulär gesperrt" : " · Active but still locked"
                : de ? " · Noch nicht freigeschaltet" : " · Locked";
        }
        else
        {
            Summary += $" · Lv. {p.Level}/{p.Cap}";
            if (p.CanAdvance)
            {
                Summary += de ? $" · Noch {p.Remaining} EXP bis Lv. {p.Level+1}" : $" · {p.Remaining} EXP to Lv. {p.Level+1}";
                if (id == 0 && state is { TimerHeld: true })
                    Notice = de ? "Für reguläre EXP „Keep Summon Timer Full“ ausschalten." : "Disable Keep Summon Timer Full for regular EXP.";
                else if (state is { ExpAllowed: false })
                    Notice = de ? "EXP-Gewinn ist hier gesperrt oder nicht bestätigt." : "EXP gain is unavailable here.";
            }
            else if (p.Level == 7) Summary += de ? " · Höchststufe" : " · Max level";
            else if (p.Level > p.Cap) Notice = de ? "Die gespeicherte Stufe liegt über der aktuellen Grenze." : "Saved level exceeds the current limit.";
            else Notice = id == 0
                ? de ? "Für die nächste Stufe brauchst du ein weiteres Amulett." : "Unlock another charm to raise the limit."
                : de ? "Für die nächste Stufe brauchst du eine weitere Drive-Form." : "Unlock another Drive form to raise the limit.";
        }
        Lines = Enumerable.Range(1,6).Select(level => new TrainingLine(
            $"Lv. {level} → {level+1}    " +
                (live is { CanAdvance: true } && live.Value.Level == level ? $"{live.Value.Exp}/" : "") +
                $"{FormTraining.Requirement(id,level)} EXP",
            id == 0 ? "" : FormTraining.Reward(id,level+1,de),
            live is { CanAdvance: true } && live.Value.Level == level)).ToArray();
        Changed(nameof(Lines),nameof(Summary),nameof(Method),nameof(Notice),nameof(HasProgress));
    }
}
