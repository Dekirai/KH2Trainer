using System.Security.Cryptography;
using KH2Trainer.Core;
namespace KH2Trainer.Twitch;

internal sealed class GummiDrainEffectLease(IGameControl game)
{
    private readonly ulong owner=NewOwner();
    private ulong bridge;
    private bool stopping,confirmed;
    public bool PendingCleanup=>bridge!=0;
    public string? Detail{get;private set;}
    private bool Owns(GummiDrainSnapshot s)=>s.Available&&s.State!=0&&s.Owner==owner&&s.BridgeInstance==bridge;
    public static Readiness StartReadiness(IGameControl game)
    {
        var s=game.GummiDrain;
        return game.IsConnected&&s.Available&&s.State==0&&(s.ReadyMask&1)!=0?Readiness.Ready:
            Readiness.Wait("Waiting for an installed, idle Drain ability with its input released.");
    }
    public Readiness Readiness
    {
        get{var s=game.GummiDrain;return !stopping&&Owns(s)&&s.Absorbing?Readiness.Ready:
            Readiness.Wait("Waiting for this reward's native Drain absorption.");}
    }
    public async Task AcquireAsync(int seconds)
    {
        if(bridge!=0||stopping||seconds is <1 or >30)throw new EffectRejectedException("Invalid Drain hold duration.");
        var s=game.GummiDrain;
        if(!game.IsConnected||!s.Available||s.State!=0||(s.ReadyMask&1)==0)throw new EffectDeferredException("Waiting for Drain hold readiness.");
        bridge=s.BridgeInstance;
        try{await game.ExecuteAsync(1960,[seconds,(uint)owner,(uint)(owner>>32),(uint)bridge,(uint)(bridge>>32)],"Twitch · hold installed Drain ability");}
        catch(Exception e){throw new EffectRejectedException("Drain was not confirmed and will not be requested again. "+e.Message);}
    }
    public bool Confirm()
    {
        var s=game.GummiDrain;
        if(stopping||!game.IsConnected||!Owns(s)||!s.Absorbing)return false;
        confirmed=true;return true;
    }
    public EffectProgress Progress
    {
        get{var s=game.GummiDrain;return !confirmed||stopping||!game.IsConnected||!s.Available||Owns(s)&&s.Absorbing?
            EffectProgress.Running:EffectProgress.Ended("Drain absorption ended or the ship changed.");}
    }
    public async Task ReleaseAsync()
    {
        stopping=true;if(bridge==0||!game.IsConnected)return;
        var s=game.GummiDrain;
        if(s.Available&&s.BridgeInstance!=bridge){bridge=0;Detail=null;return;}
        try
        {
            await game.ExecuteAsync(1961,[(uint)owner,(uint)(owner>>32),(uint)bridge,(uint)(bridge>>32)],"Twitch · release this Drain hold");
            s=game.GummiDrain;
            if(s.Available&&!Owns(s)){bridge=0;Detail=null;}else Detail="Waiting for this Drain hold to finish releasing.";
        }
        catch(Exception e){Detail="Waiting to release this Drain hold: "+e.Message;}
    }
    private static ulong NewOwner(){ulong value;do{value=BitConverter.ToUInt64(RandomNumberGenerator.GetBytes(8));}while(value==0);return value;}
}
