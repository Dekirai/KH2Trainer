using KH2Trainer.Core;

namespace KH2Trainer;

public sealed record ShortcutLine(int Number, string Saved, string Active, string Status, string Equipped, string Bag, bool Usable);

/// <summary>One language selection and four readouts shared by the shortcut cards.</summary>
public sealed class ShortcutLoadoutVm : Observable
{
    private int language = TreasureHints.GermanUi ? 0 : 1;
    public bool German => Language == 0;
    internal string T(string german,string english) => German ? german : english;
    internal event Action? LanguageChanged;
    public int Language
    {
        get => language;
        set
        {
            if (value is not (0 or 1) || !Set(ref language,value)) return;
            Refresh();
            Changed(nameof(German),nameof(SavedLabel),nameof(ActiveLabel),nameof(EquippedLabel),nameof(BagLabel),
                nameof(OwnerLabel),nameof(ModeLabel),nameof(EffectLabel));
            LanguageChanged?.Invoke();
        }
    }

    private ShortcutLoadout? current;
    public ShortcutRoundSnapshot Round { get; private set; }
    public bool Live => current != null;
    public IReadOnlyList<ShortcutLine> Rows { get; private set; } = [];
    public string Summary { get; private set; } = "";
    public string Guidance { get; private set; } = "";
    public string Owner { get; private set; } = "";
    public string Mode { get; private set; } = "";
    public string Effect { get; private set; } = "";
    public string SavedLabel => T("Gespeichert","Saved");
    public string ActiveLabel => T("Aktiv","Active");
    public string EquippedLabel => T("Angelegt","Equipped");
    public string BagLabel => T("Beutel","Bag");
    public string OwnerLabel => T("Gestartet von","Started by");
    public string ModeLabel => T("Modus","Mode");
    public string EffectLabel => T("Wirkung","Effect");

    public ShortcutLoadoutVm() => Refresh();

    public void Publish(TrainerSnapshot frame)
    {
        uint now=unchecked((uint)Environment.TickCount);
        var next=ShortcutLoadout.FromSnapshot(frame,now);
        var round=ShortcutRoundSnapshot.FromSnapshot(frame,now);
        // Keep the table stable across timer ticks, MP changes and renewed action offers.
        bool changed=round!=Round || !SameRows(next,current);
        current=next;
        Round=round;
        if (changed) Refresh();
    }

    internal static bool SameRows(ShortcutLoadout? a,ShortcutLoadout? b)
    {
        if (a==null || b==null) return a==b;
        if (a.Magic.Form!=b.Magic.Form || a.Magic.Roxas!=b.Magic.Roxas || a.Capacity!=b.Capacity) return false;
        for (int i=0;i<4;i++)
            if (a.Saved(i)!=b.Saved(i) || a.Status(i)!=b.Status(i)) return false;
        for (int i=1;i<=7;i++)
            if (a.Equipped(i)!=b.Equipped(i) || a.Bag(i)!=b.Bag(i)) return false;
        return true;
    }

    private void Refresh()
    {
        var m=current;
        string character=m?.Magic.Roxas==true ? "Roxas" : m?.Magic.Form==3 ? T("Limit-Form","Limit Form") : "Sora";
        Summary=m==null ? T("Warte auf einen Spielstand","Waiting for a saved game") :
            $"{character} · {Enumerable.Range(1,7).Sum(m.Equipped)}/{m.Capacity} "+T("Itemplätze","item slots");
        Guidance=m==null ? T("Lade eine spielbare Szene, um die vier Plätze zu prüfen.",
                             "Load a playable scene to inspect all four slots.") :
            m.Status(0)==null ? T("Die aktive Befehlsliste wird noch geprüft.","Checking the live command list.") :
            m.Magic.Form==3 ? T("In der Limit-Form ersetzen Limits die Zauber und freie Plätze. Items bleiben erhalten.",
                                 "In Limit Form, limits replace spells and empty slots. Items stay assigned.") :
            T("Nur angelegte Items sind nutzbar. Der Beutel zeigt die Reserve.",
              "Only equipped items can be used. The bag shows your reserve.");
        var rows=new List<ShortcutLine>(4);
        for (int i=0;i<4;i++)
        {
            if (m==null) { rows.Add(new(i+1,"—","—","—","—","—",false)); continue; }
            var active=m.Active(i);
            bool item=active.Kind==ShortcutKind.Item, usable=m.Usable(i);
            string status=active.Command==0 ? "—" : item && m.Equipped(active.Item)==0 ? T("Fehlt","Missing") :
                m.Status(i)==null ? T("Offen","Pending") : usable ? T("Bereit","Ready") : T("Gesperrt","Blocked");
            rows.Add(new(i+1,m.Saved(i).Name(German),active.Name(German),status,
                item ? m.Equipped(active.Item).ToString() : "—",item ? m.Bag(active.Item).ToString() : "—",usable));
        }
        if (!Rows.SequenceEqual(rows)) { Rows=rows; Changed(nameof(Rows)); }
        Owner=Round.Source switch { 1=>T("Manuell","Manual"), 2=>"Twitch", _=>"—" };
        Mode=Round.Mode switch
        {
            ShortcutMode.Swap=>T("Tausch","Swap")+$" · {Round.First+1} ↔ {Round.Second+1}",
            ShortcutMode.Lock=>T("Alle gesperrt","Lock all"),
            _=>Round.Available ? T("Keine Runde","No round") : "—"
        };
        Effect=!Round.Available ? T("Keine Daten","Unavailable") :
            Round.Mode==ShortcutMode.Off ? T("Aus","Off") : Round.Effective ? T("Aktiv","Active") : T("Inaktiv","Inactive");
        Changed(nameof(Live),nameof(Summary),nameof(Guidance),nameof(Round),nameof(Owner),nameof(Mode),nameof(Effect));
    }
}

// Preserve the ComboBox item and selection when a label changes with the language or loadout.
public sealed class ShortcutSlot(int index) : Observable
{
    private string label="";
    public int Index => index;
    public string Label { get => label; internal set => Set(ref label,value); }
}
public sealed record ShortcutChoice(long Token,int Slot,int Command,int SwapTarget,ShortcutMode Mode,int Pair,string Label);

public sealed class ShortcutPickerVm(bool edit, ShortcutLoadoutVm planner, Action refresh) : Observable
{
    private ShortcutLoadout? latest;
    private ShortcutRoundSnapshot round;
    private ulong consumedBridge;
    private long consumed;
    private bool supported;
    private uint tick;
    private int slot;
    private ShortcutChoice? selected;
    private string T(string german,string english) => planner.T(german,english);
    public bool Edit => edit;
    public bool Stopping => !edit && supported && round is {Available:true, Source:1, Mode:not ShortcutMode.Off};
    public string ApplyLabel => Stopping ? T("Stoppen","Stop") : edit ? T("Anwenden","Apply") : T("Starten","Start");
    public string Hint { get; private set; } = "";
    public string SlotLabel => T("Platz","Slot");
    public string CommandLabel => T("Neue Belegung","New assignment");
    public string ChallengeLabel => T("Runde · 30 Sekunden","Round · 30 seconds");
    public string Placeholder => Choices.Count==0 ? T("Nicht verfügbar","Unavailable") :
        edit ? T("Belegung wählen","Choose assignment") : T("Runde wählen","Choose a round");
    public IReadOnlyList<ShortcutSlot> Slots { get; } = edit ? Enumerable.Range(0,4).Select(i=>new ShortcutSlot(i)).ToArray() : [];
    public IReadOnlyList<ShortcutChoice> Choices { get; private set; } = [];
    public int Slot
    {
        get => slot;
        set
        {
            if ((uint)value>=4 || !Set(ref slot,value)) return;
            Populate();
        }
    }
    public ShortcutChoice? Selected
    {
        get => selected;
        set
        {
            if (value!=null && !Choices.Contains(value)) return;
            if (Set(ref selected,value)) Notify();
        }
    }
    public bool CanApply => Stopping || Selected!=null;

    public void Publish(TrainerSnapshot frame)
    {
        uint now=unchecked((uint)Environment.TickCount);
        var state=ShortcutRoundSnapshot.FromSnapshot(frame,now);
        var layout=ShortcutLoadout.FromSnapshot(frame,now);
        tick=GameplayState.HasFreshPublication(frame,now) ? (uint)frame.Values[463] : 0;
        bool available=frame.Supports(edit ? 673 : 672);
        bool unchanged=Slots.Count==(edit ? 4 : 0) && Hint.Length!=0 && supported==available &&
            round==state && latest?.EditToken==layout?.EditToken && ShortcutLoadoutVm.SameRows(latest,layout);
        if (unchanged && edit && layout!=null)
            for (int i=0;i<6;i++) unchanged &= latest!.Magic.Level(i)==layout.Magic.Level(i);
        if (unchanged) return;
        supported=available;
        latest=layout;
        if (state.BridgeInstance!=round.BridgeInstance && selected!=null)
        {
            selected=null;
            Changed(nameof(Selected));
        }
        round=state;
        Populate();
    }

    internal void Translate()
    {
        var keep=selected;
        Populate();
        if (keep!=null)
            Selected=Choices.FirstOrDefault(x=>x.Token==keep.Token && x.Slot==keep.Slot && x.Command==keep.Command &&
                x.SwapTarget==keep.SwapTarget && x.Mode==keep.Mode && x.Pair==keep.Pair);
        Changed(nameof(SlotLabel),nameof(CommandLabel),nameof(ChallengeLabel));
    }

    private void Populate()
    {
        var m=latest;
        bool de=planner.German;
        var choices=new List<ShortcutChoice>();
        long token=edit ? m?.EditToken ?? 0 : round.Ticket;
        bool offer=supported && token>0 && (token!=consumed || round.BridgeInstance!=consumedBridge);
        if (edit)
        {
            for(int i=0;i<Slots.Count;++i)
                Slots[i].Label=m==null ? ShortcutCatalog.SlotName(i,de) : $"{i+1} · {m.Saved(i).Name(de)}";
            if (offer && m!=null)
            {
                foreach (var row in ShortcutCatalog.Choices)
                {
                    if (!m.CanAssign(row.Command) || row.Command==m.Saved(slot).Command) continue;
                    string label=row.Kind switch
                    {
                        ShortcutKind.Empty=>T("Platz leeren","Clear slot"),
                        ShortcutKind.Item=>$"{row.Name(de)} ×{m.Equipped(row.Item)}",
                        _=>row.Name(de)
                    };
                    choices.Add(new(token,slot,row.Command,0,ShortcutMode.Off,0,label));
                }
                for (int i=0;i<4;++i)
                    if (i!=slot && m.Saved(i).Command!=m.Saved(slot).Command)
                        choices.Add(new(token,slot,0,i+1,ShortcutMode.Off,0,
                            T("Tauschen mit ","Swap with ")+$"{i+1} · {m.Saved(i).Name(de)}"));
            }
        }
        else if (offer && m is {CanLock:true, Magic:{Roxas:false, Form:0}} && round is { Available:true, Mode:ShortcutMode.Off })
        {
            choices.Add(new(token,0,0,0,ShortcutMode.Lock,0,T("Alle vier sperren","Block all four")));
            foreach (int pair in m.Pairs)
            {
                int a=pair/4,b=pair%4;
                choices.Add(new(token,0,0,0,ShortcutMode.Swap,pair,
                    $"{a+1} {m.Active(a).Name(de)} ↔ {b+1} {m.Active(b).Name(de)}"));
            }
        }
        string hint=Stopping ? T("Deine Runde läuft. Du kannst sie vorzeitig beenden.","Your round is in progress. You can stop it early.") :
            round.Source==2 ? T("Twitch steuert diese Runde.","Twitch controls this round.") :
            round.Mode!=ShortcutMode.Off ? T("Beende zuerst die laufende Runde.","Stop the current round first.") :
            m==null || m.Magic.Roxas || m.Magic.Form!=0 ? T("Warte auf Soras Grundform.","Waiting for base Sora.") :
            choices.Count==0 ? edit ? T("Warte auf einen freien Menüzugriff und die aktuelle Belegung.",
                "Waiting for menu access and the current layout.") : T("Warte auf nutzbare Kurzbefehle.","Waiting for usable shortcuts.") :
            edit ? T("Beim Speichern im Spiel bleibt die Belegung erhalten.","Saving in the game keeps this layout.") :
                T("Die gespeicherte Belegung bleibt erhalten.","Your saved layout stays unchanged.");
        if (Hint!=hint) { Hint=hint; Changed(nameof(Hint)); }
        if (!Choices.SequenceEqual(choices))
        {
            selected=null;
            Choices=choices;
            Changed(nameof(Choices),nameof(Selected));
        }
        Notify();
    }

    private void Notify()
    {
        Changed(nameof(CanApply),nameof(Stopping),nameof(ApplyLabel),nameof(Placeholder));
        refresh();
    }

    public double[]? Take()
    {
        bool fresh=unchecked((uint)Environment.TickCount-tick)<=GameplayState.MaximumAgeMilliseconds;
        if (Stopping) return fresh ? [0,0,0] : null;
        if (selected is not { } choice || !Choices.Contains(choice)) return null;
        consumed=choice.Token;
        consumedBridge=round.BridgeInstance;
        Populate();
        if (!fresh) return null;
        return edit ? [choice.Token,choice.Slot,choice.Command,choice.SwapTarget] : [(int)choice.Mode,choice.Token,choice.Pair];
    }
}
