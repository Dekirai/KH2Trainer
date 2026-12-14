using System.ComponentModel;
using System.Globalization;
using System.Windows.Data;
using KH2Trainer.Core;

namespace KH2Trainer;

public sealed class SourceChoice(SourceMaterial material) : Observable
{
    private string name = "";
    public SourceMaterial Material { get; } = material;
    public string Name { get => name; internal set => Set(ref name, value); }
}

public sealed class MaterialSourcesVm : Observable
{
    private readonly SourceChoice[] all = MaterialSources.SearchItems.Select(m => new SourceChoice(m)).ToArray();
    private MaterialField currentField = MaterialField.Offline;
    private int language = TreasureHints.GermanUi ? 0 : 1;
    private string query = "";
    private bool hideOpened;
    private bool currentWorldOnly;
    private int sourceType;
    public ListCollectionView Choices { get; }
    public SourceChoice? Selected => Choices.CurrentItem as SourceChoice;
    public IReadOnlyList<MaterialSourceLine> Rows { get; private set; } = [];
    public bool HasChestStatus => currentField.Chests.HasValue;
    public bool HasCurrentWorld => currentField.World is >= 1 and <= 18;
    public int SourceType
    {
        get => sourceType;
        set { if (value is >= 0 and <= (int)MaterialSourceKind.Synthesis && Set(ref sourceType, value)) Rebuild(); }
    }
    public bool CurrentWorldOnly
    {
        get => currentWorldOnly;
        set { if ((!value || HasCurrentWorld) && Set(ref currentWorldOnly, value)) Rebuild(); }
    }
    public int Language
    {
        get => language;
        set { if (value is 0 or 1 && Set(ref language, value)) { Filter(); Changed(string.Empty); } }
    }
    private bool German => Language == 0;
    public string Query { get => query; set { if (Set(ref query, value ?? "")) Filter(); } }
    public bool HideOpened
    {
        get => hideOpened;
        set { if ((!value || HasChestStatus) && Set(ref hideOpened, value)) Rebuild(); }
    }
    public string SearchLabel => German ? "Material oder Ausrüstung suchen" : "Find a material or equipment drop";
    public string HideOpenedLabel => German ? "Geöffnete Truhen ausblenden" : "Hide opened chests";
    public string CurrentWorldLabel => German ? "Nur aktuelle Welt" : "Current world only";
    public string? CurrentWorldName => HasCurrentWorld ? TreasureHints.WorldName(currentField.World!.Value, German) : null;
    public string[] SourceTypeLabels => German ? TypesDe : TypesEn;
    private static readonly string[] TypesDe = ["Alle Quellen", "Gegner", "Truhen", "Händler", "Minispiele", "Synthese"];
    private static readonly string[] TypesEn = ["All sources", "Enemies", "Chests", "Shops", "Minigames", "Synthesis"];
    public string? Summary { get; private set; }
    public string? EmptyMessage => Rows.Count != 0 ? null : Selected == null
        ? (German ? "Kein passender Gegenstand." : "No matching item.")
        : (German ? "Für diese Auswahl sind keine weiteren Quellen belegt." : "No other verified sources match this selection.");
    public string? EncounterNote => Selected != null && Rows.Any(r => r.Kind == (German ? "Gegner" : "Enemy"))
        ? (German ? "Die Räume stammen aus den Kampfprogrammen des Originals. Welche Gegner erscheinen, hängt vom Spielfortschritt und Kampf ab."
                  : "Rooms come from the original battle programs. Encounters depend on story progress and the active battle.") : null;

    public MaterialSourcesVm()
    {
        Choices = new ListCollectionView(all);
        Choices.SortDescriptions.Add(new SortDescription(nameof(SourceChoice.Name), ListSortDirection.Ascending));
        Choices.CurrentChanged += (_, _) => { Changed(nameof(Selected)); Rebuild(); };
        Filter();
    }

    private void Filter()
    {
        var selected = Selected;
        string search = Query.Trim();
        static string Fold(string name) => name.Replace('´', '\'').Replace('’', '\'');
        bool Matches(string name) => CultureInfo.InvariantCulture.CompareInfo.IndexOf(Fold(name), Fold(search),
            CompareOptions.IgnoreCase | CompareOptions.IgnoreNonSpace) >= 0;
        using (Choices.DeferRefresh())
        {
            foreach (var choice in all) choice.Name = choice.Material.Name(German);
            Choices.Culture = CultureInfo.GetCultureInfo(German ? "de-DE" : "en-US");
            Choices.Filter = o => o is SourceChoice c && (Matches(c.Material.De) || Matches(c.Material.En));
        }
        if (selected != null && Choices.Contains(selected)) Choices.MoveCurrentTo(selected);
        else Choices.MoveCurrentToFirst();
        Changed(nameof(Selected));
        Rebuild();
    }

    public void ShowFor(int materialId, int displayLanguage)
    {
        Language = displayLanguage;
        Query = "";
        var choice = all.SingleOrDefault(c => c.Material.Id == materialId);
        if (choice != null)
        {
            SourceType = (int)MaterialSourceKind.All;
            CurrentWorldOnly = false;
            HideOpened = false;
            Choices.MoveCurrentTo(choice);
        }
    }

    public void Publish(TrainerSnapshot snapshot)
    {
        var updated = MaterialField.FromSnapshot(snapshot, unchecked((uint)Environment.TickCount));
        var selected = Selected?.Material;
        bool same = currentField.World == updated.World && currentField.Room == updated.Room && currentField.Chests == updated.Chests &&
                    currentField.Shops == updated.Shops && currentField.DropOdds == updated.DropOdds && (selected == null || currentField.Stock(selected) == updated.Stock(selected));
        currentField = updated;
        if (same) return;
        if (!HasChestStatus) hideOpened = false;
        if (!HasCurrentWorld) currentWorldOnly = false;
        Changed(nameof(HasChestStatus), nameof(HideOpened), nameof(HasCurrentWorld), nameof(CurrentWorldOnly), nameof(CurrentWorldName));
        Rebuild();
    }

    private void Rebuild()
    {
        if (Selected?.Material is SourceMaterial material)
        {
            Rows = MaterialSources.Describe(material, German, currentField, HideOpened,
                (MaterialSourceKind)SourceType, CurrentWorldOnly ? currentField.World : null);
            Summary = currentField.Stock(material) is int amount
                ? (German ? $"Mogry-Lager · {amount}× {material.De}" : $"Workshop · {amount}× {material.En}")
                : (German ? "Fundorte im Originalspiel" : "Sources in the original game");
        }
        else { Rows = []; Summary = null; }
        Changed(nameof(Rows), nameof(Summary), nameof(EmptyMessage), nameof(EncounterNote));
    }
}
