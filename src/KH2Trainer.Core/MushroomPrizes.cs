using System.Text.Json;

namespace KH2Trainer.Core;

public static class MushroomPrizes
{
    private sealed record Challenge(int GameId, bool Timed, int JournalTarget, int[] Thresholds, int? NormalScoreLimit);
    private sealed record Material(int Id, string English, string German);
    private sealed record Rules(Challenge[] Challenges, Material[] Materials, int[][] Awards);
    private static readonly Lazy<Rules> Data = new(Load);

    private static Rules Load()
    {
        using var stream=typeof(MushroomPrizes).Assembly.GetManifestResourceStream("KH2Trainer.Core.MushroomPrizes.json")
            ?? throw new InvalidDataException("Missing Mushroom XIII material data.");
        var data=JsonSerializer.Deserialize<Rules>(stream) ?? throw new InvalidDataException("Invalid Mushroom XIII data.");
        if(data.Challenges.Length!=12 || !data.Challenges.Select(x=>x.GameId).SequenceEqual(Enumerable.Range(28,12)) ||
           !data.Materials.Select(x=>x.Id).SequenceEqual(new[]{580,581,582,583}) ||
           data.Awards.Length!=5 || data.Awards.Any(a=>a.Length!=4 || a.Any(n=>n<0)) ||
           data.Challenges.Any(c=>c.Thresholds.Length!=5 || c.JournalTarget!=c.Thresholds[3] ||
               !c.Thresholds.Zip(c.Thresholds.Skip(1),(a,b)=>c.Timed?a>b:a<b).All(ok=>ok)))
            throw new InvalidDataException("Unexpected Mushroom XIII challenge or material tiers.");
        return data;
    }

    private static string MaterialName(int index,bool german) =>
        german ? Data.Value.Materials[index].German : Data.Value.Materials[index].English;

    public static IEnumerable<MaterialSourceLine> Sources(int itemId, bool german, int? world = null)
    {
        var data = Data.Value;
        int material = Array.FindIndex(data.Materials, m => m.Id == itemId);
        if (material < 0) yield break;
        int tier = Array.FindIndex(data.Awards, amounts => amounts[material] > 0);
        if (tier < 0) yield break;
        foreach (var challenge in data.Challenges)
        {
            int target = challenge.Thresholds[tier];
            if (challenge.NormalScoreLimit is int cap && target > cap) continue;
            var game = MinigameJournal.Targets.Single(t => t.Id == challenge.GameId);
            if (world.HasValue && game.World != world.Value) continue;
            string condition = challenge.Timed ? $"≤ {target} s" : german ? $"≥ {target} Punkte" : $"≥ {target} points";
            yield return new MaterialSourceLine(german ? "Minispiel" : "Minigame", game.Name(german),
                $"{TreasureHints.WorldName(game.World, german)} · {condition}");
        }
    }

    public static IReadOnlyList<string> Tiers(int gameId,bool german)
    {
        if(gameId is <28 or >39) return Array.Empty<string>();
        var data=Data.Value;
        var challenge=data.Challenges[gameId-28];
        string comparison=challenge.Timed?"≤":"≥";
        string unit=challenge.Timed?"s":german?"Punkte":"points";
        return challenge.Thresholds.Where(threshold=>!challenge.NormalScoreLimit.HasValue || threshold<=challenge.NormalScoreLimit.Value).Select((threshold,tier)=>
        {
            var amounts=data.Awards[tier].Select((count,index)=>count==0?null:$"{count}× {MaterialName(index,german)}");
            return $"{comparison} {threshold} {unit} · {string.Join(", ",amounts.Where(value=>value is not null))}";
        }).ToArray();
    }

    public static string? LimitNote(int gameId,bool german)
    {
        if(gameId is <28 or >39) return null;
        var challenge=Data.Value.Challenges[gameId-28];
        if(challenge.NormalScoreLimit is not int limit) return null;
        int highest=challenge.Thresholds.Last(t=>t<=limit);
        return german ? $"Der Versuch endet bei {limit} Punkten. Die höchste erreichbare Materialstufe beginnt bei {highest} Punkten." :
            $"The attempt ends at {limit} points. The highest reachable material tier starts at {highest} points.";
    }

    public static string? JournalReward(int gameId,bool german)
    {
        if(gameId is <28 or >39) return null;
        var data=Data.Value;
        var challenge=data.Challenges[gameId-28];
        int tier=Array.IndexOf(challenge.Thresholds,challenge.JournalTarget);
        var amounts=data.Awards[tier];
        int highest=Array.FindLastIndex(amounts,count=>count>0);
        string material=$"{amounts[highest]}× {MaterialName(highest,german)}";
        return german ? $"Am Tagebuchziel gibt es unter anderem {material}." :
            $"The journal target awards {material} among its materials.";
    }
}
