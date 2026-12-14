using System.Security.Cryptography;
using KH2Trainer.Core;

namespace KH2Trainer.Twitch;

internal sealed class MechanicsEffectLease(IGameControl game, MechanicKind kind)
{
    private readonly ulong owner = NewOwner();
    private ulong bridge;
    private bool stopping, confirmed;
    private double[] parameters = [];
    public bool PendingCleanup => bridge != 0;
    public string? Detail { get; private set; }
    private bool Owns(MechanicsSnapshot s) => s.Available && s.State != 0 && s.Owner == owner && s.BridgeInstance == bridge;
    private int ExpectedMode => kind <= MechanicKind.Card ? 1 : (int)kind - 2;
    public static Readiness StartReadiness(IGameControl game, MechanicKind kind)
    {
        var s = game.Mechanics(kind);
        return !game.IsConnected || !s.Available ? Readiness.Wait("Waiting for fresh mechanic ownership.") :
            s.State != 0 || !s.Ready ? Readiness.Wait("Waiting for this mechanic to become available.") : Readiness.Ready;
    }
    public Readiness Readiness
    {
        get
        {
            var s = game.Mechanics(kind);
            return !stopping && Owns(s) && s.Active && s.Mode == ExpectedMode
                ? Readiness.Ready : Readiness.Wait("Waiting for this reward's mechanic.");
        }
    }
    public async Task AcquireAsync(double[] values, int seconds)
    {
        bool contact = kind == MechanicKind.ContactEcho;
        double max = kind <= MechanicKind.Card ? 400 : 3;
        if (bridge != 0 || stopping || seconds < 1 || seconds > (kind <= MechanicKind.Card ? 120 : 30) ||
            values.Length != (contact ? 0 : 3) || values.Any(v => !double.IsFinite(v) || v < 0 || v > max) ||
            kind <= MechanicKind.Card && values[2] < 25)
            throw new EffectRejectedException("Invalid mechanic parameters.");
        var s = game.Mechanics(kind);
        if (!game.IsConnected || !s.Available || s.State != 0 || !s.Ready)
            throw new EffectDeferredException("Waiting for the mechanic to be available.");
        bridge = s.BridgeInstance; parameters = values.ToArray();
        int command = kind <= MechanicKind.Card ? 1720 + 2 * (int)kind : 1780 + (int)kind - 3;
        try
        {
            await game.ExecuteAsync(command, [..values, seconds, (uint)owner, (uint)(owner >> 32), (uint)bridge, (uint)(bridge >> 32)],
                "Twitch · start mechanic");
        }
        catch (Exception e) { throw new EffectRejectedException("The request was not confirmed and will not be repeated. " + e.Message); }
    }
    public bool Confirm()
    {
        var s = game.Mechanics(kind);
        return confirmed = Owns(s) && s.Active && s.Mode == ExpectedMode &&
            (parameters.Length == 0 || s.First == parameters[0] && s.Second == parameters[1] && s.Third == parameters[2]);
    }
    public EffectProgress Progress
    {
        get
        {
            var s = game.Mechanics(kind);
            if (!confirmed || stopping || !game.IsConnected || !s.Available) return EffectProgress.Running;
            return Owns(s) && s.Active && s.Mode == ExpectedMode ? EffectProgress.Running : EffectProgress.Ended("The mechanic ended or its context changed.");
        }
    }
    public async Task ReleaseAsync()
    {
        stopping = true;
        if (bridge == 0 || !game.IsConnected) return;
        var s = game.Mechanics(kind);
        if (s.Available && s.BridgeInstance != bridge) { bridge = 0; Detail = null; return; }
        int command = kind <= MechanicKind.Card ? 1721 + 2 * (int)kind : 1783;
        try
        {
            await game.ExecuteAsync(command, [(uint)owner, (uint)(owner >> 32), (uint)bridge, (uint)(bridge >> 32)], "Twitch · end mechanic");
            s = game.Mechanics(kind);
            if (s.Available && !Owns(s)) { bridge = 0; Detail = null; }
            else Detail = "Waiting to confirm that the mechanic has ended.";
        }
        catch (Exception e) { Detail = "Waiting to release the mechanic: " + e.Message; }
    }
    private static ulong NewOwner()
    { ulong value; do { value = BitConverter.ToUInt64(RandomNumberGenerator.GetBytes(8)); } while (value == 0); return value; }
}
