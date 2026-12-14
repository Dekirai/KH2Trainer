namespace KH2Trainer.Core;

public enum CommandChallengeMode { Off = 0, Attack = 1, Magic = 2, Items = 3 }

/// <summary>One coherent native command-table lease publication, independent of field-actor hooks.</summary>
public readonly record struct CommandChallengeSnapshot(bool Available, CommandChallengeMode Mode, int State,
    int Source, ulong Owner, ulong BridgeInstance, bool Effective, int Reason)
{
    public static readonly CommandChallengeSnapshot Unavailable = new(false, CommandChallengeMode.Off, 0, 0, 0, 0, false, 0);
    public bool CleanupPending => Available && State == 2;

    public static CommandChallengeSnapshot FromSnapshot(TrainerSnapshot snapshot, uint now)
    {
        if (snapshot.ProtocolVersion != BridgeProtocol.Version || !GameplayState.HasFreshPublication(snapshot, now) ||
            !Integer(snapshot, 501, 3, out uint mode) || !Integer(snapshot, 502, 2, out uint state) ||
            !Integer(snapshot, 503, 2, out uint source) || !Integer(snapshot, 504, uint.MaxValue, out uint ol) ||
            !Integer(snapshot, 505, uint.MaxValue, out uint oh) || !Integer(snapshot, 506, uint.MaxValue, out uint bl) ||
            !Integer(snapshot, 507, uint.MaxValue, out uint bh) || !Integer(snapshot, 508, 1, out uint effective) ||
            !Integer(snapshot, 509, 11, out uint reason)) return Unavailable;
        ulong owner = ol | ((ulong)oh << 32), bridge = bl | ((ulong)bh << 32);
        if (bridge == 0) return Unavailable;
        if (state == 0)
        {
            if (mode != 0 || source != 0 || owner != 0 || effective != 0) return Unavailable;
        }
        else if (mode == 0 || source == 0 || (source == 1 ? owner != 0 : owner == 0) || state == 2 && effective != 0)
            return Unavailable;
        return new(true, (CommandChallengeMode)mode, (int)state, (int)source, owner, bridge, effective != 0, (int)reason);
    }

    private static bool Integer(TrainerSnapshot snapshot, int slot, uint maximum, out uint value)
    {
        value = 0;
        if (!snapshot.Supports(slot) || !snapshot.HasValue(slot)) return false;
        double number = snapshot.Values[slot];
        if (!double.IsFinite(number) || number < 0 || number > maximum || number != Math.Truncate(number)) return false;
        value = (uint)number;
        return true;
    }
}
