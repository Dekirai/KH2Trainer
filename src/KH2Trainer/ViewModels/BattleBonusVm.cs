using KH2Trainer.Core;

namespace KH2Trainer;

public sealed class BattleBonusVm : Observable
{
    private BattleBonusField sample;
    private int language = TreasureHints.GermanUi ? 0 : 1;
    private int world, selected, offlineMode;
    private bool German => Language == 0;
    public bool Offline => sample.Difficulty == null;
    public int Language
    {
        get => language;
        set { if (value is 0 or 1 && Set(ref language, value)) { Localize(); Changed(string.Empty); } }
    }

    public IReadOnlyList<ChecklistWorldChoice> Worlds { get; } = BattleBonuses.Missions
        .Select(m => m.World).Distinct().Order().Prepend(0).Select(id => new ChecklistWorldChoice(id)).ToArray();
    public IReadOnlyList<ChecklistWorldChoice> Battles { get; private set; } = [];
    public int World
    {
        get => world;
        set
        {
            if (!Worlds.Any(w => w.Id == value) || !Set(ref world, value)) return;
            Battles = BattleBonuses.Missions.Where(m => m.World == world).OrderBy(m => m.Mission)
                .Select(m => new ChecklistWorldChoice(m.Mission)).ToArray();
            selected = Battles.FirstOrDefault()?.Id ?? 0;
            Localize();
            Changed(nameof(Battles), nameof(Selected), nameof(Manual));
        }
    }
    public int Selected
    {
        get => selected;
        set { if (Battles.Any(m => m.Id == value) && Set(ref selected, value)) Rebuild(); }
    }
    public bool Manual => world != 0;
    public string BaseMode => German ? "Anfänger / Normal / Profi" : "Beginner / Standard / Proud";
    public string CriticalMode => German ? "Veteran" : "Critical";
    public int Mode
    {
        get => sample.Difficulty is int d ? (d == 3 ? 1 : 0) : offlineMode;
        set { if (Offline && value is 0 or 1 && Set(ref offlineMode, value)) Rebuild(); }
    }
    public string Summary { get; private set; } = "";
    public string Shared { get; private set; } = "";
    public IReadOnlyList<string> Rows { get; private set; } = [];

    public BattleBonusVm() => Localize();

    private void Localize()
    {
        foreach (var choice in Worlds)
            choice.Name = choice.Id == 0 ? (German ? "Aktueller Kampf" : "Current battle") : TreasureHints.WorldName(choice.Id, German);
        foreach (var choice in Battles)
            choice.Name = BattleBonuses.Find(choice.Id)!.Name(German);
        Rebuild();
    }

    public void Publish(TrainerSnapshot frame)
    {
        var next = BattleBonusField.FromSnapshot(frame, unchecked((uint)Environment.TickCount));
        if (next == sample) return;
        sample = next;
        Changed(nameof(Offline), nameof(Mode));
        Rebuild();
    }

    private void Rebuild()
    {
        var battle = Manual ? BattleBonuses.Find(Selected) : sample.Active;
        Shared = "";
        if (battle == null)
        {
            Rows = [];
            Summary = German ? "Wähle eine Welt oder starte einen Kampf mit Bonus." : "Choose a world or start a battle with a bonus.";
        }
        else
        {
            var status = sample.Received(battle) switch
            {
                true => German ? "Bereits erhalten" : "Already received",
                false => German ? "Noch offen" : "Not yet received",
                null => German ? "Vorschau ohne Spielstand" : "Preview without save data"
            };
            string room = German ? battle.RoomDe : battle.RoomEn;
            string name = battle.Name(German);
            Summary = name.EndsWith(room, StringComparison.Ordinal) ? $"{name} · {status}" : $"{name} · {room} · {status}";
            var other = BattleBonuses.Missions.FirstOrDefault(m => m.Mission != battle.Mission && m.Bonus == battle.Bonus);
            if (other != null)
                Shared = German ? $"Einmaliger Bonus, geteilt mit {other.De}." : $"One-time bonus shared with {other.En}.";
            Rows = battle.Rewards.Select(r => r.Description(Mode == 1, German)).ToArray();
        }
        Changed(nameof(Summary), nameof(Rows), nameof(Shared));
    }
}
