using KH2Trainer.Core;

namespace KH2Trainer;

public sealed record AbilityChoice(AbilityInfo Ability, int? Index, bool Enabled, string Label);

public sealed class AbilityPlannerVm : Observable
{
    private AbilityLoadout? current;
    private int language = TreasureHints.GermanUi ? 0 : 1;
    private string search = "";
    private int filter;
    private AbilityChoice? selected;
    private bool de => language == 0;
    private bool changing;

    public AbilityPlannerVm() => Rebuild();
    public bool Live => current != null;
    public string Summary => current?.Tip(de) ?? (de ? "Katalog · 171 Fähigkeiten" : "Catalog · 171 abilities");
    public string Breakdown { get; private set; } = "";
    public string Forecast { get; private set; } = "";
    public string Warning { get; private set; } = "";
    public string Detail { get; private set; } = "";
    public string SearchLabel => de ? "Name oder ID" : "Name or ID";
    public string[] Filters => de ? ["Katalog", "Gelernt", "Eingeschaltet", "Ausgeschaltet"] :
                                    ["Catalog", "Learned", "Enabled", "Disabled"];
    public int Language
    {
        get => language;
        set { if (value is 0 or 1 && Set(ref language, value)) Rebuild(); }
    }
    public int Filter
    {
        get => filter;
        set { if (!changing && value is >= 0 and <= 3 && Set(ref filter, value)) Rebuild(); }
    }
    public string Search
    {
        get => search;
        set { if (Set(ref search, value ?? "")) Rebuild(); }
    }
    public AbilityChoice[] Choices { get; private set; } = [];
    public string[] Labels { get; private set; } = [];
    public AbilityChoice? Selected => selected;
    public int ChoiceIndex
    {
        get => selected == null ? -1 : Array.IndexOf(Choices, selected);
        set
        {
            if (changing || value < 0 || value >= Choices.Length || !Set(ref selected, Choices[value], nameof(Selected))) return;
            Changed(nameof(ChoiceIndex));
            Describe();
        }
    }
    public void Publish(TrainerSnapshot frame)
    {
        var next = AbilityLoadout.FromSnapshot(frame, unchecked((uint)Environment.TickCount));
        if (next == null && current == null) return;
        if (current != null && next != null && current.Roxas == next.Roxas && current.Form == next.Form &&
            current.Maximum == next.Maximum && current.Base == next.Base && current.Boost == next.Boost &&
            current.Route?.Path == next.Route?.Path && current.Route?.Level == next.Route?.Level &&
            current.Entries.SequenceEqual(next.Entries)) return;
        if (next == null) filter = 0;
        else if (current == null && search.Length == 0 && next.Learned > 0) filter = 1;
        current = next;
        Rebuild();
    }

    private void Rebuild()
    {
        Breakdown = Forecast = Warning = "";
        if (current is { } ap)
        {
            string balance = ap.Used > ap.Maximum
                ? (de ? $"{ap.Used-ap.Maximum} AP über Budget" : $"{ap.Used-ap.Maximum} AP over budget")
                : (de ? $"{ap.Free} AP frei" : $"{ap.Free} AP free");
            Breakdown = de
                ? $"{balance} · Basis {ap.Base} (davon {ap.Boost} durch AP-Boost) · Accessoires +{ap.Maximum-ap.Base} · {ap.Enabled} eingeschaltet"
                : $"{balance} · Base {ap.Base} (includes {ap.Boost} from AP Boost) · Accessories +{ap.Maximum-ap.Base} · {ap.Enabled} enabled";
            if (ap.Form != 0) Breakdown += de
                ? $" · {ap.Suppressed} durch Form pausiert, AP bleiben belegt"
                : $" · {ap.Suppressed} suppressed by form, AP still reserved";
            if (ap.Route is { Next: { } step } route)
            {
                var reward = step.Abilities[(int)route.Path];
                int cost = AbilityCatalog.ById(reward.Id).Cost;
                Forecast = de
                    ? $"Stufe {step.Level} · {reward.De} ({cost} AP) · {ap.Empty} freie Plätze"
                    : $"Level {step.Level} · {reward.En} ({cost} AP) · {ap.Empty} slots free";
            }
            if (ap.Empty == 0) Warning = de
                ? "Alle 80 Plätze belegt. Ausschalten gibt nur AP frei. Eine weitere Fähigkeit braucht einen leeren Platz."
                : "All 80 slots are full. Disabling an ability only frees AP. Learning another needs an empty slot.";
            if (ap.FirstOverflow is { } blocked)
            {
                string name = blocked.Abilities[(int)ap.Route!.Path].Name(de);
                Warning = (Warning + " " + (de
                    ? $"Allein durch Stufenaufstiege fehlt auf Stufe {blocked.Level} der Platz für {name}."
                    : $"From levels alone, {name} would have no slot at level {blocked.Level}.")).Trim();
            }
        }
        var previous = selected;
        // Move off the previous row before replacing the list, even when both lists
        // select position zero. Otherwise WPF may keep a blank selection box.
        changing = true;
        try
        {
            selected = null;
            Changed(nameof(ChoiceIndex));
        }
        finally { changing = false; }
        bool Match(AbilityInfo a) => a.En.Contains(search.Trim(), StringComparison.OrdinalIgnoreCase) ||
            a.De.Contains(search.Trim(), StringComparison.OrdinalIgnoreCase) || a.Id.ToString().Contains(search.Trim());
        var comparer = StringComparer.Create(System.Globalization.CultureInfo.GetCultureInfo(de ? "de-DE" : "en-US"), true);
        Choices = filter == 0
            ? AbilityCatalog.All.Where(Match).OrderBy(a => a.Name(de), comparer)
                .Select(a => new AbilityChoice(a, null, false, $"{a.Name(de)} · {a.Cost} AP · ID {a.Id}")).ToArray()
            : (current?.Entries ?? []).Where(e => Match(e.Ability) && (filter == 1 || e.Enabled == (filter == 2)))
                .Select(e => new AbilityChoice(e.Ability, e.Index, e.Enabled,
                    $"#{e.Index+1} · {e.Ability.Name(de)} · {e.Ability.Cost} AP")).ToArray();
        Labels = Choices.Select(c => c.Label).ToArray();
        selected = Choices.FirstOrDefault(e => e.Index == previous?.Index && e.Ability.Id == previous?.Ability.Id)
            ?? Choices.FirstOrDefault();
        changing = true;
        try { Changed(nameof(Live), nameof(Summary), nameof(Breakdown), nameof(Forecast), nameof(Warning),
            nameof(SearchLabel), nameof(Filters), nameof(Filter), nameof(Choices), nameof(Labels), nameof(Selected), nameof(ChoiceIndex)); }
        finally { changing = false; }
        Describe();
    }

    private void Describe()
    {
        if (selected is not { } choice)
            Detail = de ? "Keine Treffer. Prüfe Suche und Filter." : "No results. Check the search and filter.";
        else
        {
            var a = choice.Ability;
            Detail = a.CarriesOver ? (de ? "Wird in Formen übernommen" : "Carried into forms")
                                    : (de ? "In Formen pausiert" : "Suppressed in forms");
            if (current is { } ap)
            {
                var copies = ap.Entries.Where(x => x.Ability.Id == a.Id).ToArray();
                var enabled = copies.Count(x => x.Enabled);
                string status = de ? $"{enabled}/{copies.Length} Kopien eingeschaltet" : $"{enabled}/{copies.Length} copies enabled";
                if (choice.Index.HasValue)
                    status = choice.Enabled ? (de ? "Eingeschaltet" : "Enabled") : (de ? "Ausgeschaltet" : "Disabled");
                Detail = status + " · " + Detail;
                if (choice.Index.HasValue && !choice.Enabled && a.Cost > 0)
                    Detail += a.Cost > ap.Free ? (de ? $" · {a.Cost-ap.Free} AP fehlen" : $" · short by {a.Cost-ap.Free} AP")
                                               : (de ? $" · danach {ap.Free-a.Cost} AP frei" : $" · {ap.Free-a.Cost} AP left");
            }
        }
        Changed(nameof(Detail));
    }
}
