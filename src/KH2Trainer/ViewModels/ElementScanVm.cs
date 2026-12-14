using KH2Trainer.Core;

namespace KH2Trainer;

public sealed class ElementScanVm : Observable
{
    public sealed record Row(string Name, string Raw, string Target, string Own, bool Highest, bool Zero);
    private ElementScan? scan;
    private int language = TreasureHints.GermanUi ? 0 : 1;
    public int Language
    {
        get => language;
        set { if (value is 0 or 1 && Set(ref language, value)) Refresh(); }
    }
    public bool HasTarget => scan != null;
    public string Summary { get; private set; } = "";
    public string Description { get; private set; } = "";
    public string Note => language == 0
        ? "Ziel gesamt = Element × Allgemein. Dein Faktor zählt separat, wenn der Treffer deine Werte nutzt. Heilung und Spezialregeln können abweichen."
        : "Target total = element × general. Your factor applies separately when the hit uses your stats. Healing and special rules may differ.";
    public Row Header => language == 0
        ? new("Element", "Ziel", "Ziel gesamt", "Dein Faktor", false, false)
        : new("Element", "Target", "Target total", "Your factor", false, false);
    public IReadOnlyList<Row> Rows { get; private set; } = [];
    public ElementScanVm() => Refresh();

    public void Publish(TrainerSnapshot frame)
    {
        var next = ElementScan.FromSnapshot(frame, unchecked((uint)Environment.TickCount));
        if (next == scan) return;
        scan = next;
        Refresh();
    }

    private void Refresh()
    {
        bool de = language == 0;
        Summary = de ? "Visiere einen lebenden Gegner manuell an." : "Manually lock on to a living enemy.";
        Description = "";
        Rows = [];
        if (scan is { } x)
        {
            Summary = x.Tip(de);
            string Pct(int value) => ElementScan.Percent(value*100,de);
            Description = de ? $"Parameter {x.Parameter} · Allgemein {Pct(x.General)}" :
                               $"Parameter {x.Parameter} · General {Pct(x.General)}";
            if (x.Users > 1) Description += de ? $" · Geteilter Status ({x.Users})" : $" · Shared status ({x.Users})";
            Rows = Enumerable.Range(0,6).Select(i => new Row(ElementScan.Name(i,de), Pct(x.Raw(i)),
                ElementScan.Percent(x.BasisPoints(i),de), x.PlayerFactor(i) is int factor ? Pct(factor) : "—",
                (x.TopMask & (1<<i)) != 0 && x.TopMask != 63, x.BasisPoints(i)==0)).ToArray();
        }
        Changed(nameof(HasTarget),nameof(Summary),nameof(Description),nameof(Note),nameof(Header),nameof(Rows));
    }
}
