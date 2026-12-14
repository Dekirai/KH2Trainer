using System.IO;
using KH2Trainer;
using KH2Trainer.Core;
internal static class GummiMechanicsUiChecks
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
        var h=new Host();var f=FeatureCatalog.Load(stream).Where(x=>x.Category=="Gummi mechanics").ToDictionary(x=>x.Id,x=>new FeatureVm(x,h,new Dictionary<string,IReadOnlyList<FeatureChoice>>()));
        int checks=0;void Check(bool ok,string why){checks++;if(!ok)throw new InvalidDataException(why);}
        var s=new TrainerSnapshot{Connected=true,ProtocolVersion=BridgeProtocol.Version,Status=1,SceneReady=false};
        Set(s,463,unchecked((uint)Environment.TickCount));for(int i=850;i<=865;i++)Set(s,i,0);Set(s,864,99);Set(s,853,7);
        Check(f.Count==12&&CategoryLayout.Build(f.Values.ToArray()).Single().Key=="gummi"&&f.Values.All(x=>!x.Definition.RequiresScene),"Gummi mechanics use native flight readiness instead of a loaded field scene");
        foreach(var (id,bit,command,count) in new[]{("gummi.medal_boost",1,1850,1),("gummi.medal_penalty",2,1851,0),("gummi.drain_release",4,1852,0)})
        {
            var row=f[id];row.Update(s);Check(row.IsAvailable,id+" enables on matching readiness");row.ApplyCommand.Execute(null);
            Check(h.Calls[^1].Command==command&&h.Calls[^1].Args.Length==count,id+" exposes only useful manual arguments");
            Set(s,853,7^bit);row.Update(s);Check(!row.IsAvailable,id+" checks independent readiness");Set(s,853,7);
            Set(s,858,1);Set(s,859,1);Set(s,860,1);row.Update(s);Check(!row.IsAvailable,id+" waits for prior pending native action");Set(s,858,0);Set(s,859,0);Set(s,860,0);
        }
        Set(s,854,4);f["gummi.drain_phase"].Update(s);Check(f["gummi.drain_phase"].LiveValue=="Absorbing","Drain state uses readable phase name");
        s.Valid[864/64]&=~(1UL<<(864%64));f["gummi.medal_boost"].Update(s);Check(!f["gummi.medal_boost"].IsAvailable,"Missing bridge receipt prevents dispatch");
        return new{checks,featureCount=f.Count,liveGame=false};
    }
}
