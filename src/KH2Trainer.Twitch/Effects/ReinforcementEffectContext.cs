namespace KH2Trainer.Twitch;

public sealed partial class EffectContext
{
    private ReinforcementEffectLease? reinforcementLease;
    internal bool HasReinforcementCleanup => reinforcementLease?.PendingCleanup == true;
    internal Readiness ReinforcementStartReadiness => ReinforcementEffectLease.StartReadiness(game);
    internal Readiness ReinforcementActiveReadiness => reinforcementLease?.Readiness ?? Readiness.Wait("Waiting for reinforcement ownership");
    internal EffectProgress ReinforcementProgress => reinforcementLease?.Progress ?? EffectProgress.Running;
    internal async Task StartReinforcementAsync()
    {
        RequireControl(); reinforcementLease = new(game);
        await reinforcementLease.AcquireAsync(DurationSeconds);
        if (!await WaitUntilAsync(reinforcementLease.Confirm, TimeSpan.FromSeconds(4)))
            throw new EffectRejectedException("The reinforcement did not finish initializing; it will not be requested again.");
    }
    internal async Task ReleaseReinforcementAsync()
    {
        if (reinforcementLease == null) return;
        await reinforcementLease.ReleaseAsync();
        if (reinforcementLease.Detail is { } detail) Detail = detail;
    }
}
