using KH2Trainer.Core;
namespace KH2Trainer.Twitch;

public sealed partial class EffectContext
{
    private MechanicsEffectLease? mechanicsLease;
    internal bool HasMechanicsCleanup => mechanicsLease?.PendingCleanup == true;
    internal Readiness MechanicsStartReadiness(MechanicKind kind) => MechanicsEffectLease.StartReadiness(game, kind);
    internal Readiness MechanicsActiveReadiness => mechanicsLease?.Readiness ?? Readiness.Wait("Waiting for mechanic ownership.");
    internal EffectProgress MechanicsProgress => mechanicsLease?.Progress ?? EffectProgress.Running;
    internal async Task StartMechanicsAsync(MechanicKind kind, params double[] values)
    {
        RequireControl();
        mechanicsLease = new(game, kind);
        await mechanicsLease.AcquireAsync(values, DurationSeconds);
        if (!await WaitUntilAsync(mechanicsLease.Confirm, TimeSpan.FromSeconds(2)))
            throw new EffectRejectedException("The mechanic was not confirmed and will not be requested again.");
    }
    internal async Task ReleaseMechanicsAsync()
    {
        if (mechanicsLease == null) return;
        await mechanicsLease.ReleaseAsync();
        if (mechanicsLease.Detail is { } detail) Detail = detail;
    }
}
