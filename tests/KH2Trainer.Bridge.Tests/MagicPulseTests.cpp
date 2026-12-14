#define KH2DEV_PAYLOAD_TESTS
#define KH2_MAGIC_PLANNER_TESTS
#define KH2_MAGIC_PULSE_TESTS
#include "../../src/KH2Trainer.Bridge/TrainerBridge.cpp"
#include "MagicSetup.inl"
#include <cstdio>

namespace {
namespace mp=magic_pulse;
using namespace magic_setup;
unsigned checks=0,failures=0,calls=0;
void Check(bool ok,const char* why) {
    ++checks;
    if(!ok && ++failures<16) printf("FAIL %s\n",why);
}
int& Current() { return At<int>(magic_setup::Status+384); }
int& Maximum() { return At<int>(magic_setup::Status+388); }
float& Remaining() { return At<float>(magic_setup::Status+444); }
float& Duration() { return At<float>(magic_setup::Status+448); }
unsigned __fastcall Change(uintptr_t actor,int delta,BYTE effects) {
    Check(actor==context.player && !effects && !Duration() && delta && Current()+delta>=1 &&
        Current()+delta<=Maximum(),"bounded ABI, avoids overdraw and recharge");
    ++calls;
    return unsigned(Current()+=delta);
}
void __fastcall Reduce(uintptr_t status,float delta) {
    Check(status==context.status && Duration()>0 && !Current() && delta<0 && Remaining()+delta>0 &&
          Remaining()+delta==Remaining()*0.5f,"timer ABI without refill");
    ++calls;
    Remaining()+=delta;
}
void Reset() {
    Setup(); command_challenge::lease={};
    memcpy(&At<BYTE>(mp::TimerRva),mp::TimerCode,sizeof mp::TimerCode);
    mp::testDelta=Change; mp::testTimer=Reduce;
    mp::token=0; calls=0;
}
double Offer(uint64_t generation=7) {
    storage.hostHeartbeat=GetTickCount();
    storage.validValues[mp::Slot/64]&=~(1ull<<(mp::Slot%64));
    magic_planner::Reading sample{};
    if(!magic_planner::Stable(context,scene,sample)) sample={};
    mp::Snapshot(context,scene,generation,sample);
    return storage.validValues[mp::Slot/64]&(1ull<<(mp::Slot%64)) ? storage.values[mp::Slot] : 0;
}
LONG Run(double token,double action,double spare=0,uint64_t generation=7) {
    double args[8]={token,action,0,0,0,0,0,spare};
    TrainerResult result{};
    mp::Handle(context,scene,generation,args,result);
    return result.code;
}
void TestBounds() {
    magic_planner::Reading sample{};
    for(unsigned max=0;max<=255;max++) for(unsigned value=0;value<=256;value++) {
        sample.mp=value; sample.maximum=max;
        Check(mp::Applicable(0,sample)==(value<max),"gift bounds");
        Check(mp::Applicable(1,sample)==(value>1 && value<=max),"half bounds");
        Check(!mp::Applicable(2,sample),"no idle timer");
    }
    Reset();
    for(int max:{1,2,3,7,30,31,100,255}) for(int value=0;value<=max;value++) for(int action:{0,1}) {
        Maximum()=max; Current()=value;
        const double t=Offer();
        const auto start=calls;
        bool applicable=action==0 ? value<max : value>=2;
        Check((Run(t,action)==0)==applicable,"signed delta admission");
        int expected=!applicable ? value : action==1 ? value/2 : value+30>max ? max : value+30;
        Check(calls==start+unsigned(applicable) && Current()==expected && Maximum()==max,"verified post-state");
        Check(Run(t,action)!=0 && calls==start+unsigned(applicable),"same token cannot repeat");
    }
    Reset();
    Current()=0;
    for(float total:{0.0f,1.0f,60.0f,3600.0f,15300.0f}) for(int i=0;i<=100;i++) {
        Duration()=total; Remaining()=total*i/100;
        float start=Remaining(); auto before=calls;
        bool applicable=total>0 && double(start)*10>=total;
        const double t=Offer();
        Check((Run(t,2)==0)==applicable && calls==before+unsigned(applicable),"threshold checked");
        Check(Remaining()==(applicable?start/2:start) && Duration()==total && Current()==0,"no hidden refill");
        Check(Run(t,2)!=0 && calls==before+unsigned(applicable),"one timer adjustment");
    }
    Duration()=3600; Remaining()=1901.25f;
    double t=Offer(); Remaining()=1800.125f;
    Check(Offer()==t && !Run(t,2) && Remaining()==900.0625f,"normal countdown keeps target but uses latest rest");
    t=Offer(); Remaining()=359;
    Check(Run(t,2)==40 && Remaining()==359,"too late at dispatch");
    Remaining()=1800; t=Offer(); Remaining()=1900;
    Check(Run(t,2)==40 && Remaining()==1900,"new timer cannot inherit");
}
void TestSafety() {
    for(unsigned i=0;i<27;++i) {
        Reset();
        const double t=Offer();
        Check(t>0,"baseline ticket");
        switch(i) {
        case 0: Current()=5; break;
        case 1: Maximum()=99; break;
        case 2: At<int>(magic_setup::Status)=0; break;
        case 3: At<unsigned>(Player+3552)=1; break;
        case 4: At<BYTE>(0x717009)++; break;
        case 5: actor_lifetime::bridgeInstance++; break;
        case 6: mp::target.sampled-=1001; break;
        case 7: storage.hostHeartbeat=0; break;
        case 8: g_playerEffects[1]=true; break;
        case 9: command_challenge::lease.mode=command_challenge::Magic; break;
        case 10: drive_features::trainerFormInFlight=true; break;
        case 11: At<BYTE>(Player+3416)=12; break;
        case 12: At<BYTE>(mp::TimerRva+76)^=1; break;
        case 13: At<BYTE>(mp::DeltaRva+10)^=1; break;
        case 14: At<BYTE>(0x3c0890+20)^=1; break;
        case 15: At<WORD>(Script+4)=0x800; break;
        case 16: At<unsigned>(magic_planner::Rules)=8; break;
        case 17: At<uintptr_t>(Player+1472)=0; break;
        case 18: At<BYTE>(0x9BA8D1)=1; break;
        case 19: At<int>(0x716884)=2; break;
        case 20: scene.controllable=false; break;
        case 21: scene.role=player_role::Roxas; break;
        case 22: g_disabled=1; break;
        case 23: At<BYTE>(Commands+45)^=1; break;
        case 24: Duration()=Remaining()=1800; Current()=0; break;
        case 25: Rank(2,2); break;
        case 26: At<unsigned>(Player+2488)|=4; break;
        }
        Check(Run(t,1)==40 && !calls,"changed state rejected");
    }
    Reset();
    for(double bad:{-1.,0.5,2.1,3.,double(NAN),double(INFINITY)}) {
        auto t=Offer();
        Check(Run(t,bad)==40 && Run(t,0)==40 && !calls,"malformed command consumes offer");
    }
    Check(Run(Offer(),0,1)==40 && Run(Offer(),1,0,8)==40 && !calls,"spare words and generation");
    auto t=Offer();
    Check(Run(t+1,0)==40 && !calls && !Run(t,0) && calls==1,"wrong key cannot consume correct offer");
    mp::testDelta=[](uintptr_t,int,BYTE)->unsigned{return 0;};
    t=Offer();
    Check(Run(t,0)==41 && Run(t,0)==40,"unconfirmed effect never reports success or retries");
    Reset();
    for(int i=0;i<6;i++) Rank(i,0);
    Check(!Run(Offer(),0) && Current()==90,"MP action independent of learned spells");
    Check(!Offer(0),"no unobserved lifetime");
}
}
int main() {
    g_base=reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr,0x2c00000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
    if(!g_base) return 2;
    TestBounds(); TestSafety();
    VirtualFree(reinterpret_cast<void*>(g_base),0,MEM_RELEASE);
    printf("Magic pulses: %u checks, %u failures. Synthetic memory only.\n",checks,failures);
    return failures?1:0;
}
