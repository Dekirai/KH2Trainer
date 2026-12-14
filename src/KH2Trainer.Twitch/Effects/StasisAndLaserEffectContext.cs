using KH2Trainer.Core;
namespace KH2Trainer.Twitch;
public sealed partial class EffectContext
{
    private TargetStasisEffectLease? targetStasisLease;
    private LaserBarrageEffectLease? laserBarrageLease;
    internal bool HasTargetStasisCleanup => targetStasisLease?.PendingCleanup == true;
    internal bool HasLaserBarrageCleanup => laserBarrageLease?.PendingCleanup == true;
    internal Readiness TargetStasisStartReadiness => TargetStasisEffectLease.StartReadiness(game);
    internal Readiness LaserBarrageStartReadiness(LaserBarrageKind kind) => LaserBarrageEffectLease.StartReadiness(game, kind);
    internal Readiness TargetStasisActiveReadiness => targetStasisLease?.Readiness ?? Readiness.Wait("Waiting for target-stasis ownership.");
    internal Readiness LaserBarrageActiveReadiness => laserBarrageLease?.Readiness ?? Readiness.Wait("Waiting for laser-control ownership.");
    internal EffectProgress TargetStasisProgress => targetStasisLease?.Progress ?? EffectProgress.Running;
    internal EffectProgress LaserBarrageProgress => laserBarrageLease?.Progress ?? EffectProgress.Running;
    internal async Task StartTargetStasisAsync()
    {
        RequireControl(); Established = false;
        targetStasisLease = new(game);
        await targetStasisLease.AcquireAsync(DurationSeconds);
        if (!await WaitUntilAsync(targetStasisLease.Confirm, TimeSpan.FromSeconds(4)))
            throw new EffectRejectedException("The selected enemy's native update pause was not confirmed and will not be repeated.");
        Established = true;
    }
    internal async Task StartLaserBarrageAsync(LaserBarrageKind kind, int value)
    {
        RequireControl(); Established = false;
        laserBarrageLease = new(game, kind);
        await laserBarrageLease.AcquireAsync(DurationSeconds, value);
        if (!await WaitUntilAsync(laserBarrageLease.Confirm, TimeSpan.FromSeconds(2)))
            throw new EffectRejectedException("The laser control was not confirmed and will not be repeated.");
        Established = true;
    }
    internal async Task ReleaseTargetStasisAsync()
    {
        if (targetStasisLease == null) return;
        await targetStasisLease.ReleaseAsync();
        if (targetStasisLease.Detail is {} detail) Detail = detail;
    }
    internal async Task ReleaseLaserBarrageAsync()
    {
        if (laserBarrageLease == null) return;
        await laserBarrageLease.ReleaseAsync();
        if (laserBarrageLease.Detail is {} detail) Detail = detail;
    }
}
