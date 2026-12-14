using System.Security.Cryptography;
using KH2Trainer.Core;

namespace KH2Trainer.Twitch;

/// <summary>One durable owner identity; initialization is distinct from request admission.</summary>
internal sealed class ReinforcementEffectLease(IGameControl game)
{
    private readonly ulong owner = NewOwner();
    private ulong bridge, generation;
    private bool stopping, confirmed;
    public bool PendingCleanup => bridge != 0;
    public string? Detail { get; private set; }
    private ReinforcementEntry? Owned(ReinforcementSnapshot sample) => sample.Available && sample.BridgeInstance == bridge &&
        sample.Find(owner) is { } entry && (generation == 0 || entry.Generation == generation) ? entry : null;
    public static Readiness StartReadiness(IGameControl game)
    {
        var sample = game.Reinforcements;
        return game.IsConnected && sample.Available && sample.Ready && sample.Count < 3 ? Readiness.Ready :
            Readiness.Wait("Lock on to a supported loaded enemy and wait for a reinforcement slot.");
    }
    public Readiness Readiness => !stopping && Owned(game.Reinforcements) is { Initialized: true } ? Readiness.Ready :
        Readiness.Wait("Waiting for this reward's initialized reinforcement.");
    public async Task AcquireAsync(int seconds)
    {
        if (stopping || bridge != 0 || seconds is < 1 or > 120) throw new EffectRejectedException("This reinforcement cannot be started.");
        var sample = game.Reinforcements;
        if (!game.IsConnected || !sample.Available || !sample.Ready || sample.Count >= 3)
            throw new EffectDeferredException("Waiting for a supported locked enemy and a reinforcement slot.");
        bridge = sample.BridgeInstance;
        try { await game.ExecuteAsync(1680, [seconds, (uint)owner, (uint)(owner >> 32), (uint)bridge, (uint)(bridge >> 32)], "Twitch · enemy reinforcements"); }
        catch (Exception e) { throw new EffectRejectedException("The reinforcement request was not confirmed; it will not be repeated. " + e.Message); }
    }
    public bool Confirm()
    {
        if (stopping || !game.IsConnected || Owned(game.Reinforcements) is not { Initialized: true } entry) return false;
        generation = entry.Generation; confirmed = true; return true;
    }
    public EffectProgress Progress
    {
        get
        {
            var sample = game.Reinforcements;
            if (!confirmed || stopping || !game.IsConnected || !sample.Available) return EffectProgress.Running;
            return Owned(sample) is { State: 1 or 2 } ? EffectProgress.Running : EffectProgress.Ended("The reinforcement is leaving or has ended.");
        }
    }
    public async Task ReleaseAsync()
    {
        stopping = true;
        if (bridge == 0 || !game.IsConnected) return;
        var sample = game.Reinforcements;
        if (sample.Available && (sample.BridgeInstance != bridge ||
            (generation != 0 && sample.Find(owner) is { } replaced && replaced.Generation != generation)))
        { bridge = 0; Detail = null; return; }
        // Even an absent pre-command snapshot cannot retire an uncertain queued
        // acquire. An ordered owner-specific stop must be acknowledged first.
        try
        {
            await game.ExecuteAsync(1681, [(uint)owner, (uint)(owner >> 32), (uint)bridge, (uint)(bridge >> 32)], "Twitch · end enemy reinforcements");
            sample = game.Reinforcements;
            if (sample.Available && (sample.BridgeInstance != bridge || sample.Find(owner) == null)) { bridge = 0; Detail = null; }
            else Detail = "Waiting for the reinforcement to finish leaving.";
        }
        catch (Exception e) { Detail = "Waiting to release the reinforcement: " + e.Message; }
    }
    private static ulong NewOwner()
    {
        ulong value; do { value = BitConverter.ToUInt64(RandomNumberGenerator.GetBytes(8)); } while (value == 0); return value;
    }
}
