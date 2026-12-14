using System.Globalization;
using System.Text.Json;

namespace KH2Trainer.Core;

public static class TreasureHints
{
    private sealed record Label(string En, string De, string? AlternateEn = null, string? AlternateDe = null);
    private sealed record Location(int World, int Room, string En, string De);
    private sealed record Names(Dictionary<int, Label> Worlds, Dictionary<int, Location> Locations, Dictionary<int, Label> Items);
    private static readonly Lazy<Names> names = new(Load);

    private static Names Load()
    {
        using var stream = typeof(TreasureHints).Assembly.GetManifestResourceStream("KH2Trainer.Core.TreasureNames.json")
            ?? throw new InvalidDataException("The treasure location dictionary is missing.");
        var data = JsonSerializer.Deserialize<Names>(stream, new JsonSerializerOptions { PropertyNameCaseInsensitive = true });
        return data is { Locations.Count: 317, Items.Count: > 0 } ? data : throw new InvalidDataException("Invalid treasure location dictionary.");
    }

    public static bool GermanUi => CultureInfo.CurrentUICulture.TwoLetterISOLanguageName == "de";

    public static string WorldName(int world, bool german)
    {
        if (names.Value.Worlds.TryGetValue(world, out var label))
        {
            string primary = german ? label.De : label.En;
            string? other = german ? label.AlternateDe : label.AlternateEn;
            return string.IsNullOrEmpty(other) ? primary : $"{primary} / {other}";
        }
        // Neither world 1 nor Atlantica has original physical treasure rows.
        return world switch { 1 => "End of Sea", 11 => "Atlantica", _ => german ? $"Welt {world}" : $"World {world}" };
    }

    public static bool TryDescribe(double packed, bool german, out string text)
    {
        text = string.Empty;
        if (!double.IsFinite(packed) || packed != Math.Truncate(packed) || packed <= 0 || packed > 412 * 65536 - 1) return false;
        int value = (int)packed;
        int item = value & 0xFFFF;
        if (item == 0 || !names.Value.Locations.TryGetValue(value >> 16, out var place)) return false;
        string itemName = names.Value.Items.TryGetValue(item, out var label) ? (german ? label.De : label.En)
            : german ? $"Gegenstand #{item}" : $"Item #{item}";
        string room = german ? place.De : place.En;
        text = $"{WorldName(place.World, german)} · {room} · {itemName}";
        return true;
    }

    public static string HintValue(double packed, bool german)
    {
        if (packed == 0) return german ? "Keine ungeöffnete Truhe gelistet" : "No listed chest remaining";
        return TryDescribe(packed, german, out var text) ? text : "—";
    }
}
