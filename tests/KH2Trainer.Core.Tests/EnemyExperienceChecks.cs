using System.Text.Json;
using KH2Trainer.Core;

internal static class EnemyExperienceChecks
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
        Put(463,now); Put(456,1); Put(457,1); Put(458,0); Put(459,1);
        Put(40,7); Put(47,0); Put(81,620); Put(294,1);
        const ulong sample=302UL | (50UL<<16) | (150UL<<23) | (2UL<<33) | (1UL<<41) | (1UL<<42);
        EnemyExperience? Read(ulong data=sample)
        {
            Put(173,data);
            return EnemyExperience.FromSnapshot(s,now);
        }
        var x=Read()!;
        check(x.Name(true)=="Schattenlurch" && x.Name(false)=="Shadow" && x.BattleLevel==50 &&
              x.Ordinary==450 && x.WithBoost==900 && x.QualifyingBonus, "enemy EXP journal, Critical and bonus");
        check(x.Goal(true,true).Contains("Erfahrungs-Boost") && x.Goal(true,true).Contains("508 EXP") &&
              x.Goal(false,true).Contains("1–2") && x.Goal(true,false).Contains("Lv. 8"), "enemy EXP estimates and skill choice");
        check(x.Tip(true).Contains("900 EXP") && !Read(sample ^ (1UL<<42))!.Tip(false).Contains("900 EXP"),
            "enemy EXP only suggests a bonus at low HP");
        check(Read(sample | 65535)!.Name(false)=="Locked target","enemy EXP unknown and ambiguous names");
        foreach (int bit in new[]{43,44,45})
        {
            var blocked=Read(sample | (1UL<<bit))!;
            check(!blocked.HasAward && blocked.WithBoost==0 && blocked.Reason(true).Length>0 &&
                  blocked.Reason(false).Length>0 && blocked.Goal(false,true)=="", $"enemy EXP gate {bit}");
        }
        Put(81,9_999_998); Put(40,99);
        check(Read() is { Ordinary:1, WithBoost:1, QualifyingBonus:false } && Read()!.Goal(true,true).Contains("99"),
             "enemy EXP clamps totals at level cap");
        Put(81,9_999_999);
        check(!Read()!.HasAward && Read()!.Reason(false).Contains("limit"), "enemy EXP ceiling");
        Put(81,620); Put(40,7); Put(457,2);
        check(Read() is { HasAward:true, Player:null } && Read()!.Goal(true,false)=="","enemy EXP Roxas no Sora guess");
        Put(457,3); check(Read()==null, "enemy EXP excludes Mickey"); Put(457,1);
        Put(463,unchecked(now-1000)); check(Read()!=null,"enemy EXP clock wrap");
        Put(463,unchecked(now-1001)); check(Read()==null,"enemy EXP stale target"); Put(463,now);
        foreach (int slot in new[]{173,294,81})
        {
            Read();
            ulong bit=1UL<<(slot%64);
            s.Valid[slot/64]&=~bit;
            check(EnemyExperience.FromSnapshot(s,now)==null,$"enemy EXP missing {slot}");
            s.Valid[slot/64]|=bit;
            s.Supported[slot/64]&=~bit;
            check(EnemyExperience.FromSnapshot(s,now)==null,$"enemy EXP unsupported {slot}");
            s.Supported[slot/64]|=bit;
            double saved=s.Values[slot];
            foreach(double bad in new[]{-1d,0.5,double.NaN,double.PositiveInfinity})
            {
                Put(slot,bad);
                check(EnemyExperience.FromSnapshot(s,now)==null,$"enemy EXP invalid {slot} {bad}");
            }
            Put(slot,saved);
        }
        foreach (ulong invalid in new[]{1UL<<46,302UL,50UL<<16,(50UL^100UL)<<16,1UL<<23,2UL<<33})
            check(Read(sample ^ invalid)==null,$"enemy EXP bad word {invalid}");
        using var stream=typeof(EnemyExperience).Assembly.GetManifestResourceStream("KH2Trainer.Core.EnemyExperience.json")!;
        using var doc=JsonDocument.Parse(stream);
        var bases=doc.RootElement.GetProperty("BaseExp").EnumerateArray().Select(v=>v.GetInt32()).ToArray();
        check(bases.Length==99 && bases[48]<400 && bases.Skip(49).All(v=>v==400),"enemy EXP plateau at battle level 50");
        int cases=0;
        foreach(var row in doc.RootElement.GetProperty("Rates").EnumerateArray())
        {
            int id=row.GetInt32()>>16, rate=row.GetInt32()&65535;
            Put(294,id);
            bool ok=true;
            for (int level=1;level<=99;level++)
            for (int mode=0;mode<=1;mode++)
            {
                int value=(int)Math.Ceiling(bases[level-1]*rate/100m);
                if (mode==1 && value>0) value=Math.Max(1,(int)Math.Floor(value*0.75m));
                var xp=Read(302UL | ((ulong)(uint)level<<16) | ((ulong)(uint)rate<<23) | (3UL<<33) |
                    ((ulong)(uint)mode<<41) | (1UL<<42));
                ok &= xp!=null && xp.Ordinary==value && xp.WithBoost==3*value && xp.HasAward==(value>0);
                cases++;
            }
            check(ok,$"enemy EXP row {id} across 99 levels and both difficulties");
        }
        check(cases==45342,"enemy EXP all original combinations");
    }
}
