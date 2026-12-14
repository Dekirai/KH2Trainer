using KH2Trainer.Core;

namespace KH2Trainer;

public sealed record MagicLine(string Name, string Cost, string Rule, string Result, bool Muted, string Levels);

public sealed class MagicPlannerVm : Observable
{
    private MagicPlanner? current;
    private int language = TreasureHints.GermanUi ? 0 : 1, preview = 30;
    private bool simulate;
    public bool German => language == 0;
    internal event Action? LanguageChanged;
    private bool De => German;
    private string T(string german,string english) => De ? german : english;
    public bool Live => current != null;
    public bool Preview => !Live || simulate;
    public bool Simulate
    {
        get => simulate;
        set { if (Set(ref simulate,value)) Refresh(); }
    }
    public int Language
    {
        get => language;
        set
        {
            if (value is not (0 or 1) || !Set(ref language,value)) return;
            Refresh();
            LanguageChanged?.Invoke();
        }
    }
    public int PreviewMp
    {
        get => preview;
        set { if (value is >= 0 and <= 255 && Set(ref preview,value)) Refresh(); }
    }
    public string Summary { get; private set; } = "";
    public string Guidance { get; private set; } = "";
    public string Gauge { get; private set; } = "";
    public double Ratio { get; private set; }
    public string PreviewLabel => T("MP simulieren","Simulate MP");
    public string SpellLabel => T("Zauber","Spell");
    public string PriceLabel => T("Kosten","Cost");
    public string RuleLabel => T("Bei MP-Mangel","If short");
    public string ResultLabel => T("MP-Prüfung","MP check");
    public IReadOnlyList<MagicLine> Rows { get; private set; } = [];
    public MagicPlannerVm() => Refresh();
    public void Publish(TrainerSnapshot frame)
    {
        var next = MagicPlanner.FromSnapshot(frame, unchecked((uint)Environment.TickCount));
        if (next == current) return;
        current = next;
        Refresh();
    }
    private void Refresh()
    {
        var m = current;
        var character = m?.Roxas == true ? "Roxas" : "Sora";
        Summary = m == null ? T("Offline · alle Zauber","Offline · all spells") :
            m.Charging ? T($"{character} · Aufladung · {m.RemainingPercent} % übrig",
                $"{character} · Recharging · {m.RemainingPercent}% left") :
            $"{character} · {m.Mp} / {m.Maximum} MP";
        Ratio = Preview ? preview / 255d : m!.Charging ? 1 - (double)m.Remaining/m.Duration :
            m.Maximum == 0 ? 0 : (double)m.Mp/m.Maximum;
        Gauge = Preview ? T($"Vorschau · {preview} MP",$"Preview · {preview} MP") :
            m!.Charging ? T("Fortschritt","Progress") : T("MP-Vorrat","Current MP");
        string note = m == null ? T("Vorschau mit aktivierter MP-Aufladung. Die Namen zeigen alle drei Stufen.",
            "Preview with MP Charge on. All three spell ranks are listed.") :
            m.MapBlocked ? T("Magie ist in diesem Gebiet gesperrt.","Magic is disabled in this area.") :
            Preview ? T("Vorschau mit deinen Regeln. Die aktuelle Aufladung wird ignoriert.",
                          "Preview using your rules. Current recharge is ignored.") :
            T("Form und Aktion können Magie zusätzlich einschränken.","Form and action restrictions can still apply.");
        Guidance = note + " " + T("Die Vorschau verändert keine MP.","Previewing never changes MP.");
        var rows = new List<MagicLine>(6);
        for (int family=0;family<6;family++)
        {
            var spell = m?.Spell(family) ?? MagicCatalog.Get(family,1);
            string levels = string.Join(" · ", Enumerable.Range(1,3).Select(i => MagicCatalog.Get(family,i).Name(De)));
            bool missing = m != null && m.Level(family)==0;
            bool allow = m?.AllowsCharge(family) ?? true;
            var result = !Preview || missing ? m!.Budget(family) : MagicPlanner.Predict(spell,preview,allow);
            string rule = missing ? "—" : spell.Special ? T("Immer","Always") :
                allow ? T("Aufladen","Charge") : T("Sperren","Block");
            string status = result switch
            {
                SpellBudget.Unlearned => T("Nicht erlernt","Unlearned"),
                SpellBudget.NoGauge => T("Keine MP","No gauge"),
                SpellBudget.Charging => T("Lädt auf","Charging"),
                SpellBudget.Covered => $"{(Preview?preview:m!.Mp)-spell.Cost} MP " + T("übrig","left"),
                SpellBudget.All => T("Alle MP","All MP"),
                SpellBudget.Shortfall => T("Rest aufbrauchen","Use remaining MP"),
                _ => T("Zu wenig MP","Not enough MP")
            };
            rows.Add(new(m == null ? levels : spell.Name(De),spell.CostLabel(De),rule,status,missing,levels));
        }
        if (!Rows.SequenceEqual(rows)) { Rows = rows; Changed(nameof(Rows)); }
        Changed(nameof(Live),nameof(Preview),nameof(Summary),nameof(Guidance),nameof(Gauge),nameof(Ratio),
            nameof(PreviewLabel),nameof(SpellLabel),nameof(PriceLabel),nameof(RuleLabel),nameof(ResultLabel));
    }
}

public sealed record MagicChoice(long Token, int Index, bool? Allow, string Label)
{
    internal double[] Args() => Allow is bool rule ? [Token, Index, rule ? 1 : 0] : [Token, Index];
}

public sealed class MagicPickerVm(bool rules, MagicPlannerVm planner, Action refresh) : Observable
{
    private long consumed;
    private uint tick;
    private MagicChoice? selected;
    private MagicPlanner? latest;
    private bool De => planner.German;
    private string T(string german,string english) => De ? german : english;
    public string Hint { get; private set; } = "";
    public IReadOnlyList<MagicChoice> Choices { get; private set; } = [];
    public MagicChoice? Selected
    {
        get => selected;
        set
        {
            if (value != null && !Choices.Contains(value)) return;
            if (Set(ref selected,value)) refresh();
        }
    }
    public void Publish(TrainerSnapshot frame)
    {
        var m = MagicPlanner.FromSnapshot(frame,unchecked((uint)Environment.TickCount));
        tick = m == null ? 0 : (uint)frame.Values[GameplayState.PublicationTickSlot];
        latest = m;
        Populate(m);
    }
    internal void Translate()
    {
        var choice = Selected;
        Populate(latest);
        if (choice != null)
            Selected = Choices.FirstOrDefault(c => c.Index == choice.Index && c.Allow == choice.Allow && c.Token == choice.Token);
    }
    private void Populate(MagicPlanner? m)
    {
        long token = rules ? m?.RuleToken ?? 0 : m?.PulseToken ?? 0;
        var choices = new List<MagicChoice>();
        if (m != null && token > 0 && token != consumed)
        {
            if (rules)
            {
                for (int f=0;f<6;f++)
                    if (m.CanEdit(f))
                    {
                        bool next = !m.AllowsCharge(f);
                        choices.Add(new(token,f,next,$"{m.Spell(f)!.Name(De)} → {MagicCatalog.Charge(next,De)}"));
                    }
            }
            else
            {
                string[] titles = [T("MP-Spende","MP Gift"),T("Halbe MP","Half MP"),T("Schnellladung","Charge Boost")];
                for(int i=0;i<3;i++)
                    if (m.Applicable(i)) choices.Add(new(token,i,null,$"{titles[i]} · {m.PulseTip(i,De)}"));
            }
        }
        string hint = m == null || m.Roxas || m.Form!=0 ? T("Warte auf Sora in Grundform.","Waiting for base Sora.") :
            m.MapBlocked ? T("Magie ist hier gesperrt.","Magic is disabled here.") :
            rules ? choices.Count == 0
                ? T("Ein erlernter Zauber außer Vita und die Kontrolle über Sora sind erforderlich.","Requires control and a learned spell other than Cure.")
                : T("Neue Regel auswählen. Beim Speichern bleibt sie erhalten.","Choose a new rule. Saving in the game keeps this setting.") :
            choices.Count > 0 ? T("Einmalig anwenden. Die maximale MP-Menge bleibt gleich.","Apply once. Maximum MP stays the same.") :
            m.Charging && !m.CanBoost ? T("Weniger als 10 % der Aufladung übrig.","Less than 10% of recharge remains.") :
            m.Maximum == 0 ? T("Keine MP-Leiste.","No MP gauge.") :
            T("Warte auf eine passende MP-Leiste ohne aktive MP- oder Magiesperre.","Waiting for a usable gauge with Unlimited MP and Magic Lock off.");
        if (Hint != hint) { Hint=hint; Changed(nameof(Hint)); }
        if (!Choices.SequenceEqual(choices)) Replace(choices);
    }
    private void Replace(IReadOnlyList<MagicChoice> items)
    {
        selected=null;
        Choices=items;
        Changed(nameof(Choices),nameof(Selected));
        refresh();
    }
    public double[]? Take()
    {
        if (selected is not { } choice || !Choices.Contains(choice)) return null;
        bool fresh = unchecked((uint)Environment.TickCount - tick)<=GameplayState.MaximumAgeMilliseconds;
        consumed=choice.Token;
        Replace([]);
        return fresh ? choice.Args() : null;
    }
}
