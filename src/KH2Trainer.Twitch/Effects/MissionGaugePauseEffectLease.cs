using System.Security.Cryptography;
using KH2Trainer.Core;
namespace KH2Trainer.Twitch;

internal sealed class MissionGaugePauseEffectLease(IGameControl game)
{
    private readonly ulong owner=NewOwner();
    private ulong bridge,generation;
    private bool stopping,confirmed;
    public bool PendingCleanup=>bridge!=0;
    public string? Detail{get;private set;}
    private bool Owns(MissionGaugePauseSnapshot s)=>s.Available&&s.State!=0&&s.Owner==owner&&s.BridgeInstance==bridge&&(generation==0||s.Generation==generation);
    public static Readiness StartReadiness(IGameControl game)
    {
        var s=game.MissionGaugePause;
        return game.IsConnected&&s.Available&&s.State==0&&s.Ready?Readiness.Ready:
            Readiness.Wait("Waiting for active mission gauges and an unused gauge pause.");
    }
    public Readiness Readiness
    {
        get{var s=game.MissionGaugePause;return !stopping&&Owns(s)&&s.Active?Readiness.Ready:
            Readiness.Wait("Waiting for this reward's mission gauge pause.");}
    }
    public async Task AcquireAsync(int seconds)
    {
        if(bridge!=0||stopping||seconds is <1 or >120)throw new EffectRejectedException("Invalid mission-gauge pause request.");
        var s=game.MissionGaugePause;
        if(!game.IsConnected||!s.Available||s.State!=0||!s.Ready)throw new EffectDeferredException("Waiting for mission gauge pause readiness.");
        bridge=s.BridgeInstance;
        try{await game.ExecuteAsync(1910,[seconds,(uint)owner,(uint)(owner>>32),(uint)bridge,(uint)(bridge>>32)],"Twitch · pause normal mission gauge updates");}
        catch(Exception e){throw new EffectRejectedException("The gauge pause was not confirmed and will not be requested again. "+e.Message);}
    }
    public bool Confirm()
    {
        var s=game.MissionGaugePause;
        if(stopping||!game.IsConnected||!Owns(s)||!s.Active)return false;
        generation=s.Generation;confirmed=true;return true;
    }
    public EffectProgress Progress
    {
        get{var s=game.MissionGaugePause;return !confirmed||stopping||!game.IsConnected||!s.Available||Owns(s)&&s.Active?
            EffectProgress.Running:EffectProgress.Ended("The mission gauge pause ended or its mission changed.");}
    }
    public async Task ReleaseAsync()
    {
        stopping=true;if(bridge==0||!game.IsConnected)return;
        var s=game.MissionGaugePause;
        if(s.Available&&(s.BridgeInstance!=bridge||generation!=0&&s.State!=0&&s.Owner==owner&&s.Generation!=generation))
        {bridge=0;Detail=null;return;}
        try
        {
            await game.ExecuteAsync(1911,[(uint)owner,(uint)(owner>>32),(uint)bridge,(uint)(bridge>>32)],"Twitch · release mission gauge pause");
            s=game.MissionGaugePause;
            if(s.Available&&!Owns(s)){bridge=0;Detail=null;}else Detail="Waiting for this mission gauge pause to finish releasing.";
        }
        catch(Exception e){Detail="Waiting to release the mission gauge pause: "+e.Message;}
    }
    private static ulong NewOwner(){ulong value;do{value=BitConverter.ToUInt64(RandomNumberGenerator.GetBytes(8));}while(value==0);return value;}
}
