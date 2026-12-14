using System.Globalization;

namespace KH2Trainer.Core;

public enum SpellBudget { Unlearned, NoGauge, Charging, Covered, All, Shortfall, Blocked }

/// <summary>One verified menu selection and the MP rule for each family. No prediction of animation or command legality.</summary>
public sealed record MagicPlanner
{
    public const string Feature = "magic.planner", Rule = "magic.rule", Pulse = "magic.pulse";
    public const int Slot = 662, RuleSlot = 664, PulseSlot = 666;
    private readonly long word;
    public int Mp => (int)(word >> 18) & 255;
    public int Maximum => (int)(word >> 26) & 255;
    public bool Charging => (word & (1L << 34)) != 0;
    public int Form => (int)(word >> 35) & 15;
    public bool Roxas => (word & (1L << 39)) != 0;
    public bool MapBlocked => (word & (1L << 40)) != 0;
    public bool Learned => (word & 4095) != 0;
    public float Duration { get; }
    public float Remaining { get; }
    public long RuleToken { get; }
    public long PulseToken { get; }
    public bool CanBoost => Charging && Remaining >= 0.0001f && (double)Remaining * 10 >= Duration;
    public int RemainingPercent => Charging ? (int)Math.Floor(100d * Remaining / Duration) : 0;
    private MagicPlanner(long header, float duration, float remaining, long rules, long pulse) =>
        (word, Duration, Remaining, RuleToken, PulseToken) = (header, duration, remaining, rules, pulse);

    public static MagicPlanner? FromSnapshot(TrainerSnapshot frame, uint now)
    {
        if (!frame.SceneReady || frame.ProtocolVersion != BridgeProtocol.Version) return null;
        var state = GameplayState.FromSnapshot(frame, now);
        if (!state.Known || state.Role is not (PlayerRole.Sora or PlayerRole.Roxas) ||
            (state.Blockers & (GameplayBlockers.Unknown | GameplayBlockers.Loading | GameplayBlockers.NoPlayer |
                GameplayBlockers.Dead | GameplayBlockers.Transition)) != 0) return null;
        bool Present(int i) => frame.Supports(i) && frame.HasValue(i);
        foreach (int i in (ReadOnlySpan<int>)[2, 3, 23, Slot, Slot + 1, Slot + 3])
            if (!Present(i)) return null;
        double packed = frame.Values[Slot], total = frame.Values[Slot+1], rest = frame.Values[Slot+3];
        if (!double.IsInteger(packed) || packed < 0 || packed >= (1L << 41) ||
            total != (float)total || total < 0 || total > 15300 || rest != (float)rest ||
            rest < 0 || rest > total || frame.Values[23] != rest) return null;
        long Token(int i) => state.IsControllable && Present(i) && double.IsInteger(frame.Values[i]) &&
            frame.Values[i] >= 1 && frame.Values[i] < (1L << 52) ? (long)frame.Values[i] : 0;
        long header = (long)packed;
        bool basis = state.Role == PlayerRole.Sora && (header >> 35 & 15) == 0;
        long rules = basis && (header & (1L << 40)) == 0 && (header & (4095 ^ (3 << 6))) != 0 ? Token(RuleSlot) : 0;
        int mp = (int)(header >> 18) & 255, max = (int)(header >> 26) & 255;
        bool useful = total > 0 ? rest >= 0.0001f && rest * 10 >= total : mp < max || mp >= 2;
        bool free = basis && useful && max > 0 && (header & (1L << 40)) == 0 && Present(19) && frame.Values[19] == 0 &&
            Present(501) && frame.Values[501] is 0 or 1 or 3;
        var m = new MagicPlanner(header, (float)total, (float)rest, rules, free ? Token(PulseSlot) : 0);
        if (m.Roxas != (state.Role == PlayerRole.Roxas) || (m.Roxas ? m.Form is not (0 or 10) : m.Form > 6) ||
            m.Mp > m.Maximum || m.Mp != frame.Values[2] || m.Maximum != frame.Values[3] ||
            m.Charging != (total > 0) || m.Charging && (m.Mp != 0 || m.Maximum == 0)) return null;
        return m;
    }

    public int Level(int family) => (uint)family < 6
        ? (int)(word >> (family * 2)) & 3 : throw new ArgumentOutOfRangeException(nameof(family));
    public MagicSpell? Spell(int family) => Level(family) == 0 ? null : MagicCatalog.Get(family, Level(family));
    public bool AllowsCharge(int family) => Spell(family) is { } spell &&
        (spell.Special || (word & (1L << (family + 12))) == 0);
    public bool CanEdit(int family) => RuleToken != 0 && Spell(family) is { Special: false };
    public SpellBudget Budget(int family) => Spell(family) is not { } spell ? SpellBudget.Unlearned :
        Maximum == 0 ? SpellBudget.NoGauge : Charging ? SpellBudget.Charging :
        Predict(spell, Mp, AllowsCharge(family));

    public static SpellBudget Predict(MagicSpell spell, int mp, bool allow)
    {
        ArgumentNullException.ThrowIfNull(spell);
        if ((uint)mp > 255) throw new ArgumentOutOfRangeException(nameof(mp));
        return spell.Special ? SpellBudget.All : mp >= spell.Cost ? SpellBudget.Covered :
            allow ? SpellBudget.Shortfall : SpellBudget.Blocked;
    }

    public int TargetMp(int action) => action switch
    {
        0 => Math.Min(Maximum, Mp + 30),
        1 => Mp / 2,
        _ => throw new ArgumentOutOfRangeException(nameof(action))
    };
    public bool Applicable(int action) => Maximum > 0 && (action switch
    {
        0 => !Charging && Mp < Maximum,
        1 => !Charging && Mp >= 2,
        2 => CanBoost,
        _ => false
    });
    public string PulseTip(int action, bool de) => action == 2 ? (de ? "Restzeit halbiert" : "Remaining time halved") :
        FormattableString.Invariant($"{Mp} → {TargetMp(action)} MP");

    public string Tip(bool de)
    {
        string names = string.Join(" · ", Enumerable.Range(0, 6).Select(Spell).OfType<MagicSpell>().Select(s => s.Name(de)));
        string status = MapBlocked ? (de ? "Magie hier gesperrt" : "Magic blocked here") :
            Maximum == 0 ? (de ? "Keine MP-Leiste" : "No MP gauge") :
            Charging ? (de ? $"Aufladung · {RemainingPercent}% übrig" : $"Charging · {RemainingPercent}% left") :
            string.Create(CultureInfo.InvariantCulture, $"{Mp}/{Maximum} MP");
        return names.Length == 0 ? status : status + " · " + names;
    }
}
