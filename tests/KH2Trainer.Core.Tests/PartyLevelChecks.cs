using KH2Trainer.Core;

internal static class PartyLevelChecks
{
    internal static void Run(Action<bool,string> check)
    {
        const uint tick=7000;
        var s=new TrainerSnapshot { Connected=true,Status=1,SceneReady=true,ProtocolVersion=BridgeProtocol.Version };
        void Put(int slot,double value)
        {
            s.Values[slot]=value;
            s.Valid[slot/64]|=1UL<<(slot%64);
            s.Supported[slot/64]|=1UL<<(slot%64);
        }
        void Frame(int total,int members=0x6321)
        {
            Put(463,tick);Put(456,1);Put(457,1);Put(458,0);Put(459,1);
            Put(66,8);Put(81,total);
            ulong lo=0,hi=0;
            for(int i=0;i<13;i++)
            {
                int n=1;
                while(n<99 && total>=PartyLevels.Total(i+1,n+1))n++;
                ulong rank=(ulong)(uint)n<<(7*(i%7));
                if(i<7)lo|=rank;else hi|=rank;
            }
            Put(363,lo);Put(364,hi);Put(365,members|(8<<18));
        }
        PartyGrowth? Read() => PartyGrowth.FromSnapshot(s,tick);
        check(PartyLevels.Total(1,99)==2875578 && PartyLevels.Total(2,99)==2868214 &&
              PartyLevels.Total(3,99)==2843153 && PartyLevels.Total(13,99)==2818098,"party levels: distinct final thresholds");
        check(PartyLevels.Name(8,true)=="Jack Sparrow" && PartyLevels.Name(10,false)=="Jack Skellington" &&
              PartyLevels.Name(4,true)=="Micky" && PartyLevels.Name(15,false)=="Ping","party levels: localized aliases and disambiguation");
        int scaled=0;
        for(int id=1;id<=15;id++) {
            bool gains=true,thresholds=true;
            for(int n=2;n<=99;n++)
            {
                int exp=PartyLevels.Total(id,n);
                int record=id==14?1:id==15?6:id;
                var gain=PartyLevels.Gain(id,n,false);
                var fixedGain=PartyLevels.Gain(id,n,true);
                if(id==1 && fixedGain.Ap!=gain.Ap)scaled++;
                gains &= gain==PartyLevels.Gain(record,n,false) && gain.Label(true).Length>0 &&
                    gain.Label(false).Length>0 && fixedGain==(record==1 ? gain with {Ap=3*gain.Ap/2} : gain);
                thresholds &= exp==PartyLevels.Total(record,n) && exp>PartyLevels.Total(id,n-1) &&
                    exp==PartyLevels.Total(Math.Min(record,4),n);
                if(record==1)thresholds &= exp==LevelRoutes.Steps[n-1].Total;
                int group=record==1 ? id : 1|(id<<4);
                foreach(int value in new[]{exp-1,exp})
                {
                    Frame(value,group);
                    if(id==14){Put(457,2);s.Values[364]+=1UL<<45;}
                    if(id==15)s.Values[364]+=1UL<<46;
                    var state=Read();
                    thresholds &= state!=null && state.Rank(id)==(value==exp?n:n-1) &&
                        (value==exp ? state.Remaining(id)==(n==99?0:PartyLevels.Total(id,n+1)-exp) : state.Remaining(id)==1);
                }
            }
            check(gains,$"party levels: 98 stat transitions for {id}");
            check(thresholds,$"party levels: 196 EXP boundaries for {id}");
        }
        check(scaled==33 && PartyLevels.Base(14,99,true).Ap==99 && PartyLevels.Base(1,99,false).Ap==66 &&
            PartyLevels.Base(4,99,true).Defense==104,"party levels: scaled AP and uncapped base stats");
        Frame(620);check(Read()!.Members().SequenceEqual([1,2,3,6]),"party levels: preset order");
        foreach(int slot in new[]{363,364,365,66,81})
        {
            Frame(620);
            ulong bit=1UL<<(slot%64);
            s.Valid[slot/64]&=~bit;
            check(Read()==null,$"party levels: partial slot {slot}");
            s.Valid[slot/64]|=bit;
            s.Supported[slot/64]&=~bit;
            check(Read()==null,$"party levels: unsupported slot {slot}");
            s.Supported[slot/64]|=bit;
            foreach(double bad in new[]{-1d,0.5,double.NaN,double.PositiveInfinity})
            {
                Put(slot,bad);check(Read()==null,$"party levels: invalid {slot} {bad}");
            }
        }
        Frame(99);Put(81,100);check(Read()==null,"party levels: withhold crossed level until confirmed");
        Frame(100);Put(81,99);check(Read()==null,"party levels: withhold future level");
        Frame(0);Put(463,tick-1001);check(Read()==null,"party levels: stale capture");
        Frame(0);Put(458,16);Put(459,0);check(Read()==null,"party levels: scene change");
        Frame(0);Put(364,s.Values[364]+(3UL<<43));check(Read()==null,"party levels: unknown path");
        Frame(0,0x3221);check(Read()==null,"party levels: duplicates");
        Frame(0,0x632);check(Read()==null,"party levels: missing leader");
        Frame(0);Put(365,s.Values[365]+(1UL<<16));check(Read() is {MapBlocked:true, CanEarn:false},"party levels: map gate");
        Frame(0);Put(365,s.Values[365]+(1UL<<17));check(Read() is {NoExperience:true, CanEarn:false},"party levels: ability gate");
        Frame(9_999_999);check(Read()!.Tip(true)==null,"party levels: no imaginary level 100");
    }
}
