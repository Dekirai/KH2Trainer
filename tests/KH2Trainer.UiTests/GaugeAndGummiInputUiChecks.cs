using System.IO;
using KH2Trainer;
using KH2Trainer.Core;
internal static class GaugeAndGummiInputUiChecks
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
        var h=new Host();var f=FeatureCatalog.Load(stream).Where(x=>x.Category is "Mission gauge pause" or "Gummi abilities").ToDictionary(x=>x.Id,x=>new FeatureVm(x,h,new Dictionary<string,IReadOnlyList<FeatureChoice>>()));
        int checks=0;void Check(bool ok,string why){checks++;if(!ok)throw new InvalidDataException(why);}
        TrainerSnapshot Frame(bool scene=true){var s=new TrainerSnapshot{Connected=true,ProtocolVersion=BridgeProtocol.Version,Status=1,SceneReady=scene};Set(s,463,unchecked((uint)Environment.TickCount));for(int i=910;i<=922;i++)Set(s,i,0);for(int i=960;i<=981;i++)Set(s,i,0);Set(s,913,1);Set(s,917,12);Set(s,964,3);Set(s,969,12);return s;}
        Check(f.Count==22&&CategoryLayout.Build(f.Values.ToArray()).All(x=>x.Key!="more"),"New gauge and flight controls have named navigation");
        var s=Frame();var gauge=f["mission.gauge_pause"];gauge.Update(s);Check(gauge.IsAvailable,"Gauge starts on a fresh ready mission");gauge.Arguments[0].ValueText="0";gauge.ApplyCommand.Execute(null);Check(h.Calls[^1].Command==1910&&h.Calls[^1].Args.SequenceEqual(new[]{0d}),"Manual indefinite pause sends only duration");
        Set(s,912,1);Set(s,919,9);Set(s,922,2);f["mission.gauge_pause_remaining"].Update(s);Check(f["mission.gauge_pause_remaining"].LiveValue=="Until stopped","Manual zero duration is explained");
        s=s with{SceneReady=false};f["mission.gauge_resume"].Update(s);Check(f["mission.gauge_resume"].IsAvailable,"Manual gauge release remains available during loading");Set(s,915,4);f["mission.gauge_resume"].Update(s);Check(!f["mission.gauge_resume"].IsAvailable,"Manual control cannot stop a Twitch gauge pause");
        s=Frame(false);foreach(string id in new[]{"gummi.drain_hold","gummi.barrel_roll"}){f[id].Update(s);Check(f[id].IsAvailable,id+" works without field scene");f[id].ApplyCommand.Execute(null);Check(h.Calls[^1].Command==f[id].Definition.CommandId,id+" dispatches its native action");}
        Set(s,965,2);Set(s,966,10);Set(s,972,2);f["gummi.drain_hold_stop"].Update(s);Check(f["gummi.drain_hold_stop"].IsAvailable,"Manual Drain exposes release");Set(s,967,99);f["gummi.drain_hold_stop"].Update(s);Check(!f["gummi.drain_hold_stop"].IsAvailable,"Manual release cannot stop Twitch Drain");
        Set(s,973,42);Set(s,974,1);Set(s,978,1);Set(s,979,1);f["gummi.roll_cancel"].Update(s);Check(f["gummi.roll_cancel"].IsAvailable,"Pending manual roll can be cancelled");f["gummi.roll_cancel"].ApplyCommand.Execute(null);Check(h.Calls[^1].Command==1963&&h.Calls[^1].Args.SequenceEqual(new[]{0d,42d}),"Manual cancel binds the published serial");
        Set(s,975,21);f["gummi.roll_cancel"].Update(s);Check(!f["gummi.roll_cancel"].IsAvailable,"Twitch roll cannot be manually cancelled");
        var stale=Frame(false);Set(stale,463,unchecked((uint)Environment.TickCount-2000));foreach(string id in new[]{"gummi.drain_hold","gummi.barrel_roll","mission.gauge_resume"}){f[id].Update(stale);Check(!f[id].IsAvailable,id+" refuses stale publication");}
        return new{checks,featureCount=f.Count,liveGame=false};
    }
}
