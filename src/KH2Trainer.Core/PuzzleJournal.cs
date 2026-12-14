using System.Text.Json;

namespace KH2Trainer.Core;

public static class PuzzleJournal
{
    private sealed record Place(string English, string German);
    private static readonly Lazy<Place[]> Hints = new(LoadHints);

    private static Place[] LoadHints()
    {
        using var stream = typeof(PuzzleJournal).Assembly.GetManifestResourceStream("KH2Trainer.Core.PuzzleHints.json")
            ?? throw new InvalidDataException("Puzzle location labels are missing.");
        var rows = JsonSerializer.Deserialize<Place[]>(stream) ?? [];
        if (rows.Length != 158 || rows.Any(r => r is null || string.IsNullOrWhiteSpace(r.English) || string.IsNullOrWhiteSpace(r.German)))
            throw new InvalidDataException("Incomplete retail puzzle locations.");
        return rows;
    }

    // The bridge publishes one-based indices only after matching the loaded placement table.
    public static string? Hint(double? ordinal, bool german)
    {
        if (ordinal is not double n || !double.IsFinite(n) || n != Math.Truncate(n) || n < 1 || n > 158) return null;
        var row = Hints.Value[(int)n-1];
        return german ? row.German : row.English;
    }
}
