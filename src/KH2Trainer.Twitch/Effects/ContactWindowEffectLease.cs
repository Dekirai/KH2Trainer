using System.Security.Cryptography;
using KH2Trainer.Core;
namespace KH2Trainer.Twitch;

internal sealed class ContactWindowEffectLease(IGameControl game, ContactWindowMode mode, ContactReceiver receiver)
{
    private readonly ulong owner=NewOwner();
    private ulong bridge,generation;
    private double parameter;
    private bool stopping,confirmed;
    public bool PendingCleanup => bridge!=0;
    public string? Detail { get; private set; }
    private bool Owns(ContactWindowSnapshot s) => s.Available && s.State!=0 && s.Owner==owner &&
        s.BridgeInstance==bridge && (generation==0 || s.Generation==generation);
    public static Readiness StartReadiness(IGameControl game,ContactWindowMode mode,ContactReceiver receiver)
    {
        var s=game.ContactWindow;
        return game.IsConnected && s.Available && s.State==0 && s.Ready(mode,receiver) ? Readiness.Ready :
            Readiness.Wait("Waiting for a supported recipient and an unused hit-window session.");
    }
    public Readiness Readiness
    {
        get { var s=game.ContactWindow;return !stopping && Owns(s) && s.Active && s.Mode==mode && s.Receiver==receiver ? Readiness.Ready :
            Readiness.Wait("Waiting for this reward's hit-window session."); }
    }
    public async Task AcquireAsync(double value,int seconds)
    {
        if (bridge!=0 || stopping || seconds is <1 or >30 || !double.IsFinite(value) ||
            mode switch { ContactWindowMode.GroupWindow => value<0||value>4,
                ContactWindowMode.RepeatInterval => value<25||value>100||value!=Math.Truncate(value),
                ContactWindowMode.SingleContact => value!=0, _=>true })
            throw new EffectRejectedException("Invalid hit-window parameters.");
        var s=game.ContactWindow;
        if(!game.IsConnected || !s.Available || s.State!=0 || !s.Ready(mode,receiver))
            throw new EffectDeferredException("Waiting for the hit-window session to become available.");
        bridge=s.BridgeInstance;parameter=value;
        try { await game.ExecuteAsync(1819+(int)mode,[value,(int)receiver,0,seconds,(uint)owner,(uint)(owner>>32),(uint)bridge,(uint)(bridge>>32)],"Twitch · hit windows"); }
        catch(Exception e) { throw new EffectRejectedException("The hit-window request was not confirmed and will not be repeated. "+e.Message); }
    }
    public bool Confirm()
    {
        var s=game.ContactWindow;
        if(stopping || !game.IsConnected || !Owns(s) || !s.Active || s.Mode!=mode || s.Receiver!=receiver ||
            mode==ContactWindowMode.GroupWindow && s.GroupFactor!=parameter ||
            mode==ContactWindowMode.RepeatInterval && s.RepeatPercent!=parameter) return false;
        generation=s.Generation;confirmed=true;return true;
    }
    public EffectProgress Progress
    {
        get { var s=game.ContactWindow;return !confirmed || stopping || !game.IsConnected || !s.Available || Owns(s)&&s.Active&&s.Mode==mode&&s.Receiver==receiver ?
            EffectProgress.Running : EffectProgress.Ended("The hit-window session ended or its recipient changed."); }
    }
    public async Task ReleaseAsync()
    {
        stopping=true;if(bridge==0 || !game.IsConnected)return;
        var s=game.ContactWindow;
        if(s.Available && (s.BridgeInstance!=bridge || generation!=0 && s.State!=0 && s.Owner==owner && s.Generation!=generation))
        {bridge=0;Detail=null;return;}
        try
        {
            await game.ExecuteAsync(1823,[(uint)owner,(uint)(owner>>32),(uint)bridge,(uint)(bridge>>32)],"Twitch · end hit windows");
            s=game.ContactWindow;
            if(s.Available && (!Owns(s))){bridge=0;Detail=null;}
            else Detail="Waiting for the hit-window hook to finish releasing.";
        }
        catch(Exception e){Detail="Waiting to release hit windows: "+e.Message;}
    }
    private static ulong NewOwner()
    { ulong value;do{value=BitConverter.ToUInt64(RandomNumberGenerator.GetBytes(8));}while(value==0);return value; }
}
