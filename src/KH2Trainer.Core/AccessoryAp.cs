using System.Text.Json;

namespace KH2Trainer.Core;

public sealed record Accessory(int Id, int Ap, int Strength, int Magic, int Ability,
                               string En, string De, string AbilityEn, string AbilityDe)
{
    public string Name(bool de) => de ? De : En;
    public string Effect(bool de) => de ? AbilityDe : AbilityEn;
}

/// <summary>One possible change, compared to a single equipped slot. Consuming a copy is hypothetical.</summary>
public sealed record AccessorySwap(int Slot, Accessory Old, Accessory Next, int Stock, int Gain, int FreeAfter, bool ReturnFull)
{
    public bool Fits => !ReturnFull && FreeAfter >= 0;
    public string Tip(bool de) => AccessoryAp.Describe(Slot,Old,Next,de);
}

public sealed record AccessoryAp
{
    public const int Slot=641;
    public static readonly Accessory Empty = new(0,0,0,0,0,"Empty","Leer","","");
    public static IReadOnlyList<Accessory> Catalog { get; } = Load();
    private static IReadOnlyList<Accessory> Load()
    {
        using var stream=typeof(AccessoryAp).Assembly.GetManifestResourceStream("KH2Trainer.Core.AccessoryAp.json")!;
        var rows=JsonSerializer.Deserialize<Accessory[]>(stream)!;
        if (rows.Length!=33 || rows.Select(x=>x.Id).Distinct().Count()!=33 ||
            rows.Any(x=>x.Id<=0 || x.Ap is <0 or >30 || string.IsNullOrWhiteSpace(x.En) || string.IsNullOrWhiteSpace(x.De) ||
                x.Ability!=0 && (string.IsNullOrWhiteSpace(x.AbilityEn) || string.IsNullOrWhiteSpace(x.AbilityDe))))
            throw new InvalidDataException("Invalid accessory catalog.");
        return Array.AsReadOnly(rows);
    }

    private readonly ulong bag0,bag1,bag2,bag3,bag4,equipment;
    public bool Roxas { get; }
    public int Slots => (int)(equipment>>48);
    public int Base { get; }
    public int Maximum { get; }
    public int Used { get; }
    public int Free => Maximum-Used;

    private AccessoryAp(TrainerSnapshot frame,bool roxas)
    {
        ulong Read(int index) => (ulong)frame.Values[Slot+index];
        bag0=Read(0); bag1=Read(1); bag2=Read(2); bag3=Read(3); bag4=Read(4);
        equipment=Read(5);
        ulong totals=Read(6);
        Base=(ushort)totals; Maximum=(ushort)(totals>>16); Used=(ushort)(totals>>32);
        Roxas=roxas;
    }

    public static AccessoryAp? FromSnapshot(TrainerSnapshot frame,uint now)
    {
        if (!frame.SceneReady || frame.ProtocolVersion!=BridgeProtocol.Version) return null;
        var state=GameplayState.FromSnapshot(frame,now);
        if (!state.Known || state.Role is not (PlayerRole.Sora or PlayerRole.Roxas) ||
            (state.Blockers & (GameplayBlockers.Unknown|GameplayBlockers.Loading|GameplayBlockers.Transition|
                               GameplayBlockers.NoPlayer|GameplayBlockers.Dead))!=0) return null;
        for (int i=0;i<7;++i)
        {
            int slot=Slot+i, bits=i switch {4=>35,5=>52,6=>48,_=>49};
            if (!frame.HasValue(slot) || !frame.Supports(slot) || !(frame.Values[slot]>=0 && frame.Values[slot]<(1UL<<bits)) ||
                !double.IsInteger(frame.Values[slot])) return null;
        }
        var result=new AccessoryAp(frame,state.Role==PlayerRole.Roxas);
        if (result.Slots>8 || result.Base>199 || result.Used>80*255 ||
            ((result.equipment & ((1UL<<48)-1)) >> (6*result.Slots))!=0) return null;
        for (int i=0;i<Catalog.Count;++i) if (result.Stock(i)>99) return null;
        int maximum=result.Base;
        for (int i=1;i<=result.Slots;++i)
        {
            if (result.Code(i)>Catalog.Count) return null;
            maximum+=result.Equipped(i).Ap;
        }
        return maximum==result.Maximum ? result : null;
    }

    public int Stock(int index)
    {
        if ((uint)index>=Catalog.Count) throw new ArgumentOutOfRangeException(nameof(index));
        ulong word=(index/7) switch {0=>bag0,1=>bag1,2=>bag2,3=>bag3,_=>bag4};
        return (int)((word>>(index%7*7))&127);
    }
    private int Code(int slot) => slot>=1 && slot<=Slots
        ? (int)((equipment>>((slot-1)*6))&63) : throw new ArgumentOutOfRangeException(nameof(slot));
    public Accessory Equipped(int slot) => Code(slot) is int c && c>0 ? Catalog[c-1] : Empty;

    public IEnumerable<AccessorySwap> Choices(int slot)
    {
        var old=Equipped(slot);
        bool full=old.Id!=0 && Stock(Code(slot)-1)==99;
        for (int i=0;i<Catalog.Count;++i)
        {
            int count=Stock(i);
            var item=Catalog[i];
            if (count==0 || item.Id==old.Id) continue;
            int delta=item.Ap-old.Ap;
            yield return new(slot,old,item,count,delta,Free+delta,full);
        }
    }

    public AccessorySwap? Best() => Enumerable.Range(1,Slots).SelectMany(Choices)
        .Where(x=>x.Fits && x.Gain>0).OrderByDescending(x=>x.Gain)
        .ThenBy(x=>x.Old.Id!=0).ThenBy(x=>x.Old.Ability!=0)
        .ThenByDescending(x=>x.Next.Strength+x.Next.Magic-x.Old.Strength-x.Old.Magic)
        .ThenByDescending(x=>x.Next.Ability!=0).ThenBy(x=>x.Slot).ThenBy(x=>x.Next.Id).FirstOrDefault();

    public static string Describe(int slot,Accessory old,Accessory candidate,bool de)
    {
        static string Signed(int value) => value.ToString("+0;-0;0",System.Globalization.CultureInfo.InvariantCulture);
        var text=$"{(de?"Platz":"Slot")} {slot} · {old.Name(de)} → {candidate.Name(de)} · {Signed(candidate.Ap-old.Ap)} AP";
        if (old.Strength!=candidate.Strength) text+=$" · STR {Signed(candidate.Strength-old.Strength)}";
        if (old.Magic!=candidate.Magic) text+=$" · MAG {Signed(candidate.Magic-old.Magic)}";
        if (old.Ability!=0) text+=$" · −{old.Effect(de)}";
        if (candidate.Ability!=0) text+=$" · +{candidate.Effect(de)}";
        return text;
    }
}
