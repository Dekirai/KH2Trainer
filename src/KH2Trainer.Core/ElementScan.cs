using System.Globalization;

namespace KH2Trainer.Core;

/// <summary>Received-hit factors for a single manual target. These are inputs to the normal path, not HP deltas.</summary>
public sealed record ElementScan
{
    public const int Slot = 109;
    private static readonly string[] En = ["Physical", "Fire", "Blizzard", "Thunder", "Dark", "Light"];
    private static readonly string[] De = ["Physisch", "Feuer", "Eis", "Blitz", "Dunkel", "Licht"];
    private readonly ulong received;
    private readonly ulong player;
    public int General { get; }
    public int Parameter { get; }
    public int Users { get; }
    public int Highest { get; }
    public int TopMask { get; }
    public int ZeroMask { get; }

    private ElementScan(TrainerSnapshot frame)
    {
        player = (ulong)frame.Values[Slot];
        General = (int)frame.Values[285];
        Parameter = (int)frame.Values[294];
        Users = (int)frame.Values[296];
        for (int i = 0; i < 6; ++i)
        {
            received |= (ulong)frame.Values[279 + i] << (8 * i);
            int product = BasisPoints(i);
            if (product == 0) { ZeroMask |= 1 << i; continue; }
            if (product > Highest) { Highest = product; TopMask = 0; }
            if (product == Highest) TopMask |= 1 << i;
        }
    }

    public static ElementScan? FromSnapshot(TrainerSnapshot frame, uint now)
    {
        if (!frame.SceneReady || frame.ProtocolVersion != BridgeProtocol.Version) return null;
        var state = GameplayState.FromSnapshot(frame, now);
        if (!state.Known || state.Role is not (PlayerRole.Sora or PlayerRole.Roxas) ||
            (state.Blockers & (GameplayBlockers.Unknown | GameplayBlockers.Loading | GameplayBlockers.Transition |
                               GameplayBlockers.NoPlayer | GameplayBlockers.Dead)) != 0) return null;
        bool Valid(int slot, double max) => frame.Supports(slot) && frame.HasValue(slot) &&
            frame.Values[slot] >= 0 && frame.Values[slot] <= max && double.IsInteger(frame.Values[slot]);
        if (!Valid(Slot,(1UL << 48)-1) || !Valid(294,65535) || !Valid(296,int.MaxValue) || frame.Values[296] < 1)
            return null;
        for (int i = 279; i <= 285; ++i) if (!Valid(i,255)) return null;
        return new ElementScan(frame);
    }

    public static string Name(int i, bool de) => (de ? De : En)[i];
    public int Raw(int i) => i is >= 0 and < 6 ? (byte)(received >> (8*i)) : throw new ArgumentOutOfRangeException(nameof(i));
    public int BasisPoints(int i) => Raw(i) * General;
    public int? PlayerFactor(int i) => i is >= 1 and <= 3 ? (ushort)(player >> ((i-1)*16)) : null;
    public static string Percent(int hundredths, bool de) =>
        (hundredths / 100m).ToString("0.##", CultureInfo.GetCultureInfo(de ? "de-DE" : "en-US")) + (de ? " %" : "%");

    public string Tip(bool de) => Describe(TopMask, ZeroMask, Highest, de);
    public static string Describe(int topMask, int zeroMask, int hundredths, bool de)
    {
        string List(int mask) => string.Join(", ", Enumerable.Range(0,6).Where(i => (mask & 1 << i) != 0).Select(i => Name(i,de)));
        string pct = Percent(hundredths, de);
        if (zeroMask == 63 || topMask == 63)
            return de ? $"Standardtreffer · Alle sechs Zielfaktoren {pct}" : $"Standard hits · All six target factors {pct}";
        string top = de ? $"Höchster Zielfaktor · {List(topMask)} {pct}" : $"Highest target factor · {List(topMask)} {pct}";
        return zeroMask == 0 ? top : top + $" · {Percent(0,de)} {List(zeroMask)}";
    }
}
