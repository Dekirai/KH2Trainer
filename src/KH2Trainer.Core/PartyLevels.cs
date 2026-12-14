using System.Text.Json;

namespace KH2Trainer.Core;

/// <summary>Original absolute LVUP stats, before bonuses from items or equipment.</summary>
public readonly record struct LevelStats(int Strength, int Magic, int Defense, int Ap)
{
    public string Label(bool de)
    {
        var items=new List<string>(2);
        if(Strength>0) items.Add((de?"Angriff +":"STR +")+Strength);
        if(Magic>0) items.Add((de?"Magie +":"MAG +")+Magic);
        if(Defense>0) items.Add((de?"Abwehr +":"DEF +")+Defense);
        if(Ap>0) items.Add($"AP +{Ap}");
        return string.Join(" · ",items);
    }
}

public static class PartyLevels
{
    private sealed record CharacterName(string En,string De,int Msg);
    private sealed record Step(int Exp,int Strength,int Magic,int Defense,int Ap);
    private sealed record Data(CharacterName[] Names,Step[][] Tables);
    private static readonly Data Original=Load();
    public const int Slot=363;
    private static Data Load()
    {
        using var stream=typeof(PartyLevels).Assembly.GetManifestResourceStream("KH2Trainer.Core.PartyLevels.json")
            ?? throw new InvalidDataException("Party level data missing.");
        var data=JsonSerializer.Deserialize<Data>(stream);
        if(data is not { Names.Length:15, Tables.Length:13 } ||
           data.Names.Any(n=>string.IsNullOrWhiteSpace(n.De)||string.IsNullOrWhiteSpace(n.En)) ||
           data.Names.Select(n=>n.Msg).Distinct().Count()!=15)
            throw new InvalidDataException("Invalid party level headers.");
        for(int i=0;i<13;i++)
        {
            var rows=data.Tables[i];
            if(rows.Length!=99 || rows[0].Exp!=0 ||
               rows[^1].Exp!=(i switch {0=>2875578,1=>2868214,2=>2843153,_=>2818098}))
                throw new InvalidDataException("Invalid party thresholds.");
            for(int j=0;j<99;j++)
            {
                var r=rows[j];
                if(i==0 && r.Exp!=LevelRoutes.Steps[j].Total ||
                   i>=4 && r.Exp!=data.Tables[3][j].Exp ||
                   j>0 && (r.Exp<=rows[j-1].Exp || r.Strength<rows[j-1].Strength ||
                      r.Magic<rows[j-1].Magic || r.Defense<rows[j-1].Defense || r.Ap<rows[j-1].Ap))
                    throw new InvalidDataException("Inconsistent level progression.");
            }
        }
        return data;
    }
    public static int Record(int id) => id switch
    {
        14=>1, 15=>6, >=1 and <=13=>id, _=>throw new ArgumentOutOfRangeException(nameof(id))
    };
    public static string Name(int id,bool de) => de?Original.Names[id-1].De:Original.Names[id-1].En;
    public static int Total(int id,int level) => Original.Tables[Record(id)-1][level-1].Exp;
    public static LevelStats Base(int id,int level,bool critical)
    {
        int record=Record(id);
        var r=Original.Tables[record-1][level-1];
        return new(r.Strength,r.Magic,r.Defense,critical && record==1 ? r.Ap*3/2 : r.Ap);
    }
    public static LevelStats Gain(int id,int level,bool critical)
    {
        if(level is <2 or >99)throw new ArgumentOutOfRangeException(nameof(level));
        var old=Base(id,level-1,critical);
        var next=Base(id,level,critical);
        return new(next.Strength-old.Strength,next.Magic-old.Magic,next.Defense-old.Defense,next.Ap-old.Ap);
    }
    public static string Tip(int who,int rank,int left,bool veteran,int ties,bool de)
    {
        string exp=LevelRoutes.Number(left,de);
        string extra=ties>0?(de?$" (+{ties} weitere)":$" (+{ties} more)"):"";
        string amount=de?$"noch {exp} EXP":$"{exp} EXP left";
        return $"{Name(who,de)}{extra} · Lv. {rank} · {amount} · {Gain(who,rank,veteran).Label(de)}";
    }
}

/// <summary>One atomic party preset. A room's saved members need not be spawned followers.</summary>
public sealed record PartyGrowth
{
    private readonly ulong low,high,group;
    public int Experience { get; }
    public bool Critical => (high&(1UL<<42))!=0;
    public DreamPath Path => (DreamPath)((high>>43)&3);
    public bool MapBlocked => (group&(1UL<<16))!=0;
    public bool NoExperience => (group&(1UL<<17))!=0;
    public bool CanEarn => !MapBlocked && !NoExperience;
    public int World => (int)(group>>18);
    public int Leader => (high&(1UL<<45))!=0?14:1;
    public int Guest => (high&(1UL<<46))!=0?15:6;
    public int Member(int i) => (int)((group>>(4*i))&15);
    public int Rank(int id)
    {
        int pos=PartyLevels.Record(id)-1;
        return (int)(((pos<7?low:high)>>(7*(pos%7)))&127);
    }
    private PartyGrowth(ulong lower,ulong upper,ulong members,int exp)
        => (low,high,group,Experience)=(lower,upper,members,exp);

    public static PartyGrowth? FromSnapshot(TrainerSnapshot frame,uint now)
    {
        if(!frame.SceneReady || frame.ProtocolVersion!=BridgeProtocol.Version) return null;
        var state=GameplayState.FromSnapshot(frame,now);
        if(!state.Known || state.Role is not (PlayerRole.Sora or PlayerRole.Roxas) ||
           (state.Blockers&(GameplayBlockers.Unknown|GameplayBlockers.Loading|GameplayBlockers.NoPlayer|
                            GameplayBlockers.Dead|GameplayBlockers.Transition))!=0) return null;
        bool Valid(int slot,double max) => frame.Supports(slot) && frame.HasValue(slot) &&
            frame.Values[slot]>=0 && frame.Values[slot]<=max && double.IsInteger(frame.Values[slot]);
        if(!Valid(363,(1UL<<49)-1) || !Valid(364,(1UL<<47)-1) || !Valid(365,(1UL<<23)-1) ||
           !Valid(81,9_999_999) || !Valid(66,18)) return null;
        var data=new PartyGrowth((ulong)frame.Values[363],(ulong)frame.Values[364],(ulong)frame.Values[365],(int)frame.Values[81]);
        if(data.World!=frame.Values[66] || data.World is <2 or 3 or 15 || (int)data.Path>2 ||
           data.Leader!=(state.Role==PlayerRole.Sora?1:14) || data.Guest==15 && data.World!=8) return null;
        for(int id=1;id<=13;id++) if(data.Rank(id)>99) return null;
        int seen=0;
        for(int i=0;i<4;i++)
        {
            int id=data.Member(i);
            if(id==0) continue;
            int record=PartyLevels.Record(id);
            if((seen&(1<<record))!=0 || record==1 && id!=data.Leader || record==6 && id!=data.Guest) return null;
            seen|=1<<record;
            int level=data.Rank(id);
            if(level<1 || PartyLevels.Total(id,level)>data.Experience ||
                level<99 && PartyLevels.Total(id,level+1)<=data.Experience) return null;
        }
        return (seen&2)!=0 ? data : null;
    }
    public int Remaining(int id) => Rank(id)>=99 ? 0 : PartyLevels.Total(id,Rank(id)+1)-Experience;
    public IEnumerable<int> Members()
    {
        for(int i=0;i<4;i++) if(Member(i)!=0) yield return Member(i);
    }
    public string? Tip(bool de)
    {
        if(!CanEarn)return null;
        int first=0,best=int.MaxValue,ties=0;
        foreach(int id in Members())
        {
            if(Rank(id)>=99)continue;
            int left=Remaining(id);
            if(left<best){best=left;first=id;ties=0;}
            else if(left==best)ties++;
        }
        return first==0 ? null : PartyLevels.Tip(first,Rank(first)+1,best,Critical,ties,de);
    }
    public string Reason(bool de) => MapBlocked ? (de?"Dieses Gebiet sperrt Gegner-EXP.":"This area blocks enemy EXP.") :
        NoExperience ? (de?"„Keine Erfahrung“ ist aktiv.":"No Experience is active.") :
        de?"Alle Mitglieder der Weltgruppe sind auf Stufe 99.":"All members of this world party are at level 99.";
}
