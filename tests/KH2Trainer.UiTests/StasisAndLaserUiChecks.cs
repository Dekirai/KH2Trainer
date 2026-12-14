using System.IO;
using KH2Trainer;
using KH2Trainer.Core;
internal static class StasisAndLaserUiChecks
{
    private sealed class Host:IFeatureHost
    {
        public bool Busy=>false;public bool ShowDescriptions=>true;public List<(int Command,double[] Args)> Calls{get;}=[];
        public bool IsFavorite(string id)=>false;public void ToggleFavorite(FeatureVm feature){}
        public Task Execute(int command,IReadOnlyList<double> args,string label){Calls.Add((command,args.ToArray()));return Task.CompletedTask;}
    }
    private static void Set(TrainerSnapshot s,int slot,double value){s.Values[slot]=value;s.Valid[slot/64]|=1UL<<(slot%64);s.Supported[slot/64]|=1UL<<(slot%64);}
    public static object Run()
    {
        using var stream=typeof(FeatureVm).Assembly.GetManifestResourceStream("KH2Trainer.Data.features.json")!;
        var host=new Host();var f=FeatureCatalog.Load(stream).Where(x=>x.Category is "Target stasis" or "Laser barrage").ToDictionary(x=>x.Id,x=>new FeatureVm(x,host,new Dictionary<string,IReadOnlyList<FeatureChoice>>()));
        int checks=0;void Check(bool ok,string why){checks++;if(!ok)throw new InvalidDataException(why);}
        TrainerSnapshot Frame(bool scene=true){var s=new TrainerSnapshot{Connected=true,ProtocolVersion=BridgeProtocol.Version,Status=1,SceneReady=scene};Set(s,463,unchecked((uint)Environment.TickCount));for(int i=940;i<=953;i++)Set(s,i,0);for(int i=982;i<=1006;i++)Set(s,i,0);Set(s,943,1);Set(s,947,12);Set(s,985,1);Set(s,996,1);Set(s,1004,12);Set(s,1006,4);return s;}
        Check(f.Count==20&&CategoryLayout.Build(f.Values.ToArray()).All(x=>x.Key=="combat"),"Stasis and laser controls have named combat tabs");
        var s=Frame();foreach(var(id,command,args) in new[]{("target.stasis_start",1940,new[]{10d}),("laser.pace_start",1982,new[]{200d,15d}),("laser.damage_start",1993,new[]{10d,15d})})
        {f[id].Update(s);Check(f[id].IsAvailable,id+" fresh ready admission");f[id].ApplyCommand.Execute(null);Check(host.Calls[^1].Command==command&&host.Calls[^1].Args.SequenceEqual(args),id+" exact manual argument wire");}
        Set(s,942,1);Set(s,949,42);Set(s,953,2079);f["target.stasis_state"].Update(s);Check(f["target.stasis_state"].LiveValue=="Preparing","Stasis preparation is not displayed as active");
        s=s with{SceneReady=false};f["target.stasis_stop"].Update(s);Check(f["target.stasis_stop"].IsAvailable,"Manual stasis releases during loading");Set(s,945,88);f["target.stasis_stop"].Update(s);Check(!f["target.stasis_stop"].IsAvailable,"Manual controls cannot cancel a Twitch stasis");
        foreach(var(prefix,b) in new[]{("pace",984),("damage",995)})
        {
            s=Frame(false);Set(s,b,2);Set(s,b+5,42);Set(s,b+8,prefix=="pace"?200:10);
            f["laser."+prefix+"_remaining"].Update(s);Check(f["laser."+prefix+"_remaining"].LiveValue=="Until stopped","Manual indefinite laser duration explained "+prefix);
            f["laser."+prefix+"_stop"].Update(s);Check(f["laser."+prefix+"_stop"].IsAvailable,"Manual laser release during loading "+prefix);
            Set(s,b+3,88);f["laser."+prefix+"_stop"].Update(s);Check(!f["laser."+prefix+"_stop"].IsAvailable,"Manual release cannot cancel Twitch laser "+prefix);
            s=Frame();Set(s,1006,3);f["laser."+prefix+"_start"].Update(s);Check(!f["laser."+prefix+"_start"].IsAvailable,"Laser requires primary phase "+prefix);
            s=Frame();f["laser."+prefix+"_value"].Update(s);Check(f["laser."+prefix+"_value"].LiveValue=="Original","Idle laser shows original settings "+prefix);
        }
        s=Frame();Set(s,463,unchecked((uint)Environment.TickCount-2000));foreach(var vm in f.Values){vm.Update(s);Check(vm.IsReadOnly?vm.LiveValue=="—":!vm.IsAvailable,"Stale state disables/clears "+vm.Id);}
        return new{checks,featureCount=f.Count,liveGame=false};
    }
}
