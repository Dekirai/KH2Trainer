using KH2Trainer.Core;

internal static class ElementScanChecks
{
    internal static void Run(Action<bool,string> check)
    {
        const uint now = 40;
        var s = new TrainerSnapshot { Connected=true, Status=1, SceneReady=true, ProtocolVersion=BridgeProtocol.Version };
        void Put(int slot, double value)
        {
            s.Values[slot]=value;
            s.Valid[slot/64]|=1UL<<(slot%64);
            s.Supported[slot/64]|=1UL<<(slot%64);
        }
        ElementScan? Read() => ElementScan.FromSnapshot(s,now);
        Put(463,now); Put(456,1); Put(457,1); Put(458,0); Put(459,1);
        Put(294,121); Put(296,1); Put(109,120UL | (100UL<<16) | (65535UL<<32));
        int[] values = [100,0,44,100,100,100,100];
        for (int i=0;i<7;++i) Put(i+279,values[i]);
        var x = Read()!;
        check(x.TopMask==57 && x.ZeroMask==2 && x.BasisPoints(2)==4400 && x.Highest==10000 &&
            x.Parameter==121 && x.Users==1 && x.PlayerFactor(0)==null && x.PlayerFactor(1)==120 &&
            x.PlayerFactor(2)==100 && x.PlayerFactor(3)==65535 && x.PlayerFactor(4)==null,
            "element scan distinguishes target factors and player boosts");
        check(x.Tip(true)=="Höchster Zielfaktor · Physisch, Blitz, Dunkel, Licht 100 % · 0 % Feuer" &&
              x.Tip(false)=="Highest target factor · Physical, Thunder, Dark, Light 100% · 0% Fire",
              "element scan exact tie and zero lists in both languages");
        Put(285,0);
        check(Read() is { TopMask:0, ZeroMask:63, Highest:0 } empty &&
            empty.Tip(true)=="Standardtreffer · Alle sechs Zielfaktoren 0 %", "element scan general zero");
        bool precision = true;
        for (int i=0; i<=255; ++i)
        for (int j=0; j<=255; ++j)
        {
            Put(281,i); Put(285,j);
            var scan = Read()!;
            precision &= scan.BasisPoints(2)==i*j && ((scan.ZeroMask&4)!=0)==(i*j==0) &&
                ((scan.TopMask&4)!=0)==(i>=100 && j!=0);
        }
        check(precision && Read()!.Tip(true).EndsWith("Eis 650,25 % · 0 % Feuer") &&
            ElementScan.Percent(1,false)=="0.01%" && ElementScan.Percent(1,true)=="0,01 %",
            "element scan all 65,536 pairs retain exact hundredths");
        Put(109,(1UL<<48)-1); Put(457,2); Put(296,2);
        check(Read() is { Users:2 } r && r.PlayerFactor(1)==65535 && r.PlayerFactor(2)==65535 &&
            r.PlayerFactor(3)==65535, "element scan shared STATUS and exact 48-bit maximum for Roxas");
        foreach (int slot in new[]{109,279,280,281,282,283,284,285,294,296})
        {
            double saved=s.Values[slot];
            s.Valid[slot/64]&=~(1UL<<(slot%64)); check(Read()==null,$"element scan missing slot {slot}"); Put(slot,saved);
            s.Supported[slot/64]&=~(1UL<<(slot%64)); check(Read()==null,$"element scan unsupported slot {slot}"); Put(slot,saved);
            double tooBig=slot switch { 109=>1UL<<48,294=>65536,296=>1UL<<31,_=>256 };
            foreach (double bad in new[]{ -1, 0.5, double.NaN, double.PositiveInfinity, tooBig })
            {
                Put(slot,bad); check(Read()==null,$"element scan rejects invalid slot {slot} {bad}");
            }
            Put(slot,saved);
        }
        Put(296,0); check(Read()==null,"element scan no active user"); Put(296,1);
        Put(457,(int)PlayerRole.Mickey); check(Read()==null,"element scan rescue role invalid"); Put(457,1);
        Put(458,(int)GameplayBlockers.Transition); check(Read()==null,"element scan clears in transition"); Put(458,0);
        Put(463,unchecked(now-1001)); check(Read()==null,"element scan stale publication");
    }
}
