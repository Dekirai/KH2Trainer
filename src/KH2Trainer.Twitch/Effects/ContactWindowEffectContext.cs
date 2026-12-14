using KH2Trainer.Core;
namespace KH2Trainer.Twitch;
public sealed partial class EffectContext
{
    private ContactWindowEffectLease? contactWindowLease;
    internal bool HasContactWindowCleanup => contactWindowLease?.PendingCleanup==true;
    internal Readiness ContactWindowStartReadiness(ContactWindowMode mode,ContactReceiver receiver) => ContactWindowEffectLease.StartReadiness(game,mode,receiver);
    internal Readiness ContactWindowActiveReadiness => contactWindowLease?.Readiness ?? Readiness.Wait("Waiting for hit-window ownership.");
    internal EffectProgress ContactWindowProgress => contactWindowLease?.Progress ?? EffectProgress.Running;
    internal async Task StartContactWindowAsync(ContactWindowMode mode,ContactReceiver receiver,double value)
    {
        RequireControl();contactWindowLease=new(game,mode,receiver);
        await contactWindowLease.AcquireAsync(value,DurationSeconds);
        if(!await WaitUntilAsync(contactWindowLease.Confirm,TimeSpan.FromSeconds(2)))
            throw new EffectRejectedException("The hit-window session was not confirmed and will not be repeated.");
    }
    internal async Task ReleaseContactWindowAsync()
    {
        if(contactWindowLease==null)return;
        await contactWindowLease.ReleaseAsync();
        if(contactWindowLease.Detail is {} detail)Detail=detail;
    }
}
