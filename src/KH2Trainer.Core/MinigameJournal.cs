using System.Globalization;
using System.Text.Json;

namespace KH2Trainer.Core;

public sealed record MinigameTarget(int Id, int Slot, int World, string Unit, string NameEn, string NameDe, string TargetEn, string TargetDe)
{
    public string Name(bool german) => german ? NameDe : NameEn;
    public string Target(bool german) => german ? TargetDe : TargetEn;
}

public enum MinigameProgress { Hidden, Open, Achieved, Revealed }
public readonly record struct MinigameScore(MinigameProgress Progress, int Kind, uint Raw);

public static class MinigameJournal
{
    private static readonly Lazy<MinigameTarget[]> catalog = new(Load);
    public static IReadOnlyList<MinigameTarget> Targets => catalog.Value;

    private static MinigameTarget[] Load()
    {
        using var stream = typeof(MinigameJournal).Assembly.GetManifestResourceStream("KH2Trainer.Core.MinigameJournal.json")
            ?? throw new InvalidDataException("Missing minigame journal targets.");
        var rows = JsonSerializer.Deserialize<MinigameTarget[]>(stream) ?? [];
        if (rows.Length != 40 || !rows.Select(r=>r.Id).Order().SequenceEqual(Enumerable.Range(0,40)) ||
            rows.Select(r=>r.Slot).Distinct().Count()!=40 || rows.Any(r=>r.Unit is not ("time" or "swings" or "points")))
            throw new InvalidDataException("Invalid minigame journal targets.");
        return rows;
    }

    private static bool Whole(double value, long maximum) =>
        double.IsFinite(value) && value>=0 && value==Math.Truncate(value) && value<=maximum;

    public static bool TryRecord(double value, out MinigameScore score)
    {
        score=default;
        if(!Whole(value,(4L<<40)-1)) return false;
        long key=(long)value;
        var state=(MinigameProgress)(key>>40);
        int kind=(int)((key>>32)&255);
        uint raw=(uint)key;
        if(kind>6 || (kind<2 && (raw!=0 || state==MinigameProgress.Achieved)) ||
            ((state is MinigameProgress.Hidden or MinigameProgress.Revealed) && kind!=0))
            return false;
        score=new(state,kind,raw);
        return true;
    }

    public static string Status(MinigameProgress state, bool german) => state switch
    {
        MinigameProgress.Open => german ? "Offen" : "Open",
        MinigameProgress.Achieved => german ? "Erreicht" : "Achieved",
        MinigameProgress.Revealed => german ? "Nur im Tagebuch sichtbar" : "Revealed in the journal only",
        _ => german ? "Noch verborgen" : "Hidden"
    };

    public static string Best(MinigameTarget task, MinigameScore score, bool german)
    {
        if(score.Progress is MinigameProgress.Hidden or MinigameProgress.Revealed) return "—";
        if(score.Kind<2) return german ? "Noch kein Rekord" : "No record yet";
        var culture=CultureInfo.GetCultureInfo(german ? "de-DE" : "en-US");
        if(score.Kind==4)
        {
            uint totalSeconds=score.Raw/60;
            uint hundredths=(score.Raw%60)*100/60;
            string separator=culture.NumberFormat.NumberDecimalSeparator;
            return string.Create(CultureInfo.InvariantCulture,$"{totalSeconds/60}:{totalSeconds%60:00}{separator}{hundredths:00}");
        }
        string number=score.Raw.ToString("N0",culture);
        if(score.Kind==2) return (german ? "Runde " : "Round ") + number;
        return task.Unit switch
        {
            "points" => number+(german ? " Punkte" : " points"),
            "swings" => number+(german ? " Schläge" : " swings"),
            // The native quest comparator uses the raw count for non-timer records.
            _ => number+(german ? " (Wert ohne Zeitformat)" : " (untimed value)")
        };
    }

    public static bool TryHint(double packed, bool german, out string text) =>
        TryHint(packed,german,out text,includeMaterialReward:false);

    public static bool TryHint(double packed, bool german, out string text, bool includeMaterialReward)
    {
        text="";
        if(!Whole(packed,(7L<<38)-1)) return false;
        long code=(long)packed;
        int game=(int)(code&63)-1, kind=(int)(code>>38);
        uint raw=(uint)(code>>6);
        if(game is <0 or >39 || (kind<2 && raw!=0)) return false;
        var task=Targets.First(t=>t.Id==game);
        var best=Best(task,new(MinigameProgress.Open,kind,raw),german);
        text=$"{TreasureHints.WorldName(task.World,german)} · {task.Name(german)} · {task.Target(german)} · {best}";
        if(includeMaterialReward && MushroomPrizes.JournalReward(game,german) is string reward)
            text+=$" · {reward}";
        return true;
    }

    public static string HintText(double packed,bool german) => packed==0
        ? (german ? "Kein offenes gelistetes Minispielziel" : "No open listed minigame challenge")
        : TryHint(packed,german,out var text) ? text : "—";
}
