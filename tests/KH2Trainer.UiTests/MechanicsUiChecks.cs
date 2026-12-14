using System.IO;
using KH2Trainer;
using KH2Trainer.Core;

internal static class MechanicsUiChecks
{
    private sealed class Host : IFeatureHost
    {
        public bool Busy => false;
        public bool ShowDescriptions => true;
        public List<(int Command,double[] Args)> Calls { get; } = [];
        public bool IsFavorite(string id) => false;
        public void ToggleFavorite(FeatureVm feature) { }
        public Task Execute(int command,IReadOnlyList<double> args,string label) { Calls.Add((command,args.ToArray())); return Task.CompletedTask; }
    }
    private static void Set(TrainerSnapshot s,int slot,double value)
    { s.Values[slot]=value;s.Valid[slot/64]|=1UL<<(slot%64);s.Supported[slot/64]|=1UL<<(slot%64); }
    public static object Run()
    {
        using var stream=typeof(FeatureVm).Assembly.GetManifestResourceStream("KH2Trainer.Data.features.json")!;
        var catalog=FeatureCatalog.Load(stream);var host=new Host();int checks=0;
        void Check(bool ok,string why){checks++;if(!ok)throw new InvalidDataException(why);}
        var f=catalog.Where(x=>x.CapabilitySlot is >=720 and <=819).ToDictionary(x=>x.Id,x=>new FeatureVm(x,host,new Dictionary<string,IReadOnlyList<FeatureChoice>>()));
        TrainerSnapshot Frame()
        {
            var s=new TrainerSnapshot{Connected=true,ProtocolVersion=BridgeProtocol.Version,Status=1,SceneReady=true};
            Set(s,463,unchecked((uint)Environment.TickCount));for(int i=720;i<=819;++i)Set(s,i,0);
            Set(s,747,17);Set(s,748,25);Set(s,749,7);Set(s,759,17);Set(s,760,25);Set(s,790,17);Set(s,791,25);
            Set(s,785,1);Set(s,786,1);Set(s,795,1);Set(s,796,1);Set(s,797,1);Set(s,755,1);Set(s,751,3);
            return s;
        }
        var placements=CategoryLayout.Build(f.Values.ToArray());
        Check(f.Count==53&&placements.All(s=>s.Key!="more"),"All mechanics entries must be reachable in named sections.");
        Check(f.Values.All(x=>x.Arguments.All(a=>!a.Name.Contains("nonce",StringComparison.OrdinalIgnoreCase)&&!a.Name.Contains("owner",StringComparison.OrdinalIgnoreCase))),"Ownership internals must not be user inputs.");
        foreach(var (stem,index) in new[]{("brush",0),("dice",1),("card",2)})
        {
            var start=f["attack."+stem+".start"];var stop=f["attack."+stem+".stop"];var s=Frame();int b=726+index*7;
            start.Update(s);stop.Update(s);Check(start.IsAvailable&&!stop.IsAvailable,stem+" idle availability");
            int n=host.Calls.Count;start.ApplyCommand.Execute(null);
            Check(host.Calls.Count==n+1&&host.Calls[^1].Command==1720+index*2&&host.Calls[^1].Args.Length==4,stem+" manual request has four named inputs");
            Set(s,b,1);Set(s,b+3,10);Set(s,b+6,100);start.Update(s);stop.Update(s);
            Check(!start.IsAvailable&&stop.IsAvailable,stem+" manual lease exposes only reset");
            Set(s,b+1,77);stop.Update(s);Check(!stop.IsAvailable&&stop.Availability.Contains("Twitch"),stem+" cannot stop Twitch ownership manually");
            var stale=Frame();Set(stale,463,unchecked((uint)Environment.TickCount-2000));start.Update(stale);Check(!start.IsAvailable,stem+" stale ownership prevents acquire");
        }
        var movement=f["combat.mechanics_movement"];var contact=f["combat.mechanics_contact"];var combined=f["combat.mechanics_combined"];var end=f["combat.mechanics_stop"];
        var combat=Frame();movement.Update(combat);contact.Update(combat);combined.Update(combat);end.Update(combat);
        Check(movement.IsAvailable&&contact.IsAvailable&&combined.IsAvailable&&!end.IsAvailable,"Fresh idle combat permits the three actions.");
        contact.ApplyCommand.Execute(null);Check(host.Calls[^1].Command==1781&&host.Calls[^1].Args.SequenceEqual([20d]),"Manual contact action sends only duration.");
        Set(combat,784,3);Set(combat,787,15);end.Update(combat);movement.Update(combat);Check(end.IsAvailable&&!movement.IsAvailable,"Active manual combat exposes stop.");
        Set(combat,788,88);end.Update(combat);Check(!end.IsAvailable,"Manual stop cannot end a Twitch combat lease.");
        var gift=f["gift.drop"];var g=Frame();gift.Update(g);Check(gift.IsAvailable,"Carried gift and fresh readiness enable drop.");
        gift.ApplyCommand.Execute(null);Check(host.Calls[^1].Command==1750&&host.Calls[^1].Args.SequenceEqual([1d]),"Manual gift request sends only count.");
        Set(g,751,0);gift.Update(g);Check(!gift.IsAvailable,"Empty carried gift count disables drop.");
        Set(g,751,3);g.Valid[759/64]&=~(1UL<<(759%64));gift.Update(g);Check(!gift.IsAvailable,"Gift action requires current result identity.");
        var name=f["combat.mechanics_action_name"];var names=Frame();Set(names,807,0x5F666572);Set(names,808,0x776F6C62);Set(names,809,0);name.Update(names);
        Check(name.LiveValue=="ref_blow","Registered contact action is shown as text rather than packed numbers.");
        return new{checks,featureCount=f.Count,liveGame=false};
    }
}
