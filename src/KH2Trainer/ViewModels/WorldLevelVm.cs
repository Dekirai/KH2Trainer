using KH2Trainer.Core;

namespace KH2Trainer;

public sealed record WorldLevelLine(string World, string Battle, int BaseXp, string Evidence, string Example, bool Current);

public sealed class WorldLevelVm : Observable
{
    private WorldLevelField? observed;
    private int language = TreasureHints.GermanUi ? 0 : 1;
    private int reference = 1;
    private bool filter;
    private bool German => Language == 0;
    public bool Live => observed != null;
    public int Language
    {
        get => language;
        set { if (value is 0 or 1 && Set(ref language, value)) { Rebuild(); Changed(string.Empty); } }
    }
    public bool KnownOnly
    {
        get => filter;
        set { if ((!value || Live) && Set(ref filter, value)) Rebuild(); }
    }
    public IReadOnlyList<int> Levels { get; } = Enumerable.Range(1,99).ToArray();
    public int Reference
    {
        get => reference;
        set { if (value is >= 1 and <= 99 && Set(ref reference, value)) Changed(nameof(ReferenceText)); }
    }
    public string ReferenceLabel => German ? "Kampfstufe" : "Battle level";
    public string ReferenceText => German ? $"{WorldLevels.BaseXp(reference)} Basis-EXP" : $"{WorldLevels.BaseXp(reference)} base EXP";
    public string FilterLabel => German ? "Nur aktuelle Welt und Welten mit geöffneter Materialtruhe" : "Only current world and worlds with an opened material chest";
    public string WorldLabel => German ? "Welt" : "World";
    public string LevelLabel => German ? "Regulär" : "Regular";
    public string XpLabel => German ? "Basis-EXP" : "Base EXP";
    public string EvidenceLabel => German ? "Hinweis" : "Evidence";
    public string Note => German ?
        "Basis vor Gegner- und Schwierigkeitsfaktoren. Ab Stufe 50 bleibt sie bei 400. Eine geöffnete Materialtruhe belegt keinen aktuellen Zugang. * Ersatzwert bei fehlender Stufe." :
        "Base before enemy and difficulty factors. It stays at 400 from level 50. An opened material chest cannot confirm current access. * Fallback for an unset level.";
    public string Summary { get; private set; } = "";
    public string Advice { get; private set; } = "";
    public IReadOnlyList<WorldLevelLine> Rows { get; private set; } = [];

    public WorldLevelVm() => Rebuild();

    public void Publish(TrainerSnapshot frame)
    {
        var next = WorldLevelField.FromSnapshot(frame, unchecked((uint)Environment.TickCount));
        if (next == observed) return;
        observed = next;
        if (!Live) filter = false;
        Changed(nameof(Live), nameof(KnownOnly));
        Rebuild();
    }

    private void Rebuild()
    {
        if (observed is not {} sample)
        {
            Rows = [];
            Summary = German ? "Lade einen Spielstand für den Weltvergleich." : "Load a save to compare worlds.";
            Advice = German ? "Die EXP-Basis pro Kampfstufe kannst du hier nachschlagen." : "Look up the base EXP for each battle level below.";
        }
        else
        {
            string place = TreasureHints.WorldName(sample.World, German);
            string mode = sample.Fixed ? (German ? "Feste Stufe" : "Fixed level") : (German ? "Aktive Stufe" : "Active level");
            string prefix = sample.Sora is int level ? $"Sora Lv. {level} · " : "";
            Summary = $"{prefix}{place} · {mode} {sample.Active} · {WorldLevels.BaseXp(sample.Active)} {XpLabel}";
            if (!sample.CombatWorld)
                Advice = German ? "In dieser Welt gibt es keinen regulären Trainingstipp." : "No regular training suggestion in this world.";
            else if (sample.Nearest() is {} suggestion)
                Advice = (German ? "Tipp für Sora · " : "Tip for Sora · ") + suggestion.Tip(German);
            else if (sample.Sora == 99)
                Advice = German ? "Sora hat Stufe 99 erreicht." : "Sora reached level 99.";
            else if (sample.Sora == null)
                Advice = German ? "Für einen Tipp muss Soras Stufe feststehen." : "A suggestion requires a verified Sora level.";
            else
                Advice = German ? "Keine belegte Welt im Abstand von bis zu fünf Stufen." : "No known training world within five levels.";
            string? detail = sample.Fixed ? (German ? "Sonderstufe für diesen Kampf." : "Fixed level for this battle.")
                : sample.CombatWorld && sample.Regular != sample.Active
                    ? (German ? "Die aktuelle Stufe weicht vom neuen Weltwert ab." : "Active level differs from the recalculated world level.")
                    : null;
            if (detail != null) Advice = detail + " " + Advice;
            Rows = sample.Compare()
                .Where(r => !KnownOnly || r.Current || r.OpenedChest)
                .OrderByDescending(r => r.Current)
                .ThenBy(r => sample.Sora is int sora ? Math.Abs(sora - r.Level) : r.Level)
                .ThenBy(r => r.Level).ThenBy(r => r.Place.World)
                .Select(r => new WorldLevelLine(TreasureHints.WorldName(r.Place.World, German), r.Level + (r.RawLevel == 0 ? "*" : ""),
                    r.BaseXp, r.Current ? (German ? "Hier" : "Here") : r.OpenedChest ? (German ? "Truhe" : "Chest") : "—",
                    (German ? "Beispielgebiet · " : "Example area · ") + r.Place.Name(German), r.Current))
                .ToArray();
        }
        Changed(nameof(Summary), nameof(Advice), nameof(Rows));
    }
}
