using KH2Trainer.Core;

namespace KH2Trainer;

public sealed class ChecklistWorldChoice(int id) : Observable
{
    private string name = "";
    public int Id { get; } = id;
    public string Name { get => name; internal set => Set(ref name, value); }
}

public sealed record ChestChecklistRoomRow(string Heading, IReadOnlyList<string> Contents);

public sealed class ChestChecklistVm : Observable
{
    private MaterialField currentField = MaterialField.Offline;
    private int language = TreasureHints.GermanUi ? 0 : 1;
    private int world;
    private bool onlyUnopened;
    private bool German => Language == 0;
    public IReadOnlyList<ChecklistWorldChoice> Worlds { get; } =
        new[] {0}.Concat(MaterialChestChecklist.Worlds).Select(id => new ChecklistWorldChoice(id)).ToArray();
    public int World
    {
        get => world;
        set { if ((value == 0 || MaterialChestChecklist.Worlds.Contains(value)) && Set(ref world, value)) Rebuild(); }
    }
    public int Language
    {
        get => language;
        set { if (value is 0 or 1 && Set(ref language, value)) { Localize(); Changed(string.Empty); } }
    }
    public bool OnlyUnopened
    {
        get => onlyUnopened;
        set { if ((!value || HasProgress) && Set(ref onlyUnopened, value)) Rebuild(); }
    }
    public bool HasProgress => currentField.Chests.HasValue;
    public string FilterLabel => German ? "Nur ungeöffnete Truhen" : "Unopened chests only";
    public string Summary { get; private set; } = "";
    public IReadOnlyList<ChestChecklistRoomRow> Rooms { get; private set; } = [];

    public ChestChecklistVm() => Localize();

    private void Localize()
    {
        foreach (var choice in Worlds)
            choice.Name = choice.Id == 0 ? (German ? "Aktuelle Welt" : "Current world") : TreasureHints.WorldName(choice.Id, German);
        Rebuild();
    }

    public void Publish(TrainerSnapshot snapshot)
    {
        var next = MaterialField.FromSnapshot(snapshot, unchecked((uint)Environment.TickCount), chestsOnly:true);
        if (next.World == currentField.World && next.Room == currentField.Room && next.Chests == currentField.Chests) return;
        currentField = next;
        if (!HasProgress) onlyUnopened = false;
        Changed(nameof(HasProgress), nameof(OnlyUnopened));
        Rebuild();
    }

    private void Rebuild()
    {
        int? observedWorld = currentField.World is >= 1 and <= 18 ? currentField.World : null;
        int? selected = World == 0 ? observedWorld : World;
        var rows = new List<ChestChecklistRoomRow>();
        var rooms = selected.HasValue ? MaterialChestChecklist.Rooms(selected.Value) : [];
        int total = rooms.Sum(room => room.Chests.Count);
        int? opened = currentField.Chests is {} flags ? rooms.Sum(room => room.Opened(flags)) : null;
        if (selected is not int worldId)
            Summary = German ? "Wähle eine Welt für die Truhenliste." : "Choose a world to browse its material chests.";
        else
        {
            string place = TreasureHints.WorldName(worldId, German);
            Summary = total == 0
                ? (German ? $"{place} · Keine Materialtruhen im Original." : $"{place} · No original material chests.")
                : opened is int clear
                    ? (German ? $"{place} · {clear}/{total} Materialtruhen geöffnet" : $"{place} · {clear}/{total} material chests opened")
                    : (German ? $"{place} · {total} Materialtruhen im Original" : $"{place} · {total} original material chests");
            foreach (var room in rooms.OrderByDescending(r => worldId == currentField.World && r.Place.Room == currentField.Room))
            {
                var contents = new List<string>();
                foreach (var chest in room.Chests)
                {
                    bool? open = currentField.Chests?.Open(chest.MaskIndex);
                    if (OnlyUnopened && open == true) continue;
                    string item = chest.Material.Name(German);
                    string prefix = German ? "Truhe" : "Chest";
                    string state = open switch { true => German ? " · geöffnet" : " · opened",
                        false => German ? " · ungeöffnet" : " · unopened", _ => "" };
                    contents.Add($"{prefix} #{chest.Id} · {item}{state}");
                }
                if (contents.Count == 0) continue;
                string heading = room.Place.Name(German);
                if (currentField.Chests is {} observed)
                    heading += German ? $" · {room.Opened(observed)}/{room.Chests.Count} geöffnet" : $" · {room.Opened(observed)}/{room.Chests.Count} opened";
                rows.Add(new(heading, contents));
            }
        }
        Rooms = rows;
        Changed(nameof(Rooms),nameof(Summary));
    }
}
