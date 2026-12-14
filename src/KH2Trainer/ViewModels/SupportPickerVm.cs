using KH2Trainer.Core;

namespace KH2Trainer;

public sealed record SupportChoice(SupportOffer Offer)
{
    public string Label => $"#{Offer.Index+1} · {Offer.Tip(TreasureHints.GermanUi)}";
}

/// <summary>Never move a selection to a different copy after a refresh.</summary>
public sealed class SupportPickerVm(Action refresh) : Observable
{
    private SupportChoice? selected;
    private uint tick;
    private ulong consumed;
    public IReadOnlyList<SupportChoice> Choices { get; private set; } = [];
    public SupportChoice? Selected
    {
        get => selected;
        set
        {
            if (value != null && !Choices.Contains(value)) return;
            if (Set(ref selected, value)) refresh();
        }
    }
    public string Hint => Choices.Count == 0
        ? (TreasureHints.GermanUi ? "Keine passende Kopie. Sora braucht die Grundform, freie AP und eine gelernte, ausgeschaltete Fähigkeit."
                                  : "Use base Sora with enough AP and a learned, inactive support ability.")
        : TreasureHints.GermanUi ? "Kopie auswählen und mit Enable einschalten." : "Select a copy, then press Enable.";
    public void Publish(TrainerSnapshot frame)
    {
        var next = AbilityLoadout.FromSnapshot(frame, unchecked((uint)Environment.TickCount));
        tick = next == null ? 0 : (uint)frame.Values[GameplayState.PublicationTickSlot];
        var offers = next != null && next.Ticket != consumed ? next.Offers : Array.Empty<SupportOffer>();
        if (Choices.Count == offers.Count && Choices.Select(c => c.Offer).SequenceEqual(offers)) return;
        Replace(offers.Select(x => new SupportChoice(x)).ToArray());
    }
    private void Replace(SupportChoice[] choices)
    {
        selected = null;
        Choices = choices;
        Changed(nameof(Choices), nameof(Selected), nameof(Hint));
        refresh();
    }
    public SupportOffer? Take()
    {
        if (selected == null || !Choices.Contains(selected)) return null;
        var offer = selected.Offer;
        bool fresh = unchecked((uint)Environment.TickCount - tick) <= GameplayState.MaximumAgeMilliseconds;
        consumed = offer.Ticket;
        Replace([]);
        return fresh ? offer : null;
    }
}
