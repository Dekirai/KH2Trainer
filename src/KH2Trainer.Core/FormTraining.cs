using System.Numerics;

namespace KH2Trainer.Core;

public readonly record struct TrainingProgress(int Id, int Level, int Exp, int Cap)
{
    public bool CanAdvance => Level > 0 && Level < Cap;
    public int Remaining => CanAdvance ? FormTraining.Requirement(Id, Level) - Exp : 0;
    public string Assignment(bool german)
    {
        if (!CanAdvance) throw new InvalidOperationException("No attainable next level.");
        string name = FormTraining.Name(Id, german);
        if (Id == 0) return $"{name} · {Remaining} EXP → Lv. {Level+1}";
        string reward = FormTraining.Reward(Id, Level + 1, german, false);
        return $"{name} · {Remaining} EXP → Lv. {Level + 1} · {reward}";
    }
}

public readonly record struct TrainingState(ulong First, ulong Second, bool TimerHeld)
{
    private int Owned => (int)(First >> 39) & 511;
    public int Active => (int)(First >> 48) & 7;
    public bool ExpAllowed => (First >> 51) == 1;
    public int DriveCap => 2 + BitOperations.PopCount((uint)(Owned >> 4));
    public int SummonCap => (Owned & 15) == 15 ? 7 : 2 + BitOperations.PopCount((uint)(Owned & 15));

    public TrainingProgress Get(int id)
    {
        ArgumentOutOfRangeException.ThrowIfGreaterThan((uint)id, 5u);
        int fields = (int)(((id < 3 ? First : Second) >> (13 * (id % 3))) & 8191);
        return new(id, fields & 7, fields >> 3, id == 0 ? SummonCap : DriveCap);
    }

    public static TrainingState? FromSnapshot(TrainerSnapshot frame, uint now)
    {
        if (!frame.SceneReady || frame.ProtocolVersion != BridgeProtocol.Version ||
            !GameplayState.HasFreshPublication(frame, now)) return null;
        for (int slot = 171; slot <= 172; ++slot)
        {
            if (!frame.Supports(slot) || !frame.HasValue(slot)) return null;
            double n = frame.Values[slot];
            if (!double.IsFinite(n) || n < 0 || n >= (1UL << 52) || n != Math.Truncate(n)) return null;
        }
        if (!frame.Supports(22) || !frame.HasValue(22) || frame.Values[22] is not (0 or 1)) return null;
        var state = new TrainingState((ulong)frame.Values[171], (ulong)frame.Values[172], frame.Values[22] > 0);
        if (state.First >> 39 != state.Second >> 39 || state.Active > 6) return null;
        for (int i = 0; i <= 5; i++)
        {
            var progress = state.Get(i);
            bool unlocked = (state.Owned & (i == 0 ? 15 : 1 << (i + 3))) != 0;
            if (unlocked != (progress.Level > 0)) return null;
            if (progress.Level is 0 or 7 ? progress.Exp != 0 : progress.Exp >= FormTraining.Requirement(i, progress.Level))
                return null;
        }
        return state;
    }
}

public static class FormTraining
{
    // Generated from the decoded fmlv rows and sys message IDs in form-training-20261212/training.json.
    private static readonly int[][] Costs = [
        [6, 16, 25, 42, 63, 98, 0],
        [80, 160, 280, 448, 560, 672, 0],
        [12, 24, 48, 76, 133, 157, 0],
        [3, 6, 12, 19, 23, 27, 0],
        [40, 80, 140, 224, 448, 668, 0],
        [12, 24, 48, 76, 133, 157, 0]
    ];
    private static readonly int[][] Grants = [
        [0, 0, 0, 0, 0, 0, 0],
        [0, 385, 0, 162, 0, 162, 0],
        [0, 386, 0, 412, 0, 413, 0],
        [0, 568, 0, 405, 0, 407, 0],
        [0, 387, 0, 163, 0, 163, 0],
        [0, 388, 0, 398, 0, 398, 0]
    ];
    private static readonly int[] Growth = [0, 94, 98, 564, 102, 106];
    private static readonly int[] FormItems = [0, 26, 27, 563, 31, 29];
    private static string Label(int item, bool de) => item switch
    {
        26 => de ? "Helden-Form" : "Valor Form",
        27 => de ? "Weisen-Form" : "Wisdom Form",
        563 => de ? "Limit-Form" : "Limit Form",
        31 => de ? "Meister-Form" : "Master Form",
        29 => de ? "Über-Form" : "Final Form",
        94 => de ? "Sportsfreund LV. 1" : "High Jump LV1",
        95 => de ? "Sportsfreund LV. 2" : "High Jump LV2",
        96 => de ? "Sportsfreund LV. 3" : "High Jump LV3",
        97 => de ? "Sportsfreund LV. MAX" : "High Jump MAX",
        98 => de ? "Sprint LV. 1" : "Quick Run LV1",
        99 => de ? "Sprint LV. 2" : "Quick Run LV2",
        100 => de ? "Sprint LV. 3" : "Quick Run LV3",
        101 => de ? "Sprint LV. MAX" : "Quick Run MAX",
        564 => de ? "Ausweichrolle LV. 1" : "Dodge Roll LV 1",
        565 => de ? "Ausweichrolle LV. 2" : "Dodge Roll LV 2",
        566 => de ? "Ausweichrolle LV. 3" : "Dodge Roll LV 3",
        567 => de ? "Ausweichrolle LV. MAX" : "Dodge Roll MAX",
        102 => de ? "Luftsprung LV. 1" : "Aerial Dodge LV1",
        103 => de ? "Luftsprung LV. 2" : "Aerial Dodge LV2",
        104 => de ? "Luftsprung LV. 3" : "Aerial Dodge LV3",
        105 => de ? "Luftsprung LV. MAX" : "Aerial Dodge MAX",
        106 => de ? "Gleiter LV. 1" : "Glide LV1",
        107 => de ? "Gleiter LV. 2" : "Glide LV2",
        108 => de ? "Gleiter LV. 3" : "Glide LV3",
        109 => de ? "Gleiter LV. MAX" : "Glide MAX",
        385 => de ? "Auto-Helden-Form" : "Auto Valor",
        386 => de ? "Auto-Weisen-Form" : "Auto Wisdom",
        568 => de ? "Auto-Limit-Form" : "Auto Limit",
        387 => de ? "Auto-Meister-Form" : "Auto Master",
        388 => de ? "Auto-Über-Form" : "Auto Final",
        162 => de ? "Combo +" : "Combo Plus",
        163 => de ? "Luft-Combo +" : "Air Combo Plus",
        398 => de ? "Form-Boost" : "Form Boost",
        405 => de ? "Charmeur" : "Draw",
        407 => de ? "Glücks-Boost" : "Lucky Lucky",
        412 => de ? "Esprit" : "MP Rage",
        413 => de ? "MP-Hast" : "MP Haste",
        _ => throw new ArgumentOutOfRangeException(nameof(item))
    };

    public static int Requirement(int id, int level) => Costs[id][level-1];
    public static string Name(int id, bool de) => id == 0 ? de ? "Beschwörungen" : "Summons" : Label(FormItems[id],de);
    public static string Reward(int id, int level, bool de, bool includeForm = true)
    {
        if (id == 0) return de ? "Beschwörungsstufe" : "Summon level";
        int grant = Grants[id][level-1];
        if (grant != 0) return Label(grant, de);
        if (level is not (3 or 5 or 7)) throw new ArgumentOutOfRangeException(nameof(level));
        int skill = Growth[id] + (level-3)/2;
        return includeForm ? $"Sora · {Label(skill, de)}    /    Form · {Label(skill+1,de)}" : Label(skill,de);
    }

    public static string Method(int id, bool de) => id switch
    {
        0 => de ? "Verbrauche Beschwörungsleisten. Jeder abgezählte Balken gibt 1 EXP." :
                  "Spend summon gauge bars. Each bar counted down gives 1 EXP.",
        1 => de ? "Lande Treffer mit der Helden-Form. Jeder gewertete Treffer gibt 1 EXP." :
                  "Land hits in Valor Form. Each qualifying hit gives 1 EXP.",
        2 => de ? "Besiege Herzlose in der Weisen-Form. Jeder gewertete Sieg gibt 1 EXP." :
                  "Defeat Heartless in Wisdom Form. Each qualifying defeat gives 1 EXP.",
        3 => de ? "Schließe ein Limit ab. Hypernova, A hui hou!, Da Capo und Tribunal geben je 1 EXP." :
                  "Finish a limit. Giga Impact, Finish, The End and Judgment each give 1 EXP.",
        4 => de ? "Sammle Drive-Kugeln in der Meister-Form. Kleine geben 1 EXP, große 3 EXP." :
                  "Collect Drive orbs in Master Form. Small orbs give 1 EXP and large orbs give 3 EXP.",
        5 => de ? "Besiege Niemande in der Über-Form. Jeder gewertete Sieg gibt 1 EXP." :
                  "Defeat Nobodies in Final Form. Each qualifying defeat gives 1 EXP.",
        _ => throw new ArgumentOutOfRangeException(nameof(id))
    };
}
