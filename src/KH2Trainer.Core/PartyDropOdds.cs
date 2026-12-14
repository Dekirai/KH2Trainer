using System.Globalization;

namespace KH2Trainer.Core;

public readonly record struct PartyDropOdds(bool? RollsEnabled, float? Factor)
{
    public const int EnabledSlot = 111;
    public const int FactorSlot = 358;

    internal static PartyDropOdds Read(TrainerSnapshot frame)
    {
        if (!frame.Supports(EnabledSlot) || !frame.HasValue(EnabledSlot)) return default;
        double enabled = frame.Values[EnabledSlot];
        if (enabled == 0) return new(false, null);
        if (enabled != 1) return default;
        if (!frame.Supports(FactorSlot) || !frame.HasValue(FactorSlot)) return new(true, null);
        double value = frame.Values[FactorSlot];
        float factor = (float)value;
        return new(true, float.IsFinite(factor) && (double)factor == value ? factor : null);
    }

    public string Describe(string baseText, int[] rates, bool german)
    {
        if (RollsEnabled == false)
            return baseText + (german ? " · Itemwürfe derzeit aus" : " · Item rolls currently off");
        if (RollsEnabled != true || Factor is not float factor) return baseText;
        var culture = CultureInfo.GetCultureInfo(german ? "de-DE" : "en-US");
        var percentages = rates.Select(rate =>
        {
            float threshold = Math.Clamp(rate * factor, 0f, 100f);
            string value = threshold.ToString("0.##", culture);
            if (threshold > 0 && value == "0") value = "<" + 0.01.ToString(culture);
            if (threshold < 100 && value == "100") value = ">99" + culture.NumberFormat.NumberDecimalSeparator + "99";
            return value + (german ? " %" : "%");
        });
        return baseText + (german ? " · Mit Gruppe " : " · With party ") + string.Join(" + ", percentages);
    }
}
