using System.Security.Cryptography;
using KH2Trainer.Core;

namespace KH2Trainer.Twitch;

/// <summary>Acquires an orbit once. Expiry, ownership loss and an uncertain ACK never reacquire it.</summary>
internal sealed class CameraOrbitEffectLease(IGameControl game)
{
    private readonly ulong owner = NewOwner();
    private ulong bridge;
    private bool stopping, confirmed;
    public bool PendingCleanup => bridge != 0;
    public string? Detail { get; private set; }
    private bool Owns(CameraOrbitSnapshot sample) => sample.Available && sample.Active &&
        sample.Source == 2 && sample.Owner == owner && sample.BridgeInstance == bridge;
    public static Readiness StartReadiness(IGameControl game)
    {
        var sample = game.CameraOrbit;
        if (!game.IsConnected || !sample.Available)
            return Readiness.Wait("Waiting for fresh camera ownership");
        return sample.Active ? Readiness.Wait("Waiting until the current camera orbit ends") : Readiness.Ready;
    }
    public Readiness Readiness => !stopping && Owns(game.CameraOrbit)
        ? Readiness.Ready : Readiness.Wait("Waiting for this reward's camera orbit");
    public async Task AcquireAsync(double speed, int seconds)
    {
        if (stopping || bridge != 0 || !double.IsFinite(speed) || speed == 0 || Math.Abs(speed) > 90 || seconds is < 1 or > 120)
            throw new EffectRejectedException("This camera orbit cannot be started.");
        var sample = game.CameraOrbit;
        if (StartReadiness(game).Kind != ReadinessKind.Ready || !sample.Available || sample.Active)
            throw new EffectDeferredException("Waiting for an available camera.");
        bridge = sample.BridgeInstance;
        try
        {
            await game.ExecuteAsync(1523, [speed, seconds, (uint)owner, (uint)(owner >> 32), (uint)bridge, (uint)(bridge >> 32)],
                "Twitch · start camera orbit");
        }
        catch (Exception e)
        {
            throw new EffectRejectedException("The camera request was not confirmed; it will not be repeated. " + e.Message);
        }
    }
    public bool Confirm() => confirmed = Owns(game.CameraOrbit);
    public EffectProgress Progress
    {
        get
        {
            var sample = game.CameraOrbit;
            if (!confirmed || stopping || !game.IsConnected || !sample.Available) return EffectProgress.Running;
            return Owns(sample) ? EffectProgress.Running : EffectProgress.Ended("The camera orbit ended or the game took control.");
        }
    }
    public async Task ReleaseAsync()
    {
        stopping = true;
        if (bridge == 0 || !game.IsConnected) return;
        var sample = game.CameraOrbit;
        if (sample.Available && sample.BridgeInstance != bridge) { bridge = 0; Detail = null; return; }
        try
        {
            await game.ExecuteAsync(1524, [(uint)owner, (uint)(owner >> 32), (uint)bridge, (uint)(bridge >> 32)],
                "Twitch · end camera orbit");
            sample = game.CameraOrbit;
            if (sample.Available && !Owns(sample)) { bridge = 0; Detail = null; }
            else Detail = "Waiting to confirm the camera orbit has ended.";
        }
        catch (Exception e) { Detail = "Waiting to release the camera: " + e.Message; }
    }
    private static ulong NewOwner()
    {
        ulong value;
        do { value = BitConverter.ToUInt64(RandomNumberGenerator.GetBytes(8)); } while (value == 0);
        return value;
    }
}

