using System.Security.Cryptography;
using KH2Trainer.Core;
namespace KH2Trainer.Twitch;

internal sealed class TargetStasisEffectLease(IGameControl game)
{
    private readonly ulong owner=NewOwner();
    private ulong bridge,generation;
    private bool stopping,confirmed;
    public bool PendingCleanup=>bridge!=0;
    public string? Detail{get;private set;}
    private bool Owns(TargetStasisSnapshot s)=>s.Available&&s.State!=0&&s.Owner==owner&&s.BridgeInstance==bridge&&(generation==0||s.Generation==generation);
    public static Readiness StartReadiness(IGameControl game)
    {
        var s=game.TargetStasis;
        return game.IsConnected&&s.Available&&s.State==0&&s.Ready?Readiness.Ready:
            Readiness.Wait("Waiting for a living locked enemy and an unused target stasis.");
    }
    public Readiness Readiness
    {
        get{var s=game.TargetStasis;return !stopping&&Owns(s)&&s.Active?Readiness.Ready:
            Readiness.Wait("Waiting for this reward's target stasis.");}
    }
    public async Task AcquireAsync(int seconds)
    {
        if(bridge!=0||stopping||seconds is <1 or >30)throw new EffectRejectedException("Invalid target-stasis request.");
        var s=game.TargetStasis;
        if(!game.IsConnected||!s.Available||s.State!=0||!s.Ready)throw new EffectDeferredException("Waiting for target stasis readiness.");
        bridge=s.BridgeInstance;
        try{await game.ExecuteAsync(1940,[seconds,(uint)owner,(uint)(owner>>32),(uint)bridge,(uint)(bridge>>32)],"Twitch · pause the selected enemy");}
        catch(Exception e){throw new EffectRejectedException("The target stasis was not confirmed and will not be requested again. "+e.Message);}
    }
    public bool Confirm()
    {
        var s=game.TargetStasis;
        if(stopping||!game.IsConnected||!Owns(s)||!s.Active)return false;
        generation=s.Generation;confirmed=true;return true;
    }
    public EffectProgress Progress
    {
        get{var s=game.TargetStasis;return !confirmed||stopping||!game.IsConnected||!s.Available||Owns(s)&&s.Active?
            EffectProgress.Running:EffectProgress.Ended("The target stasis ended or its target changed.");}
    }
    public async Task ReleaseAsync()
    {
        stopping=true;if(bridge==0||!game.IsConnected)return;
        var s=game.TargetStasis;
        if(s.Available&&(s.BridgeInstance!=bridge||generation!=0&&s.State!=0&&s.Owner==owner&&s.Generation!=generation))
        {bridge=0;Detail=null;return;}
        try
        {
            await game.ExecuteAsync(1941,[(uint)owner,(uint)(owner>>32),(uint)bridge,(uint)(bridge>>32)],"Twitch · release target stasis");
            s=game.TargetStasis;
            if(s.Available&&!Owns(s)){bridge=0;Detail=null;}else Detail="Waiting for this target stasis to finish releasing.";
        }
        catch(Exception e){Detail="Waiting to release the target stasis: "+e.Message;}
    }
    private static ulong NewOwner(){ulong value;do{value=BitConverter.ToUInt64(RandomNumberGenerator.GetBytes(8));}while(value==0);return value;}
}
