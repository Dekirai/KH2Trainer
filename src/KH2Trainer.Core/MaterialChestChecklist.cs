namespace KH2Trainer.Core;

public sealed record ChecklistChest(int Id, int MaskIndex, SourceMaterial Material);
public sealed record ChecklistRoom(SourceRoom Place, IReadOnlyList<ChecklistChest> Chests)
{
    public int Opened(MaterialChestFlags flags) => Chests.Count(chest => flags.Open(chest.MaskIndex));

    public string Assignment(MaterialChestFlags flags, bool german)
    {
        var pending = Chests.Where(chest => !flags.Open(chest.MaskIndex)).ToArray();
        if (pending.Length == 0) return "";
        var contents = pending.GroupBy(chest => chest.Material.Id).Select(group => group.Count() == 1
            ? group.First().Material.Name(german) : $"{group.Count()}× {group.First().Material.Name(german)}");
        string task = german
            ? (pending.Length == 1 ? "Öffne 1 Materialtruhe" : $"Öffne {pending.Length} Materialtruhen")
            : (pending.Length == 1 ? "Open 1 material chest" : $"Open {pending.Length} material chests");
        return $"{Place.Location(german)} · {task} · {string.Join(", ", contents)}";
    }
}

public static class MaterialChestChecklist
{
    private static readonly IReadOnlyDictionary<int, ChecklistRoom[]> grouped = Build();
    public static IReadOnlyList<int> Worlds { get; } = grouped.Keys.Order().ToArray();

    private static IReadOnlyDictionary<int, ChecklistRoom[]> Build()
    {
        var materials = MaterialSources.Materials.ToDictionary(material => material.Id);
        // The native publisher packs the 160 chests in ascending opened-bit order.
        var rooms = MaterialSources.Chests.Select((chest, index) => (chest, index))
            .GroupBy(entry => entry.chest.RoomKey)
            .Select(room => new ChecklistRoom(MaterialSources.Place(room.Key), room.Select(entry =>
                new ChecklistChest(entry.chest.Id, entry.index, materials[entry.chest.Item])).ToArray()));
        return rooms.GroupBy(room => room.Place.World).ToDictionary(world => world.Key,
            world => world.OrderBy(room => room.Place.Room).ToArray());
    }

    public static IReadOnlyList<ChecklistRoom> Rooms(int world) =>
        grouped.TryGetValue(world, out var rooms) ? rooms : [];

    public static IReadOnlyList<ChecklistRoom> Targets(MaterialField field)
    {
        if (field.World is not int world || field.Room is not int current || field.Chests is not {} flags) return [];
        var remaining = Rooms(world).Where(room => room.Opened(flags) < room.Chests.Count).ToArray();
        var local = remaining.FirstOrDefault(room => room.Place.Room == current);
        return local is null ? remaining : [local];
    }
}
