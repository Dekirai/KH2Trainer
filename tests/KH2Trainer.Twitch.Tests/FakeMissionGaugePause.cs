using KH2Trainer.Core;
internal sealed partial class FakeGame
{
    private MissionGaugePauseSnapshot gaugePause;
    public bool GaugePauseAvailable{get;set;}=true;
    public bool GaugePauseReady{get;set;}=true;
    public bool GaugePauseAcceptWithoutApplying{get;set;}
    public bool GaugePauseReleasePending{get;set;}
    public MissionGaugePauseSnapshot MissionGaugePause=>IsConnected&&GaugePauseAvailable?
        gaugePause with{Available=true,BridgeInstance=ExpansionBridge,Ready=GaugePauseReady}:MissionGaugePauseSnapshot.Unavailable;
    public void SetGaugePauseOwner(ulong owner=0,ulong generation=12)=>gaugePause=new(true,1,true,20,owner,ExpansionBridge,generation,0,2);
    public void EndGaugePause()=>gaugePause=default;
    private void DispatchMissionGaugePause(int command,double[] args)
    {
        bool stop=command==1911;if(args.Length!=(stop?4:5))throw new ArgumentException("Invalid mission gauge pause wire.");
        int offset=stop?0:1;ulong owner=Token(args[offset],args[offset+1]),bridge=Token(args[offset+2],args[offset+3]);
        if(owner==0||bridge!=ExpansionBridge)throw new InvalidOperationException("Wrong mission gauge owner.");
        if(stop)
        {
            if(gaugePause.State!=0&&gaugePause.Owner==owner)
            {if(GaugePauseReleasePending)gaugePause=gaugePause with{State=2,RemainingSeconds=0};else EndGaugePause();}return;
        }
        if(!SceneReady||!Gameplay.IsControllable||!MissionGaugePause.Available||gaugePause.State!=0||!GaugePauseReady||args[0]<1||args[0]>120)
            throw new InvalidOperationException("Mission gauges unavailable.");
        if(!GaugePauseAcceptWithoutApplying)gaugePause=new(true,1,false,args[0],owner,bridge,12,0,2);
    }
}
