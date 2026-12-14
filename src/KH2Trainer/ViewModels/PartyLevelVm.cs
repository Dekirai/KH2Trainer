using KH2Trainer.Core;

namespace KH2Trainer;

public sealed record PartyLevelLine(string Name,string Level,string Left,string Gain,bool First);
public sealed record PartyMemberChoice(int Id,string Name);

public sealed class PartyLevelVm : Observable
{
    private PartyGrowth? party;
    private EnemyExperience? enemy;
    private int language = TreasureHints.GermanUi ? 0 : 1;
    private int who = 1, rank = 2;
    private bool critical;
    private bool De => language == 0;
    public int Language
    {
        get => language;
        set { if (value is 0 or 1 && Set(ref language,value)) Refresh(true); }
    }
    public int Who
    {
        get => who;
        set { if (value is >=1 and <=15 && Set(ref who,value)) Reference(); }
    }
    public int Rank
    {
        get => rank;
        set { if (value is >=2 and <=99 && Set(ref rank,value)) Reference(); }
    }
    public bool Critical
    {
        get => critical;
        set { if (Set(ref critical,value)) Reference(); }
    }
    public bool Live => party != null;
    public string Summary { get; private set; } = "";
    public string Note { get; private set; } = "";
    public string Preview { get; private set; } = "";
    public string Values { get; private set; } = "";
    public string Target { get; private set; } = "";
    public string ReferenceLabel => De ? "Stufenvergleich · Vorschau" : "Compare levels · preview";
    public string CriticalLabel => De ? "Veteran" : "Critical";
    public string RankLabel => De ? "Stufe" : "Level";
    public IReadOnlyList<PartyMemberChoice> Characters { get; private set; } = [];
    public IReadOnlyList<PartyLevelLine> Rows { get; private set; } = [];
    public IReadOnlyList<int> Ranks { get; } = Enumerable.Range(2,98).ToArray();
    public PartyLevelVm() => Refresh(true);
    public void Publish(TrainerSnapshot frame)
    {
        uint now=unchecked((uint)Environment.TickCount);
        var next=PartyGrowth.FromSnapshot(frame,now);
        var target=next is { CanEarn:true } ? EnemyExperience.FromSnapshot(frame,now) : null;
        if(next==null || target is not { HasAward:true } || target.Critical!=next.Critical || target.Total!=next.Experience) target=null;
        if(party==next && target==enemy) return;
        party=next;
        enemy=target;
        Refresh(false);
    }
    private string Num(int n) => LevelRoutes.Number(n,De);
    private void Refresh(bool languageChanged)
    {
        if(languageChanged)
        {
            Characters=Enumerable.Range(1,15).Select(i=>new PartyMemberChoice(i,PartyLevels.Name(i,De))).ToArray();
            Changed(nameof(Characters),nameof(Who),nameof(ReferenceLabel),nameof(RankLabel),nameof(CriticalLabel));
        }
        Rows=[];
        Note=Target="";
        if(party is not {} p)
            Summary=De ? "Die Weltgruppe erscheint mit einem bestätigten Spielstand." : "Load a verified save to see the world party.";
        else
        {
            Summary=(De?"Gespeicherte Weltgruppe":"Saved world party")+" · "+Num(p.Experience)+" EXP";
            if(p.Critical) Summary+=" · "+CriticalLabel;
            var members=p.Members().OrderBy(i=>p.Rank(i)==99?int.MaxValue:p.Remaining(i)).ToArray();
            int first=p.Remaining(members[0]);
            Rows=members.Select(id=>{
                int n=p.Rank(id);
                string name=PartyLevels.Name(id,De);
                if(n==99)return new PartyLevelLine(name,"Lv. 99","MAX","",false);
                int left=p.Remaining(id);
                string gain=PartyLevels.Gain(id,n+1,p.Critical).Label(De);
                if(PartyLevels.Record(id)==1 && LevelRoutes.Steps[n].Abilities.Count==3)
                    gain+=" · "+LevelRoutes.Steps[n].Abilities[(int)p.Path].Name(De);
                return new PartyLevelLine(name,$"Lv. {n} → {n+1}",Num(left)+" EXP",gain,left==first);
            }).ToArray();
            Note=(!p.CanEarn || first==0) ? p.Reason(De) : De
                ? "Sortiert nach fehlenden EXP. Die Weltgruppe kann auch Mitglieder in Reserve enthalten."
                : "Sorted by EXP left. This preset can include reserve members.";
            if(first>0 && enemy is { } xp)
            {
                int count=(first+xp.Ordinary-1)/xp.Ordinary;
                int best=xp.QualifyingBonus ? (first+xp.WithBoost-1)/xp.WithBoost : count;
                string range=best==count ? Num(count) : Num(best)+"–"+Num(count);
                Target=xp.Name(De)+(De ? $" · ca. {range} {(count==1?"Sieg":"Siege")} bis zum nächsten Aufstieg" :
                                         $" · about {range} {(count==1?"defeat":"defeats")} until the next level up");
                if(best!=count)Target+=De?" (je nach Boost)":" (depending on boost)";
            }
        }
        Changed(nameof(Live),nameof(Summary),nameof(Note),nameof(Rows),nameof(Target));
        Reference();
    }
    private void Reference()
    {
        int total=PartyLevels.Total(who,rank);
        var stats=PartyLevels.Base(who,rank,critical);
        string cost=Num(total-PartyLevels.Total(who,rank-1));
        string increase=PartyLevels.Gain(who,rank,critical).Label(De);
        Preview=De ? $"{Num(total)} EXP gesamt · {cost} EXP ab Lv. {rank-1} · {increase}" :
                     $"{Num(total)} EXP total · {cost} EXP from Lv. {rank-1} · {increase}";
        Values=De ? $"Basis auf Lv. {rank} · Angriff {stats.Strength} · Magie {stats.Magic} · Abwehr {stats.Defense} · AP {stats.Ap}" :
                    $"Base at Lv. {rank} · STR {stats.Strength} · MAG {stats.Magic} · DEF {stats.Defense} · AP {stats.Ap}";
        if(party is {} p && p.Members().Contains(who)) {
            int left=Math.Max(0,total-p.Experience);
            Values+="\n"+(left==0 ? (De?"Stufe erreicht":"Level reached") :
                (De?$"Noch {Num(left)} EXP bis Lv. {rank}":$"{Num(left)} EXP left to Lv. {rank}"));
        }
        Changed(nameof(Preview),nameof(Values));
    }
}
