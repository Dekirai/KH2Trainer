using KH2Trainer.Core;
internal sealed partial class FakeGame
{
    private GummiDrainSnapshot gummiDrain;
    public bool GummiDrainAvailable{get;set;}=true;
    public int GummiInputReady{get;set;}=3;
    public bool DrainAcceptWithoutApplying{get;set;}
    public bool DrainPreparing{get;set;}
    public bool DrainReleasePending{get;set;}
    public GummiDrainSnapshot GummiDrain=>IsConnected&&GummiDrainAvailable?
        gummiDrain with{Available=true,BridgeInstance=ExpansionBridge,ReadyMask=GummiInputReady}:GummiDrainSnapshot.Unavailable;
    public void SetDrainOwner(ulong owner=0,int state=2)=>gummiDrain=new(true,state,0,state==2?10:0,owner,ExpansionBridge,0,state==2?3u:0);
    public void EndGummiDrain()=>gummiDrain=default;
    private void DispatchGummiInput(int command,double[] args)
    {
        if(command is 1960 or 1961)
        {
            bool stop=command==1961;if(args.Length!=(stop?4:5))throw new ArgumentException("Invalid Drain wire.");
            int offset=stop?0:1;ulong owner=Token(args[offset],args[offset+1]),bridge=Token(args[offset+2],args[offset+3]);
            if(owner==0||bridge!=ExpansionBridge)throw new InvalidOperationException("Wrong Drain owner.");
            if(stop)
            {
                if(gummiDrain.State!=0&&gummiDrain.Owner==owner)
                {if(DrainReleasePending)gummiDrain=gummiDrain with{State=3,RemainingSeconds=0};else EndGummiDrain();}return;
            }
            if(!GummiDrain.Available||gummiDrain.State!=0||(GummiInputReady&1)==0||args[0]<1||args[0]>30)
                throw new InvalidOperationException("Drain unavailable.");
            if(!DrainAcceptWithoutApplying)gummiDrain=new(true,DrainPreparing?1:2,0,DrainPreparing?0:args[0],owner,bridge,0,DrainPreparing?0u:3u);return;
        }
        var before=NativeState(NativeRequestKind.GummiRoll);
        if(command==1963)
        {
            if(args.Length!=2)throw new ArgumentException("Invalid roll cancel.");
            if(!NativeCancelPending&&before.Outcome==1&&before.Nonce==args[0]&&(before.Serial==args[1]||args[0]!=0&&args[1]==0))FinishNative(NativeRequestKind.GummiRoll,3);
            return;
        }
        if(command!=1962||args.Length!=1||args[0]<=0||args[0]>uint.MaxValue||args[0]!=Math.Truncate(args[0]))throw new ArgumentException("Invalid roll request.");
        if(before.Outcome==1||(GummiInputReady&2)==0)throw new InvalidOperationException("Roll unavailable.");
        uint serial=unchecked(before.Serial+1);if(serial==0)serial=1;
        if(!NativeAcceptWithoutApplying)SetNativeResult(NativeRequestKind.GummiRoll,serial,NativeAutoComplete?2:1,(uint)args[0],1);
    }
}
