using KH2Trainer.Core;

internal static class AccessoryApChecks
{
    internal static void Run(Action<bool,string> check)
    {
        const uint now=500;
        var s=new TrainerSnapshot { Connected=true, Status=1, SceneReady=true, ProtocolVersion=BridgeProtocol.Version };
        void Put(int slot, double value)
        {
            s.Values[slot]=value;
            s.Valid[slot/64]|=1UL<<(slot%64);
            s.Supported[slot/64]|=1UL<<(slot%64);
        }
        void Equip(int code,int used=0)
        {
            int ap=code==0?0:AccessoryAp.Catalog[code-1].Ap;
            Put(646,(1UL<<48)|(uint)code);
            Put(647,10UL|((ulong)(10+ap)<<16)|((ulong)used<<32));
        }
        AccessoryAp? Read()=>AccessoryAp.FromSnapshot(s,now);
        Put(463,now);Put(456,1);Put(457,1);Put(458,0);Put(459,1);
        for(int i=641;i<=647;++i)Put(i,0);
        check(Read() is {Slots:0} none && none.Best()==null,"accessory AP: no unlocked slots");
        bool valid=true;
        int upgrades=0;
        for(int code=0;code<=33;++code)
        {
            Equip(code);
            for(int i=0;i<33;++i)
            {
                Put(641+i/7,1UL<<(7*(i%7)));
                var snapshot=Read()!;
                var proposal=snapshot.Best();
                int gain=AccessoryAp.Catalog[i].Ap-snapshot.Equipped(1).Ap;
                if(gain>0)++upgrades;
                valid&=snapshot.Stock(i)==1 && (gain>0?proposal?.Gain==gain && proposal.Next==AccessoryAp.Catalog[i]:proposal==null);
                Put(641+i/7,0);
            }
        }
        check(valid && upgrades==487,"accessory AP: all 1122 old/new pairs, empty slots and ties");
        Equip(1);
        Put(641,99);Put(642,128);
        check(Read()!.Best()==null && Read()!.Choices(1).Single().ReturnFull,"accessory AP: no room to put the old item back");
        Put(641,98); check(Read()!.Best() is { Gain:29, Stock:1 },"accessory AP: return fits");
        Equip(9,40);
        check(Read()!.Choices(1).Single() is { FreeAfter:-29,Fits:false },"accessory AP: used AP blocks downgrade");
        Put(641,0);Put(642,0);
        check(!Read()!.Choices(1).Any(),"accessory AP: gear alone is not stock");
        Equip(33);Put(645,1);
        var text=Read()!.Best()!.Tip(true);
        check(text.Contains("Glücks-Ring") && text.Contains("Glücks-Boost") && text.Contains("Esprit") && text.Contains("MAG +3"),
            "accessory AP: changing both equipment abilities");
        Put(646,2UL<<48|33);Put(647,10UL|10UL<<16);
        check(Read()!.Best() is { Slot:2 },"accessory AP: prefer empty slot on tie");
        Put(457,2);check(Read() is { Roxas:true },"accessory AP: Roxas");
        Put(457,3);check(Read()==null,"accessory AP: rescue excluded");Put(457,1);
        Put(463,unchecked(now-1001));check(Read()==null,"accessory AP: stale");Put(463,now);
        for(int i=641;i<=647;++i)
        {
            double saved=s.Values[i];
            s.Valid[i/64]&=~(1UL<<(i%64));check(Read()==null,$"accessory AP: missing {i}");Put(i,saved);
            s.Supported[i/64]&=~(1UL<<(i%64));check(Read()==null,$"accessory AP: unsupported {i}");Put(i,saved);
            foreach(double bad in new[]{double.NaN,double.NegativeInfinity,0.5,-1,1UL<<52})
            {
                Put(i,bad);check(Read()==null,$"accessory AP: invalid {i} {bad}");
            }
            Put(i,saved);
        }
        Put(641,100);check(Read()==null,"accessory AP: stock cap");Put(641,0);
        Put(646,1UL<<48|34);check(Read()==null,"accessory AP: invalid code");
        Put(646,1UL<<48|64);check(Read()==null,"accessory AP: hidden gear");
        Put(646,1UL<<48|9);check(Read()==null,"accessory AP: total differs");
        Put(646,9UL<<48);check(Read()==null,"accessory AP: invalid slot count");
    }
}
