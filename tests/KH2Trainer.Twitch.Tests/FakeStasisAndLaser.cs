using KH2Trainer.Core;
internal sealed partial class FakeGame
{
    private TargetStasisSnapshot stasis;
    private readonly LaserBarrageSnapshot[] lasers=new LaserBarrageSnapshot[2];
    public bool StasisAvailable {get;set;}=true;
    public bool StasisReady {get;set;}=true;
    public bool LaserAvailable {get;set;}=true;
    public bool LaserReady {get;set;}=true;
    public int LaserPhase {get;set;}=4;
    public bool Round31NoApply {get;set;}
    public bool Round31Pending {get;set;}
    public bool Round31ReleasePending {get;set;}
    public TargetStasisSnapshot TargetStasis=>IsConnected&&StasisAvailable?stasis with{Available=true,BridgeInstance=ExpansionBridge,Ready=StasisReady}:TargetStasisSnapshot.Unavailable;
    public LaserBarrageSnapshot LaserBarrage(LaserBarrageKind kind)=>IsConnected&&LaserAvailable?lasers[(int)kind-1] with{Available=true,Kind=kind,BridgeInstance=ExpansionBridge,Ready=LaserReady,Phase=LaserPhase}:LaserBarrageSnapshot.Unavailable;
    public void SetStasis(ulong owner=0,ulong generation=12,int state=2)=>stasis=new(true,state,false,state==2?10:0,owner,ExpansionBridge,generation,state==2?2u:0u,0,2079);
    public void SetLaser(LaserBarrageKind kind,ulong owner=0,ulong generation=12,int state=2)=>lasers[(int)kind-1]=new(true,kind,state,false,state==2?15:0,owner,ExpansionBridge,generation,0,kind==LaserBarrageKind.Pace?200:10,4);
    public void EndStasis()=>stasis=default;
    public void EndLaser(LaserBarrageKind kind)=>lasers[(int)kind-1]=default;
    private void DispatchStasisAndLaser(int command,double[] args)
    {
        bool isStasis=command is 1940 or 1941,stop=command is 1941 or 1983 or 1994;
        LaserBarrageKind kind=command is 1982 or 1983?LaserBarrageKind.Pace:LaserBarrageKind.Damage;
        int offset=stop?0:isStasis?1:2;
        if(args.Length!=offset+4)throw new ArgumentException("Invalid stasis/laser ownership wire.");
        ulong owner=Token(args[offset],args[offset+1]),bridge=Token(args[offset+2],args[offset+3]);
        if(owner==0||bridge!=ExpansionBridge)throw new InvalidOperationException("Wrong stasis/laser owner.");
        if(stop)
        {
            if(isStasis&&stasis.State!=0&&stasis.Owner==owner){if(Round31ReleasePending)stasis=stasis with{State=3,RemainingSeconds=0};else EndStasis();}
            if(!isStasis&&lasers[(int)kind-1].State!=0&&lasers[(int)kind-1].Owner==owner){if(Round31ReleasePending)lasers[(int)kind-1]=lasers[(int)kind-1] with{State=3,RemainingSeconds=0};else EndLaser(kind);}return;
        }
        if(isStasis)
        {
            if(!SceneReady||!Gameplay.IsControllable||!StasisAvailable||!StasisReady||stasis.State!=0||args[0] is <1 or >30)throw new InvalidOperationException("Stasis unavailable.");
            if(!Round31NoApply)SetStasis(owner,state:Round31Pending?1:2);
        }
        else
        {
            if(!SceneReady||!LaserAvailable||!LaserReady||LaserPhase!=4||lasers[(int)kind-1].State!=0||args[1] is <1 or >120||
                (kind==LaserBarrageKind.Pace?args[0] is <101 or >400:args[0] is <0 or >100 or 25))throw new InvalidOperationException("Laser controller unavailable.");
            if(!Round31NoApply){SetLaser(kind,owner,state:Round31Pending?1:2);lasers[(int)kind-1]=lasers[(int)kind-1] with{Value=args[0]};}
        }
    }
}
