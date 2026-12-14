namespace KH2Trainer.Twitch;
public sealed partial class EffectContext
{
    private GummiDrainEffectLease? gummiDrainLease;
    internal bool HasGummiDrainCleanup=>gummiDrainLease?.PendingCleanup==true;
    internal Readiness GummiDrainStartReadiness=>GummiDrainEffectLease.StartReadiness(game);
    internal Readiness GummiDrainActiveReadiness=>gummiDrainLease?.Readiness??Readiness.Wait("Waiting for Drain ownership.");
    internal EffectProgress GummiDrainProgress=>gummiDrainLease?.Progress??EffectProgress.Running;
    internal async Task StartGummiDrainAsync()
    {
        RequireControl();gummiDrainLease=new(game);await gummiDrainLease.AcquireAsync(DurationSeconds);
        if(!await WaitUntilAsync(gummiDrainLease.Confirm,TimeSpan.FromSeconds(6)))
            throw new EffectRejectedException("Native Drain absorption was not confirmed and will not be repeated.");
    }
    internal async Task ReleaseGummiDrainAsync()
    {
        if(gummiDrainLease==null)return;await gummiDrainLease.ReleaseAsync();
        if(gummiDrainLease.Detail is {} detail)Detail=detail;
    }
}
