using KH2Trainer.Core;
internal sealed partial class FakeGame
{
    private ContactWindowSnapshot contactWindow;
    public bool ContactAvailable {get;set;}=true;
    public uint ContactReady {get;set;}=63;
    public bool ContactAcceptWithoutApplying {get;set;}
    public bool ContactReleasePending {get;set;}
    public ContactWindowSnapshot ContactWindow => IsConnected&&ContactAvailable ? contactWindow with{Available=true,BridgeInstance=ExpansionBridge,ReadyMask=ContactReady} : ContactWindowSnapshot.Unavailable;
    public void SetContactOwner(ulong owner=0,ulong generation=11)=>contactWindow=new(true,1,ContactWindowMode.GroupWindow,ContactReceiver.Player,10,owner,ExpansionBridge,3,100,generation,ContactReady);
    public void EndContact()=>contactWindow=default;
    private void DispatchContactWindow(int command,double[] args)
    {
        bool stop=command==1823;if(args.Length!=(stop?4:8))throw new ArgumentException("Invalid contact wire length.");
        int i=stop?0:4;ulong owner=Token(args[i],args[i+1]),bridge=Token(args[i+2],args[i+3]);
        if(owner==0||bridge!=ExpansionBridge)throw new InvalidOperationException("Invalid contact owner.");
        if(stop)
        {
            if(contactWindow.State!=0&&contactWindow.Owner==owner)
            {if(ContactReleasePending)contactWindow=contactWindow with{State=2};else EndContact();}return;
        }
        var mode=(ContactWindowMode)(command-1819);var receiver=(ContactReceiver)(int)args[1];
        if(!SceneReady||!Gameplay.IsControllable||!ContactWindow.Available||ContactWindow.State!=0||!ContactWindow.Ready(mode,receiver)||args[2]!=0||args[3]<1||args[3]>30)
            throw new InvalidOperationException("Contact admission unavailable.");
        if(!ContactAcceptWithoutApplying)contactWindow=new(true,1,mode,receiver,args[3],owner,bridge,mode==ContactWindowMode.GroupWindow?args[0]:1,mode==ContactWindowMode.RepeatInterval?args[0]:100,11,ContactReady);
    }
}
