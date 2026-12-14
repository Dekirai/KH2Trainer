namespace KH2Trainer.Twitch;

public sealed partial class EffectContext
{
    private CameraOrbitEffectLease? cameraOrbitLease;
    internal bool HasCameraOrbitCleanup => cameraOrbitLease?.PendingCleanup == true;
    internal Readiness CameraOrbitStartReadiness => CameraOrbitEffectLease.StartReadiness(game);
    internal Readiness CameraOrbitActiveReadiness => cameraOrbitLease?.Readiness ?? Readiness.Wait("Waiting for camera ownership");
    internal EffectProgress CameraOrbitProgress => cameraOrbitLease?.Progress ?? EffectProgress.Running;
    internal async Task StartCameraOrbitAsync(double speed)
    {
        RequireControl();
        cameraOrbitLease = new(game);
        await cameraOrbitLease.AcquireAsync(speed, DurationSeconds);
        if (!await WaitUntilAsync(cameraOrbitLease.Confirm, TimeSpan.FromSeconds(2)))
            throw new EffectRejectedException("The camera orbit was not confirmed and will not be requested again.");
    }
    internal async Task ReleaseCameraOrbitAsync()
    {
        if (cameraOrbitLease == null) return;
        await cameraOrbitLease.ReleaseAsync();
        if (cameraOrbitLease.Detail is { } detail) Detail = detail;
    }
}

