using System.IO;
using KH2Trainer;
using KH2Trainer.Core;
internal static class ContactWindowUiChecks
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
        var h=new Host();var f=FeatureCatalog.Load(stream).Where(x=>x.Id.StartsWith("contact.")).ToDictionary(x=>x.Id,x=>new FeatureVm(x,h,new Dictionary<string,IReadOnlyList<FeatureChoice>>()));
        int checks=0;void Check(bool ok,string why){checks++;if(!ok)throw new InvalidDataException(why);}
        TrainerSnapshot Frame(){var s=new TrainerSnapshot{Connected=true,ProtocolVersion=BridgeProtocol.Version,Status=1,SceneReady=true};Set(s,463,unchecked((uint)Environment.TickCount));for(int i=820;i<=840;i++)Set(s,i,0);Set(s,830,17);Set(s,831,25);Set(s,832,1);Set(s,833,100);Set(s,840,63);return s;}
        Check(f.Count==14&&CategoryLayout.Build(f.Values.ToArray()).All(x=>x.Key!="more"),"All contact features have named navigation");
        var s=Frame();foreach(var id in new[]{"contact.group","contact.repeat","contact.single"})
        {
            var row=f[id];row.Update(s);Check(row.IsAvailable,id+" available on fresh eligible scene");row.ApplyCommand.Execute(null);
            Check(h.Calls[^1].Args.Length==4&&h.Calls[^1].Args[2]==0,id+" inserts internal reserved parameter without exposing it");
            int index=id=="contact.single"?0:1;row.Arguments[index].SelectedChoice=row.Arguments[index].Choices.Last();row.Update(s);row.ApplyCommand.Execute(null);
            Check(h.Calls[^1].Args[1]==1,id+" uses recipient names with correct wire values");
            Set(s,840,7);row.Update(s);Check(!row.IsAvailable,id+" honors selected recipient readiness");Set(s,840,63);
        }
        Set(s,824,1);Set(s,825,2);Set(s,838,12);Set(s,827,15);f["contact.stop"].Update(s);Check(f["contact.stop"].IsAvailable,"Manual session exposes stop");
        Set(s,828,123);f["contact.stop"].Update(s);Check(!f["contact.stop"].IsAvailable,"Manual stop cannot end a Twitch contact session");
        f["contact.state"].Update(s);f["contact.mode"].Update(s);Check(f["contact.state"].LiveValue=="Active"&&f["contact.mode"].LiveValue=="Repeat interval","Contact readouts use readable names");
        var stale=Frame();Set(stale,463,unchecked((uint)Environment.TickCount-2000));f["contact.group"].Update(stale);Check(!f["contact.group"].IsAvailable,"Stale publication cannot start contact session");
        return new{checks,featureCount=f.Count,liveGame=false};
    }
}
