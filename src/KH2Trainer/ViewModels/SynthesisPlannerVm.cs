using System.Globalization;
using System.IO;
using System.Text.Json;
using KH2Trainer.Core;

namespace KH2Trainer;

public sealed record SynthesisItem(int Id, string En, string De);
public sealed record SynthesisIngredient(int Id, int Count);
public sealed record SynthesisRecipe(int Id, int Rank, int Method, int Product, int Upgrade, SynthesisIngredient[] Ingredients);
public sealed record SynthesisData(int[] Materials, SynthesisItem[] Items, SynthesisRecipe[] Recipes);
public sealed class SynthesisChoice(int index) : Observable
{
    private string label = "";
    public int Index { get; } = index;
    public string Label { get => label; internal set => Set(ref label, value); }
}
public sealed record SynthesisCostLine(int ItemId, string Material, int Quantity, int? Stock)
{
    public string StockText => Stock?.ToString() ?? "—";
    public string MissingText => Stock is int count ? Math.Max(0, Quantity-count).ToString() : "—";
}

public sealed class SynthesisPlannerVm : Observable
{
    private static readonly SynthesisData Data = Load();
    private static readonly IReadOnlyDictionary<int,SynthesisItem> Items = Data.Items.ToDictionary(x=>x.Id);
    private static readonly IReadOnlyDictionary<int,int> MaterialIndex = Data.Materials.Select((id,i)=>(id,i)).ToDictionary(x=>x.id,x=>x.i);
    private static readonly int[] BonusLevel = [5,6,7,9];
    private const int MetaSlot=307;
    private int recipeIndex, level, language = CultureInfo.CurrentUICulture.TwoLetterISOLanguageName=="de" ? 0 : 1;
    private bool upgrade, energy, brightness, regularMode=true;
    private ulong? meta;
    private readonly int[] warehouse = new int[60];
    private ulong[]? previous;
    private TrainerSnapshot lastFrame = TrainerSnapshot.Disconnected;
    public MaterialSourcesVm? IngredientSources { get; private set; }
    public string SourcesLabel => T("Fundorte", "Sources");
    private bool sourcesExpanded;
    public bool SourcesExpanded { get => sourcesExpanded; set => Set(ref sourcesExpanded, value); }

    public void ShowIngredientSources(int itemId)
    {
        if (!MaterialIndex.ContainsKey(itemId)) return;
        IngredientSources ??= new MaterialSourcesVm();
        IngredientSources.ShowFor(itemId, Language);
        IngredientSources.Publish(lastFrame);
        Changed(nameof(IngredientSources));
        SourcesExpanded = true;
    }

    private static SynthesisData Load()
    {
        using var stream=typeof(SynthesisPlannerVm).Assembly.GetManifestResourceStream("KH2Trainer.Data.synthesis-recipes.json")
            ?? throw new InvalidDataException("Missing synthesis recipes.");
        var d=JsonSerializer.Deserialize<SynthesisData>(stream) ?? throw new InvalidDataException("Invalid synthesis recipes.");
        var ids=d.Items.Select(i=>i.Id).ToHashSet();
        if (d.Materials.Length!=60 || d.Materials.Distinct().Count()!=60 || d.Recipes.Length!=30 ||
            d.Recipes.Any(r=>r.Rank is <0 or >3 || r.Method is <0 or >3 || !ids.Contains(r.Id) || !ids.Contains(r.Product) ||
                r.Upgrade!=0 && !ids.Contains(r.Upgrade) || r.Ingredients.Length is <1 or >6 ||
                r.Ingredients.Any(i=>i.Count<1 || !d.Materials.Contains(i.Id))))
            throw new InvalidDataException("Unexpected original recipe or material table.");
        return d;
    }

    public SynthesisPlannerVm() { RebuildLists(); Rebuild(); }
    private string T(string de,string en) => language==0 ? de : en;
    private string Name(int id) => language==0 ? Items[id].De : Items[id].En;
    private string MethodName(int type) => type switch {
        0=>T("Rezeptfund","Recipe item"), 1=>T("Mogry, übernehmen Sie! I","Free Development I"),
        2=>T("Mogry, übernehmen Sie! II","Free Development II"), _=>T("Mogry, übernehmen Sie! III","Free Development III")
    };
    public int Language
    {
        get=>language;
        set { if (value is <0 or >1 || !Set(ref language,value)) return; if (IngredientSources != null) IngredientSources.Language = value; RebuildLists(); Rebuild(); Changed(string.Empty); }
    }
    public int RecipeIndex
    {
        get=>recipeIndex;
        set { if(value<0 || value>=Data.Recipes.Length || !Set(ref recipeIndex,value)) return; if(!HasUpgrade) upgrade=false; Rebuild(); }
    }
    public int Level
    {
        get=>level;
        set { if (value is <0 or >9 || !Set(ref level,value)) return; Rebuild(); }
    }
    public bool Upgrade
    {
        get=>upgrade;
        set { if(value && (!HasUpgrade || !CanSelect(4))) return; if(Set(ref upgrade,value)) Rebuild(); }
    }
    public bool Energy
    {
        get=>energy;
        set { if(value && !CanSelect(3)) return; if(Set(ref energy,value)) Rebuild(); }
    }
    public bool Brightness
    {
        get=>brightness;
        set { if(value && !CanSelect(3)) return; if(Set(ref brightness,value)) Rebuild(); }
    }
    public bool HasWorkshopStock => meta.HasValue;
    public bool RegularMode { get=>regularMode; set { if(Set(ref regularMode,value)) Rebuild(); } }
    public IReadOnlyList<SynthesisChoice> Recipes { get; }=Enumerable.Range(0,Data.Recipes.Length).Select(i=>new SynthesisChoice(i)).ToArray();
    public IReadOnlyList<SynthesisChoice> Levels { get; }=Enumerable.Range(0,10).Select(i=>new SynthesisChoice(i)).ToArray();
    public IReadOnlyList<SynthesisCostLine> Rows { get; private set; }=[];
    public string RecipeOriginLabel => T("Fundort der Rezeptschrift", "Recipe item source");
    public string? RecipeOrigin => RecipeSources.ForRecipe(recipeIndex)?.Origin(language == 0);
    public string RecipeLabel=>T("Rezept","Recipe");
    public string LevelLabel=>T("Mogry-Stufe","Moogle level");
    public string EnergyLabel=>T("Energiematerial","Energy material");
    public string BrightnessLabel=>T("Lunamaterial","Brightness material");
    public string UpgradeLabel=>T("Verbesserte Variante","Upgraded version");
    public string RegularLabel=>T("Rangrabatt berücksichtigen","Apply rank discount");
    public string MaterialLabel=>T("Material","Material");
    public string QuantityLabel=>T("Bedarf","Required");
    public string StockLabel=>T("Mogry-Lager","Workshop");
    public string MissingLabel=>T("Fehlt","Missing");
    public string Result { get; private set; }="";
    public string Details { get; private set; }="";
    public bool HasUpgrade=>Data.Recipes[recipeIndex].Upgrade>0;
    public bool UpgradeEnabled=>upgrade || (HasUpgrade && CanSelect(4));
    public bool EnergyEnabled=>energy || CanSelect(3);
    public bool BrightnessEnabled=>brightness || CanSelect(3);
    private bool Flag(int bit) => meta is ulong m && (m & (1UL<<bit))!=0;
    private bool Perk(int bit) => level==0 ? Flag(bit) : bit switch {3=>level>=2,4=>level>=3,5=>level>=4,_=>false};
    private bool CanSelect(int perk) => Perk(perk) && (upgrade?1:0)+(energy?1:0)+(brightness?1:0)<(Perk(5)?2:1);

    private void RebuildLists()
    {
        foreach (var choice in Recipes)
        {
            var recipe=Data.Recipes[choice.Index];
            choice.Label=Name(recipe.Product)+" · "+(recipe.Method==0?Name(recipe.Id):MethodName(recipe.Method));
        }
        foreach (var choice in Levels)
            choice.Label=choice.Index==0 ? T("Geladener Spielstand","Loaded save") : T("Stufe ","Level ")+choice.Index;
    }

    public void Publish(TrainerSnapshot snapshot)
    {
        lastFrame = snapshot;
        if (SourcesExpanded) IngredientSources?.Publish(snapshot);
        bool valid=snapshot.Connected && snapshot.ProtocolVersion==BridgeProtocol.Version && snapshot.Status>=1 &&
            GameplayState.HasFreshPublication(snapshot,unchecked((uint)Environment.TickCount));
        if (valid)
        {
            for(int i=0;i<13;++i)
            {
                var slot=MetaSlot+i;
                if (!snapshot.Supports(slot) || !snapshot.HasValue(slot)) {valid=false;break;}
                var value=snapshot.Values[slot];
                if (!double.IsFinite(value) || value<0 || value!=Math.Truncate(value) ||
                    value>=(i==0 ? 1UL<<40 : 1UL<<50)) {valid=false;break;}
                if (i>0)
                    for(int j=0;j<5;++j) if ((((ulong)value>>(10*j))&1023)>999) {valid=false;break;}
                if(!valid)break;
            }
        }
        if (!valid)
        {
            if(previous is null)return;
            previous=null; meta=null; Rebuild(); return;
        }
        bool same=previous!=null;
        previous??=new ulong[13];
        for(int i=0;i<13;++i)
        {
            var value=(ulong)snapshot.Values[MetaSlot+i];
            same &= previous[i]==value;
            previous[i]=value;
        }
        if(same)return;
        meta=previous[0];
        for(int i=0;i<warehouse.Length;++i) warehouse[i]=(int)((previous[1+i/5]>>(10*(i%5)))&1023);
        Rebuild();
    }

    private void Rebuild()
    {
        if(!Perk(3)) energy=brightness=false;
        if(!HasUpgrade || !Perk(4)) upgrade=false;
        if(!Perk(5) && (energy||upgrade)) brightness=false;
        if(!Perk(5) && upgrade) energy=false;
        var r=Data.Recipes[recipeIndex];
        bool rankBonus=regularMode && (level==0 ? Flag(6+r.Rank) : level>=BonusLevel[r.Rank]);
        int divisor=(rankBonus?2:1)*(energy?2:1);
        var amounts=new Dictionary<int,int>();
        foreach(var i in r.Ingredients) amounts[i.Id]=amounts.GetValueOrDefault(i.Id)+(i.Count+divisor-1)/divisor;
        void Extra(int first) { int id=first+r.Rank; amounts[id]=amounts.GetValueOrDefault(id)+1; }
        if(energy)Extra(353);
        if(upgrade)Extra(357);
        if(brightness)Extra(349);
        Rows=amounts.Select(k=>new SynthesisCostLine(k.Key,Name(k.Key),k.Value,meta.HasValue?warehouse[MaterialIndex[k.Key]]:null)).ToArray();
        Result=Name(upgrade?r.Upgrade:r.Product);
        string source=MethodName(r.Method);
        string status=meta.HasValue ? Flag(10+recipeIndex) ? T("Beim Mogry registriert","Registered at the workshop") : T("Beim Mogry noch nicht registriert","Not yet registered at the workshop")
            : T("Vorschau ohne Lagerbestand","Preview without workshop stock");
        Details=$"{T("Rang","Rank")} {"CBAS"[r.Rank]} · {source} · {status}";
        Changed(nameof(RecipeOrigin),nameof(Rows),nameof(Result),nameof(Details),nameof(HasUpgrade),nameof(UpgradeEnabled),nameof(EnergyEnabled),nameof(BrightnessEnabled),
            nameof(Upgrade),nameof(Energy),nameof(Brightness));
    }
}
