using System.IO;
using KH2Trainer;
using KH2Trainer.Core;
internal static class RuntimeRulesUiChecks
{
    private sealed class Host:IFeatureHost
    {
        public bool Busy=>false;public bool ShowDescriptions=>true;public List<(int Command,double[] Args)> Calls{get;}=[];
        public bool IsFavorite(string id)=>false;public void ToggleFavorite(FeatureVm feature){}
        public Task Execute(int command,IReadOnlyList<double> args,string label){Calls.Add((command,args.ToArray()));return Task.CompletedTask;}
    }
    private static void Set(TrainerSnapshot s,int slot,double v){s.Values[slot]=v;s.Valid[slot/64]|=1UL<<(slot%64);s.Supported[slot/64]|=1UL<<(slot%64);}
    public static object Run()
    {
        using var stream=typeof(FeatureVm).Assembly.GetManifestResourceStream("KH2Trainer.Data.features.json")!;
        var host=new Host();var f=FeatureCatalog.Load(stream).Where(x=>x.CapabilitySlot is >=880 and <=896).ToDictionary(x=>x.Id,x=>new FeatureVm(x,host,new Dictionary<string,IReadOnlyList<FeatureChoice>>()));
        int checks=0;void Check(bool ok,string why){checks++;if(!ok)throw new InvalidDataException(why);}
        var s=new TrainerSnapshot{Connected=true,ProtocolVersion=BridgeProtocol.Version,Status=1,SceneReady=false};
        Set(s,463,unchecked((uint)Environment.TickCount));for(int i=880;i<=896;i++)Set(s,i,0);Set(s,895,99);Set(s,883,7);
        Check(f.Count==13&&f.Values.All(x=>!x.Definition.CanSaveInProfile),"One-shot rules never replay from profiles");
        foreach(var (id,bit,command) in new[]{("gummi.formation_step",1,1880),("gummi.auto_repair",2,1881),("mission.drive_factor",4,1882)})
        {
            var row=f[id];row.Update(s);Check(row.IsAvailable==(bit!=4),id+": flight and field readiness remain separate");
            s=s with{SceneReady=true};row.Update(s);Check(row.IsAvailable,id+": enables with proper state");row.ApplyCommand.Execute(null);
            Check(host.Calls[^1].Command==command&&host.Calls[^1].Args.Length==1,id+": only useful argument is exposed");
            Set(s,883,7^bit);row.Update(s);Check(!row.IsAvailable,id+": independent readiness bit");Set(s,883,7);
            Set(s,889,1);Set(s,890,1);Set(s,891,1);row.Update(s);Check(!row.IsAvailable,id+": prior pending rule disables dispatch");Set(s,889,0);Set(s,890,0);Set(s,891,0);
            s=s with{SceneReady=false};
        }
        Set(s,890,2);Set(s,889,1);Set(s,891,3);f["rules.outcome"].Update(s);Check(f["rules.outcome"].LiveValue=="Confirmed","Readable rule outcome");
        s.Valid[895/64]&=~(1UL<<(895%64));f["gummi.formation_step"].Update(s);Check(!f["gummi.formation_step"].IsAvailable,"Missing bridge identity prevents dispatch");
        Check(CategoryLayout.Place("Gummi flight rules").Section=="gummi"&&CategoryLayout.Place("Mission Drive rules").Section=="world","Rules appear in their appropriate pages");
        return new{checks,featureCount=f.Count,liveGame=false};
    }
}
