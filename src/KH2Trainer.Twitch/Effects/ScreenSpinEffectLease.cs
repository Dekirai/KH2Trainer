using System.Security.Cryptography;
using KH2Trainer.Core;

namespace KH2Trainer.Twitch;

/// <summary>Acquires one bounded screen spin; requires a native draw before confirming it.</summary>
internal sealed class ScreenSpinEffectLease(IGameControl game)
{
    private readonly ulong owner = NewOwner();
    private ulong bridge;
    private bool stopping, confirmed;
    public bool PendingCleanup => bridge != 0;
    public string? Detail { get; private set; }
    private bool Owns(ScreenSpinSnapshot sample) => sample.Available && sample.Active &&
        sample.Source == 2 && sample.Owner == owner && sample.BridgeInstance == bridge;
    public static Readiness StartReadiness(IGameControl game)
    {
        var sample = game.ScreenSpin;
        if (!game.IsConnected || !sample.Available)
            return Readiness.Wait("Waiting for fresh screen effect ownership");
        return !sample.Ready || sample.Active ? Readiness.Wait("Waiting until the current screen spin ends") : Readiness.Ready;
    }
    public Readiness Readiness => !stopping && Owns(game.ScreenSpin)
        ? Readiness.Ready : Readiness.Wait("Waiting for this reward's screen spin");
    public async Task AcquireAsync(double speed, int seconds)
    {
        if (stopping || bridge != 0 || !double.IsFinite(speed) || speed == 0 || Math.Abs(speed) > 90 || seconds is < 1 or > 30)
            throw new EffectRejectedException("This screen spin cannot be started.");
        var sample = game.ScreenSpin;
        if (StartReadiness(game).Kind != ReadinessKind.Ready || !sample.Available || sample.Active)
            throw new EffectDeferredException("Waiting for an available screen effect.");
        bridge = sample.BridgeInstance;
        try
        {
            await game.ExecuteAsync(1650, [speed, seconds, (uint)owner, (uint)(owner >> 32), (uint)bridge, (uint)(bridge >> 32)],
                "Twitch · start screen spin");
        }
        catch (Exception e)
        {
            throw new EffectRejectedException("The screen effect request was not confirmed; it will not be repeated. " + e.Message);
        }
    }
    public bool Confirm()
    {
        var sample = game.ScreenSpin;
        return confirmed = Owns(sample) && sample.DrawCount > 0;
    }
    public EffectProgress Progress
    {
        get
        {
            var sample = game.ScreenSpin;
            if (!confirmed || stopping || !game.IsConnected || !sample.Available) return EffectProgress.Running;
            return Owns(sample) ? EffectProgress.Running : EffectProgress.Ended("The screen spin ended or the game took control.");
        }
    }
    public async Task ReleaseAsync()
    {
        stopping = true;
        if (bridge == 0 || !game.IsConnected) return;
        var sample = game.ScreenSpin;
        if (sample.Available && sample.BridgeInstance != bridge) { bridge = 0; Detail = null; return; }
        try
        {
            await game.ExecuteAsync(1651, [(uint)owner, (uint)(owner >> 32), (uint)bridge, (uint)(bridge >> 32)],
                "Twitch · end screen spin");
            sample = game.ScreenSpin;
            if (sample.Available && !Owns(sample)) { bridge = 0; Detail = null; }
            else Detail = "Waiting to confirm the screen spin has ended.";
        }
        catch (Exception e) { Detail = "Waiting to release the screen effect: " + e.Message; }
    }
    private static ulong NewOwner()
    {
        ulong value;
        do { value = BitConverter.ToUInt64(RandomNumberGenerator.GetBytes(8)); } while (value == 0);
        return value;
    }
}

