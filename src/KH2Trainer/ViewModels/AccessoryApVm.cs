using KH2Trainer.Core;

namespace KH2Trainer;

public sealed class AccessoryApVm : Observable
{
    private AccessoryAp? scan;
    private int language = TreasureHints.GermanUi ? 0 : 1;
    private int selectedSlot=-1,selectedItem=-1;
    private AccessorySwap[] choices=[];
    private bool updating;
    private bool De => language==0;
    public int Language
    {
        get=>language;
        set { if(value is 0 or 1 && Set(ref language,value)) Refresh(false); }
    }
    public int SlotIndex
    {
        get=>selectedSlot;
        set
        {
            if(updating || value<0 || value>=Slots.Count || !Set(ref selectedSlot,value)) return;
            RefreshChoices(0);
        }
    }
    public int ItemIndex
    {
        get=>selectedItem;
        set
        {
            if(updating || value<0 || value>=choices.Length || !Set(ref selectedItem,value)) return;
            Preview();
        }
    }
    public bool HasPlayer => scan!=null;
    public string Summary { get; private set; }="";
    public string Best { get; private set; }="";
    public string Detail { get; private set; }="";
    public string Result { get; private set; }="";
    public string Warning { get; private set; }="";
    public string EquippedLabel => De ? "Angelegt" : "Equipped";
    public string BagLabel => De ? "Im Beutel" : "In bag";
    public IReadOnlyList<string> Slots { get; private set; }=[];
    public IReadOnlyList<string> Items { get; private set; }=[];
    public AccessoryApVm()=>Refresh(true);

    public void Publish(TrainerSnapshot frame)
    {
        var next=AccessoryAp.FromSnapshot(frame,unchecked((uint)Environment.TickCount));
        if(next==scan) return;
        bool first=scan==null || scan.Roxas!=next?.Roxas;
        scan=next;
        Refresh(first);
    }

    private void Refresh(bool first)
    {
        int keep=!first && selectedItem>=0 ? choices[selectedItem].Next.Id : 0;
        Summary=De ? "Lade einen Spielstand in Normalform." : "Load a save in normal form.";
        Best="";
        Slots=[];
        if(scan is {} s)
        {
            string player=s.Roxas ? "Roxas" : "Sora";
            Summary=De ? $"{player} · {s.Free} von {s.Maximum} AP frei · {s.Maximum-s.Base} AP durch Accessoires" :
                $"{player} · {s.Free} of {s.Maximum} AP free · {s.Maximum-s.Base} AP from accessories";
            Slots=Enumerable.Range(1,s.Slots).Select(i=>$"{i} · {s.Equipped(i).Name(De)} · {s.Equipped(i).Ap} AP").ToArray();
            var best=s.Best();
            Best=best!=null ? (De?"Größter AP-Gewinn · ":"Largest AP gain · ")+best.Tip(De) :
                s.Slots==0 ? De?"Noch kein Platz freigeschaltet.":"No accessory slots unlocked." :
                De?"Kein passender Wechsel für mehr AP.":"No suitable single swap adds AP.";
            if(first || selectedSlot<0 || selectedSlot>=Slots.Count) selectedSlot=s.Slots==0 ? -1 : (best?.Slot??1)-1;
        }
        else selectedSlot=-1;
        updating=true;
        Changed(nameof(HasPlayer),nameof(Summary),nameof(Best),nameof(EquippedLabel),nameof(BagLabel),nameof(Slots),nameof(SlotIndex));
        updating=false;
        RefreshChoices(keep);
    }

    private void RefreshChoices(int keep)
    {
        choices=scan!=null && selectedSlot>=0 ? scan.Choices(selectedSlot+1)
            .OrderByDescending(x=>x.Fits).ThenByDescending(x=>x.Gain)
            .ThenByDescending(x=>x.Next.Magic+x.Next.Strength).ThenByDescending(x=>x.Next.Ability!=0)
            .ThenBy(x=>x.Next.Id).ToArray() : [];
        Items=choices.Select(x=>$"{x.Stock}× {x.Next.Name(De)} · {x.Next.Ap} AP").ToArray();
        selectedItem=Array.FindIndex(choices,x=>x.Next.Id==keep);
        if(selectedItem<0 && choices.Length!=0) selectedItem=0;
        updating=true;
        Changed(nameof(Items),nameof(ItemIndex));
        updating=false;
        Preview();
    }

    private void Preview()
    {
        Detail=Result=Warning="";
        if(scan is {} s && selectedItem>=0)
        {
            var choice=choices[selectedItem];
            Detail=choice.Tip(De);
            Result=De ? $"Vorschau · {s.Maximum} → {s.Maximum+choice.Gain} AP gesamt · {s.Used} belegt" :
                $"Preview · {s.Maximum} → {s.Maximum+choice.Gain} max AP · {s.Used} used";
            if(choice.ReturnFull) Warning=De?"Rückgabe nicht sicher. Im Beutel sind bereits 99 Exemplare.":"Cannot safely return the old item. The bag already holds 99 copies.";
            else if(choice.FreeAfter<0) Warning=De?$"Vor dem Wechsel mindestens {-choice.FreeAfter} AP freigeben.":$"Free at least {-choice.FreeAfter} AP before switching.";
            else Result+=De?$" · {choice.FreeAfter} frei":$" · {choice.FreeAfter} free";
        }
        else if(selectedSlot>=0) Detail=De?"Kein anderes Accessoire im Beutel.":"No other accessory in the bag.";
        Changed(nameof(Detail),nameof(Result),nameof(Warning));
    }
}
