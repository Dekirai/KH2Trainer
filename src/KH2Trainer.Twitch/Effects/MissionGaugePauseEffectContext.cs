using KH2Trainer.Core;
namespace KH2Trainer.Twitch;
public sealed partial class EffectContext
{
    private MissionGaugePauseEffectLease? missionGaugePauseLease;
    internal bool HasMissionGaugePauseCleanup=>missionGaugePauseLease?.PendingCleanup==true;
    internal Readiness MissionGaugePauseStartReadiness=>MissionGaugePauseEffectLease.StartReadiness(game);
    internal Readiness MissionGaugePauseActiveReadiness=>missionGaugePauseLease?.Readiness??Readiness.Wait("Waiting for gauge-pause ownership.");
    internal EffectProgress MissionGaugePauseProgress=>missionGaugePauseLease?.Progress??EffectProgress.Running;
    internal async Task StartMissionGaugePauseAsync()
    {
        RequireControl();missionGaugePauseLease=new(game);await missionGaugePauseLease.AcquireAsync(DurationSeconds);
        if(!await WaitUntilAsync(missionGaugePauseLease.Confirm,TimeSpan.FromSeconds(2)))
            throw new EffectRejectedException("The mission gauge pause was not confirmed and will not be repeated.");
    }
    internal async Task ReleaseMissionGaugePauseAsync()
    {
        if(missionGaugePauseLease==null)return;await missionGaugePauseLease.ReleaseAsync();
        if(missionGaugePauseLease.Detail is {} detail)Detail=detail;
    }
}
