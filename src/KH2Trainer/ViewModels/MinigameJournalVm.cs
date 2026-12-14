using KH2Trainer.Core;

namespace KH2Trainer;

public sealed class MinigameChoice : Observable
{
    private string label="";
    public string Label { get=>label; internal set=>Set(ref label,value); }
}

public sealed class MinigameJournalVm : Observable
{
    private readonly MinigameScore?[] scores = new MinigameScore?[40];
    private int index;
    private bool german = TreasureHints.GermanUi;
    private IReadOnlyList<string> materialTiers = [];
    private readonly MinigameChoice[] choices = MinigameJournal.Targets.Select(_=>new MinigameChoice()).ToArray();
    public MinigameJournalVm() { RebuildChoices(); RefreshMaterials(); }
    private MinigameTarget Current => MinigameJournal.Targets[index];
    public IReadOnlyList<MinigameChoice> Choices => choices;
    public int Language
    {
        get => german?0:1;
        set
        {
            if(value is <0 or >1 || german==(value==0)) return;
            german=value==0;
            RebuildChoices();
            RefreshMaterials();
            Changed(string.Empty);
        }
    }
    public int Index
    {
        get => index;
        set
        {
            if(value<0 || value>=choices.Length || !Set(ref index,value)) return;
            RefreshMaterials();
            Changed(string.Empty);
        }
    }
    public IReadOnlyList<string> MaterialTiers => materialTiers;
    public bool HasMaterialTiers => materialTiers.Count>0;
    public string? MaterialLimitNote { get; private set; }
    public bool HasMaterialLimitNote => MaterialLimitNote is not null;
    public string MaterialsLabel => german ? "Materialstufen im normalen Spiel" : "Standard material rewards";
    private void RefreshMaterials()
    {
        materialTiers=MushroomPrizes.Tiers(Current.Id,german);
        MaterialLimitNote=MushroomPrizes.LimitNote(Current.Id,german);
    }

    private void RebuildChoices()
    {
        for(int i=0;i<choices.Length;++i)
        {
            var t=MinigameJournal.Targets[i];
            choices[i].Label=$"{TreasureHints.WorldName(t.World,german)} · {t.Name(german)}";
        }
    }

    public string Summary
    {
        get
        {
            if(!HasRecords) return german ? "Originalziele" : "Original targets";
            int completed=scores.Count(s=>s?.Progress==MinigameProgress.Achieved);
            int open=scores.Count(s=>s?.Progress==MinigameProgress.Open);
            return german ? $"{completed} erreicht · {open} offen" : $"{completed} achieved · {open} open";
        }
    }
    public bool HasRecords => scores.Any(s=>s.HasValue);
    public string Target => Current.Target(german);
    public string Best => scores[Current.Id] is MinigameScore s ? MinigameJournal.Best(Current,s,german) : "—";
    public string Status => scores[Current.Id] is MinigameScore s ? MinigameJournal.Status(s.Progress,german) : "—";
    public string BestLabel => german ? "Bisheriger Rekord" : "Personal best";
    public string TargetLabel => german ? "Jiminys Ziel" : "Jiminy’s target";
    public void Publish(TrainerSnapshot snapshot)
    {
        bool fresh=snapshot.ProtocolVersion==BridgeProtocol.Version && snapshot.SceneReady &&
            GameplayState.HasFreshPublication(snapshot,unchecked((uint)Environment.TickCount));
        bool changed=false;
        foreach(var t in MinigameJournal.Targets)
        {
            MinigameScore? next=fresh && snapshot.Supports(t.Slot) && snapshot.HasValue(t.Slot) &&
                MinigameJournal.TryRecord(snapshot.Values[t.Slot],out var score) ? score : null;
            if(next==scores[t.Id]) continue;
            scores[t.Id]=next;
            changed=true;
        }
        if(changed) Changed(string.Empty);
    }
}
