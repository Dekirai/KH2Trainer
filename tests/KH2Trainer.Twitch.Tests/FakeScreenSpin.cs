using KH2Trainer.Core;

internal sealed partial class FakeGame
{
    public ulong SpinOwner { get; set; }
    public int SpinSource { get; set; }
    public double SpinRemaining { get; set; }
    public uint SpinDrawCount { get; set; }
    public bool SpinReady { get; set; } = true;
    public bool SpinSnapshotAvailable { get; set; } = true;
    public bool SpinAutoDraw { get; set; } = true;
    public bool SpinAcceptWithoutApplying { get; set; }
    public bool SpinReleasePending { get; set; }
    public bool SpinLoseNextAck { get; set; }
    public bool SpinQueueWithoutAck { get; set; }
    public Action? AfterSpinRead { get; set; }
    public ScreenSpinSnapshot ScreenSpin
    {
        get
        {
            var value = IsConnected && SpinSnapshotAvailable && ExpansionBridge != 0 &&
                new[] { 652,653,654,655,656,658,659,660,661 }.All(Supports)
                ? new ScreenSpinSnapshot(true,SpinSource!=0,SpinRemaining,SpinOwner,SpinSource,ExpansionBridge,SpinReady,SpinDrawCount)
                : ScreenSpinSnapshot.Unavailable;
            AfterSpinRead?.Invoke();return value;
        }
    }
    public void EndNativeSpin() { SpinOwner=0;SpinSource=0;SpinRemaining=0; }
    public void SetManualSpin() { SpinOwner=0;SpinSource=1;SpinRemaining=10;SpinDrawCount=1; }
    private void DispatchSpin(int command,double[] args)
    {
        bool stop=command==1651;int start=stop?0:2;
        if(args.Length!=(stop?4:6))throw new ArgumentException("Wrong screen spin wire argument count.");
        ulong owner=Token(args[start],args[start+1]),bridge=Token(args[start+2],args[start+3]);
        if(owner==0||bridge!=ExpansionBridge)throw new InvalidOperationException("Wrong screen spin identity.");
        if(stop)
        {
            if(SpinOwner==owner&&SpinSource==2&&!SpinReleasePending)EndNativeSpin();
            return;
        }
        if(!SceneReady||!Gameplay.IsControllable||!SpinReady||SpinSource!=0||Math.Abs(args[0])<1||Math.Abs(args[0])>90||args[1]<1||args[1]>30)
            throw new InvalidOperationException("Screen spin is unavailable.");
        if(!SpinAcceptWithoutApplying){SpinOwner=owner;SpinSource=2;SpinRemaining=args[1];SpinDrawCount=SpinAutoDraw?1u:0u;}
    }
}
