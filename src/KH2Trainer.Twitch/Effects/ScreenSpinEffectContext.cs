namespace KH2Trainer.Twitch;

public sealed partial class EffectContext
{
    private ScreenSpinEffectLease? screenSpinLease;
    internal bool HasScreenSpinCleanup => screenSpinLease?.PendingCleanup == true;
    internal Readiness ScreenSpinStartReadiness => ScreenSpinEffectLease.StartReadiness(game);
    internal Readiness ScreenSpinActiveReadiness => screenSpinLease?.Readiness ?? Readiness.Wait("Waiting for screen draw ownership");
    internal EffectProgress ScreenSpinProgress => screenSpinLease?.Progress ?? EffectProgress.Running;
    internal async Task StartScreenSpinAsync(double speed)
    {
        RequireControl();
        screenSpinLease = new(game);
        await screenSpinLease.AcquireAsync(speed, DurationSeconds);
        if (!await WaitUntilAsync(screenSpinLease.Confirm, TimeSpan.FromSeconds(2)))
            throw new EffectRejectedException("The screen spin was not confirmed and will not be requested again.");
    }
    internal async Task ReleaseScreenSpinAsync()
    {
        if (screenSpinLease == null) return;
        await screenSpinLease.ReleaseAsync();
        if (screenSpinLease.Detail is { } detail) Detail = detail;
    }
}

