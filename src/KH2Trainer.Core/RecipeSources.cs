using System.Text.Json;

namespace KH2Trainer.Core;

public sealed record RecipePlace(int World, int Room, string En, string De);

public sealed record RecipeSource(int Ordinal, int Id, string En, string De, string ProductEn, string ProductDe,
    string Kind, RecipePlace[] Places, string SourceEn, string SourceDe)
{
    public string Name(bool german) => german ? De : En;
    public string Product(bool german) => german ? ProductDe : ProductEn;

    public string Origin(bool german)
    {
        string source = german ? SourceDe : SourceEn;
        if (Kind == "puzzle") return german
            ? $"Setze das 12-teilige Puzzle „{source}“ in Jiminys Tagebuch zusammen."
            : $"Complete the 12-piece “{source}” puzzle in Jiminy’s Journal.";
        string action = Kind == "chest" ? (german ? "Schatztruhe" : "Treasure chest")
            : german ? $"Besiege die Abwesende Silhouette von {source}" : $"Defeat {source}’s Absent Silhouette";
        string location = string.Join(" / ", Places.Select(p =>
            TreasureHints.WorldName(p.World, german) + " · " + (german ? p.De : p.En)).Distinct());
        return $"{action} · {location}";
    }

    public string Hint(bool german) => $"{Name(german)} → {Product(german)} · {Origin(german)}";
}

public static class RecipeSources
{
    private static readonly IReadOnlyDictionary<int, RecipeSource> ByOrdinal = Load();
    public static IEnumerable<RecipeSource> All => ByOrdinal.Values;
    public static RecipeSource? ForRecipe(int ordinal) => ByOrdinal.GetValueOrDefault(ordinal);

    private static Dictionary<int, RecipeSource> Load()
    {
        using var stream = typeof(RecipeSources).Assembly.GetManifestResourceStream("KH2Trainer.Core.RecipeSources.json")
            ?? throw new InvalidDataException("Missing original recipe sources.");
        var rows = JsonSerializer.Deserialize<RecipeSource[]>(stream) ?? [];
        if (rows.Length != 16 || rows.Any(r => r.Ordinal is < 0 or >= 30 || r.Places == null ||
            string.IsNullOrWhiteSpace(r.En) || string.IsNullOrWhiteSpace(r.De) ||
            r.Kind switch {
                "puzzle" => r.Places.Length != 0 || r.SourceEn.Length == 0 || r.SourceDe.Length == 0,
                "chest" => r.Places.Length != 1,
                "silhouette" => r.Places.Length is < 1 or > 2 || r.SourceEn.Length == 0 || r.SourceDe.Length == 0,
                _ => true
            }) || rows.Select(r => r.Id).Distinct().Count() != rows.Length)
            throw new InvalidDataException("Unexpected original recipe locations.");
        return rows.ToDictionary(r => r.Ordinal);
    }

    public static IReadOnlyList<RecipeSource> Unregistered(MaterialField field)
    {
        if (field.RegisteredRecipes is not uint registered) return [];
        var remaining = All.Where(r => (registered & (1u << r.Ordinal)) == 0)
            .GroupBy(r => r.Places.Any(p => p.World == field.World && p.Room == field.Room) ? 2 :
                r.Places.Any(p => p.World == field.World) ? 1 : 0)
            .OrderByDescending(group => group.Key).FirstOrDefault();
        return remaining?.ToArray() ?? [];
    }
}
