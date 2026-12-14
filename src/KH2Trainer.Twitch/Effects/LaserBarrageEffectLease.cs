using System.Security.Cryptography;
using KH2Trainer.Core;
namespace KH2Trainer.Twitch;

internal sealed class LaserBarrageEffectLease(IGameControl game, LaserBarrageKind kind)
{
    private readonly ulong owner=NewOwner();
    private ulong bridge,generation;
    private bool stopping,confirmed;
    public bool PendingCleanup=>bridge!=0;
    public string? Detail{get;private set;}
    private bool Owns(LaserBarrageSnapshot s)=>s.Available&&s.State!=0&&s.Owner==owner&&s.BridgeInstance==bridge&&(generation==0||s.Generation==generation);
    public static Readiness StartReadiness(IGameControl game, LaserBarrageKind kind)
    {
        var s=game.LaserBarrage(kind);
        return game.IsConnected&&s.Available&&s.State==0&&s.Ready&&s.Phase==4?Readiness.Ready:
            Readiness.Wait("Waiting for the active final laser barrage and an unused laser control.");
    }
    public Readiness Readiness
    {
        get{var s=game.LaserBarrage(kind);return !stopping&&Owns(s)&&s.Active?Readiness.Ready:
            Readiness.Wait("Waiting for this reward's laser control.");}
    }
    public async Task AcquireAsync(int seconds, int value)
    {
        if(bridge!=0||stopping||kind is not (LaserBarrageKind.Pace or LaserBarrageKind.Damage)||seconds is <1 or >120 || (kind==LaserBarrageKind.Pace ? value is <101 or >400 : value is <0 or >100 or 25))throw new EffectRejectedException("Invalid laser-control request.");
        var s=game.LaserBarrage(kind);
        if(!game.IsConnected||!s.Available||s.State!=0||!s.Ready||s.Phase!=4)throw new EffectDeferredException("Waiting for laser control readiness.");
        bridge=s.BridgeInstance;
        try{await game.ExecuteAsync(kind==LaserBarrageKind.Pace?1982:1993,[value,seconds,(uint)owner,(uint)(owner>>32),(uint)bridge,(uint)(bridge>>32)],"Twitch · adjust the existing laser barrage");}
        catch(Exception e){throw new EffectRejectedException("The laser control was not confirmed and will not be requested again. "+e.Message);}
    }
    public bool Confirm()
    {
        var s=game.LaserBarrage(kind);
        if(stopping||!game.IsConnected||!Owns(s)||!s.Active)return false;
        generation=s.Generation;confirmed=true;return true;
    }
    public EffectProgress Progress
    {
        get{var s=game.LaserBarrage(kind);return !confirmed||stopping||!game.IsConnected||!s.Available||Owns(s)&&s.Active?
            EffectProgress.Running:EffectProgress.Ended("The laser control ended or its controller changed.");}
    }
    public async Task ReleaseAsync()
    {
        stopping=true;if(bridge==0||!game.IsConnected)return;
        var s=game.LaserBarrage(kind);
        if(s.Available&&(s.BridgeInstance!=bridge||generation!=0&&s.State!=0&&s.Owner==owner&&s.Generation!=generation))
        {bridge=0;Detail=null;return;}
        try
        {
            await game.ExecuteAsync(kind==LaserBarrageKind.Pace?1983:1994,[(uint)owner,(uint)(owner>>32),(uint)bridge,(uint)(bridge>>32)],"Twitch · release laser control");
            s=game.LaserBarrage(kind);
            if(s.Available&&!Owns(s)){bridge=0;Detail=null;}else Detail="Waiting for this laser control to finish releasing.";
        }
        catch(Exception e){Detail="Waiting to release the laser control: "+e.Message;}
    }
    private static ulong NewOwner(){ulong value;do{value=BitConverter.ToUInt64(RandomNumberGenerator.GetBytes(8));}while(value==0);return value;}
}
