using KH2Trainer.Core;
using System.Globalization;

namespace KH2Trainer;

public sealed record MovementLine(string Move, string Stored, string Effective, bool Highlight);
public sealed record MovementExample(string Rank, string First, string Second, string Third, bool Highlight);

public sealed class MovementGrowthVm : Observable
{
    private int language = TreasureHints.GermanUi ? 0 : 1;
    private GrowthMove move;
    private MovementGrowth? growth;
    private TrainingState? training;
    private int height = 100, speed = 20;
    private bool updating;
    private bool De => language == 0;
    private string T(string german, string english) => De ? german : english;
    private string N(float x) => x.ToString("0.###", CultureInfo.GetCultureInfo(T("de-DE","en-US")));
    public bool Live => growth != null;
    public string Summary { get; private set; } = "";
    public string Detail { get; private set; } = "";
    public string Override { get; private set; } = "";
    public string Next { get; private set; } = "";
    public string Method { get; private set; } = "";
    public string Note { get; private set; } = "";
    public string FirstLabel { get; private set; } = "";
    public string SecondLabel { get; private set; } = "";
    public string ThirdLabel { get; private set; } = "";
    public string MoveLabel => T("Bewegung", "Move");
    public string StoredLabel => T("Status", "Status");
    public string EffectiveLabel => T("Wirksam", "Effective");
    public string ReferenceLabel => T("Stufenvergleich", "Compare ranks");
    public string RankLabel => T("Stufe", "Rank");
    public string HeightLabel => T($"Höhe  {height}", $"Height  {height}");
    public string SpeedLabel => T($"Tempo  {speed}", $"Speed  {speed}");
    public bool IsGlide => move == GrowthMove.Glide;
    public string[] Moves { get; private set; } = [];
    public IReadOnlyList<MovementLine> Rows { get; private set; } = [];
    public IReadOnlyList<MovementExample> Examples { get; private set; } = [];
    public int Language
    {
        get => language;
        set { if (value is 0 or 1 && Set(ref language, value)) Refresh(true); }
    }
    public int SelectedMove
    {
        get => (int)move;
        set
        {
            if (updating || value is < 0 or > 4 || !Set(ref move, (GrowthMove)value)) return;
            Refresh(false);
        }
    }
    public int Height
    {
        get => height;
        set { if (value is >= 0 and <= 400 && Set(ref height, value)) Compare(); }
    }
    public int Speed
    {
        get => speed;
        set { if (value is >= 0 and <= 80 && Set(ref speed, value)) Compare(); }
    }
    public MovementGrowthVm() => Refresh(true);

    public void Publish(TrainerSnapshot frame)
    {
        uint now = unchecked((uint)Environment.TickCount);
        var next = MovementGrowth.FromSnapshot(frame, now);
        TrainingState? route = next is { Roxas: false } ? TrainingState.FromSnapshot(frame, now) : null;
        if (next == growth && route == training) return;
        growth = next;
        training = route;
        Refresh(false);
    }
    private void Refresh(bool languageChanged)
    {
        if (languageChanged)
        {
            updating = true;
            var saved = move;
            try
            {
                // A replacement label array invalidates the displayed item even if its index is unchanged.
                move = (GrowthMove)(-1);
                Changed(nameof(SelectedMove));
                Moves = Enum.GetValues<GrowthMove>().Select(m => MovementLevels.Name(m, De)).ToArray();
                Changed(nameof(Moves));
                move = saved;
                Changed(nameof(SelectedMove), nameof(MoveLabel), nameof(StoredLabel),
                    nameof(EffectiveLabel), nameof(ReferenceLabel), nameof(RankLabel));
            }
            finally { move = saved; updating = false; }
        }
        Summary = T("Originalwerte · Vorschau", "Original values · Preview");
        Detail = Override = "";
        Rows = [];
        if (growth is { } g)
        {
            string person = g.Roxas ? "Roxas" : "Sora";
            Summary = $"{person} · {g.JumpTip(De)}";
            if (g.HighJump)
                Detail = T("Sportsfreund ersetzt die Grundhöhe. Auch Mondsprung und Schwere Sprünge ändern nur die Grundhöhe und das Falltempo.",
                           "High Jump overrides base height. Moon Jump and Heavy Jumps adjust only base height and the fall-speed limit.");
            else if (g.Effective(GrowthMove.HighJump) > 0)
                Detail = T("Der aktuelle Bewegungszustand verwendet trotz Sportsfreund die Grundhöhe.",
                           "The current movement state selects base height despite High Jump.");
            else
                Detail = T("Der normale Sprung verwendet die Grundhöhe.", "A normal jump uses base height.");
            if (g.Special)
                Override = (g.RoomOverride ? T("Sonderraum", "Room override") : T("Sonderzustand", "Special state")) +
                    T(" · Alle fünf Abfragen liefern Stufe 5. Die gespeicherten Stufen bleiben erhalten.",
                      " · All five moves return rank 5. The stored ranks stay unchanged.");
            Rows = Enum.GetValues<GrowthMove>().Select(m => new MovementLine(MovementLevels.Name(m, De),
                MovementLevels.Rank(g.Stored(m), De), MovementLevels.Rank(g.Effective(m), De), m == move)).ToArray();
        }
        Plan();
        Compare();
        Changed(nameof(Live), nameof(Summary), nameof(Detail), nameof(Override), nameof(Rows), nameof(IsGlide));
    }

    private void Plan()
    {
        int id = MovementLevels.FormId(move);
        string form = FormTraining.Name(id, De);
        string route = T($"{form} · Sora erhält Stufen 1–3 bei Formlevel 3, 5 und 7.",
                         $"{form} · Sora gains ranks 1–3 at form levels 3, 5 and 7.");
        Method = FormTraining.Method(id, De);
        Next = route;
        if (training is { } state)
        {
            var goal = MovementTraining.ForMove(state, move);
            Next = goal.Level switch
            {
                0 => T($"{form} ist noch gesperrt.", $"{form} is locked."),
                7 => T($"{form} ist auf Stufe 7. Alle regulären Stufenziele sind erreicht.",
                       $"{form} is at level 7. All regular level targets are complete."),
                _ when goal.Target > goal.Cap => T($"{form} · Ziel Lv. {goal.Target} über dem aktuellen Limit {goal.Cap}.",
                       $"{form} · Target Lv. {goal.Target} exceeds the current cap of {goal.Cap}."),
                _ when !goal.ExpAllowed => T($"{form} · EXP sind aktuell gesperrt.", $"{form} · EXP are currently disabled."),
                _ => goal.Tip(De)
            };
        }
        Changed(nameof(Next), nameof(Method));
    }

    private void Compare()
    {
        var list = new List<MovementExample>(5);
        for (int level = 1; level <= 5; level++)
        {
            string V(int offset) => N(MovementLevels.Value(level, offset));
            string rank = level == 5 ? T("Spezial 5", "Special 5") : MovementLevels.Rank(level, De);
            string ap = level == 5 ? "—" : AbilityCatalog.ById(MovementLevels.FirstId(move)+level-1).Cost.ToString();
            string sora = level < 4 ? $"Lv. {2*level+1}" : "—";
            string first, second, third;
            switch (move)
            {
                case GrowthMove.HighJump:
                    (FirstLabel, SecondLabel, ThirdLabel) = (T("Höhe", "Height"), "AP", T("Formlevel", "Form level"));
                    (first, second, third) = (V(0), ap, sora);
                    Note = T("Höhenwert des normalen Sprungs. MAX gilt für die Form. Die Sonderstufe ist keine lernbare Fähigkeit.",
                             "Normal jump height parameter. MAX is the form rank. Special rank 5 cannot be learned.");
                    break;
                case GrowthMove.QuickRun:
                    (FirstLabel, SecondLabel, ThirdLabel) = (T("Starttempo", "Initial speed"), T("Timer", "Timer"), T("Formlevel", "Form level"));
                    (first, second, third) = (V(16), V(28), sora);
                    Note = TimerNote();
                    break;
                case GrowthMove.AerialDodge:
                    (FirstLabel, SecondLabel, ThirdLabel) = (T("Höhe", "Height"), T("Vorwärts", "Forward"), T("Formlevel", "Form level"));
                    (first, second, third) = (V(4), V(8), sora);
                    Note = T("Beim Luftsprung gelten eigene Werte. Die Zahlen sind Bewegungsparameter in Spieleinheiten.",
                             "Aerial Dodge uses its own height and forward parameters in game units.");
                    break;
                case GrowthMove.Glide:
                    (FirstLabel, SecondLabel, ThirdLabel) = (T("Startschwelle", "Start test"), T("Tempo danach", "Next speed"), T("Sinkwert", "Descent"));
                    var g = GlidePreview.At(level, height, speed);
                    (first, second, third) = ((g.AboveStart ? T("Ja", "Yes") : T("Nein", "No")) + $"  (>{V(52)})", N(g.Speed), N(g.Descent));
                    Note = T("Vorschau für einen Schritt vorwärts. Die Höhe prüft nur die Startschwelle. Unter 10 greift die Abbruchschwelle. Die Regler ändern keine Spielwerte.",
                             "One forward step before time scaling. The start test covers only height. Below 10 the stop threshold applies. Sliders affect this preview only.");
                    break;
                default:
                    (FirstLabel, SecondLabel, ThirdLabel) = ("Timer", "AP", T("Formlevel", "Form level"));
                    (first, second, third) = (V(64), ap, sora);
                    Note = TimerNote();
                    break;
            }
            list.Add(new(rank, first, second, third, growth?.Effective(move) == level));
        }
        Examples = list;
        Changed(nameof(HeightLabel), nameof(SpeedLabel), nameof(FirstLabel), nameof(SecondLabel),
            nameof(ThirdLabel), nameof(Note), nameof(Examples));
    }

    private string TimerNote() => T("Sprint und Ausweichrolle setzen denselben Timer. Seine Werte sind Spieleinheiten. Eine genaue Schutzdauer ist daraus nicht belegt.",
        "Quick Run and Dodge Roll set the same timer in game units. Its value alone does not establish a protection duration.");
}
