#define KH2DEV_PAYLOAD_TESTS
#define KH2_MAGIC_PLANNER_TESTS
#include "../../src/KH2Trainer.Bridge/TrainerBridge.cpp"
#include "MagicSetup.inl"
#include <cstdio>

namespace magic_setup {
namespace mp=magic_planner;
int checks=0,failures=0;
void Check(bool ok,const char* why) {
    ++checks;
    if(!ok && ++failures<20) printf("FAIL %s\n",why);
}
bool Valid(unsigned i) { return (storage.validValues[i/64]&(1ull<<(i%64)))!=0; }
uint64_t Value(unsigned i) { return static_cast<uint64_t>(storage.values[i]); }
bool Publish(uint64_t generation=42,int bad=-1) {
    ZeroMemory(storage.validValues,sizeof storage.validValues); storage.hostHeartbeat=GetTickCount();
    SnapshotValue(2,At<int>(Status+384)); SnapshotValue(3,At<int>(Status+388));
    SnapshotValue(12,scene.form); SnapshotValue(23,At<float>(Status+444));
    SnapshotValue(66,At<BYTE>(0x717008)); SnapshotValue(67,At<BYTE>(0x717009));
    SnapshotValue(457,scene.role); SnapshotValue(461,scene.characterId); SnapshotValue(462,scene.form);
    if(bad>=0) storage.values[bad]++;
    mp::Reading published{};
    mp::Snapshot(context,scene,generation,&published);
    const bool ready=Valid(662);
    if(Valid(663)!=ready || Valid(665)!=ready || (!ready && Valid(664))) Check(false,"partial sample");
    if((published.actor!=0)!=ready || (ready && (published.status!=context.status ||
       published.duration!=storage.values[663] || published.remaining!=storage.values[665])))
        Check(false,"optional Reading output differs from publication");
    return ready;
}
double Offer(uint64_t generation=42) { return Publish(generation) && Valid(664) ? storage.values[664] : 0; }
LONG Apply(double ticket,double family=0,double allow=0,uint64_t generation=42,int bad=-1) {
    TrainerResult r{99,L"missing"};
    double args[8]{ticket,family,allow};
    if(bad>=0) args[bad]=1;
    mp::Handle(context,scene,generation,args,r);
    return r.code;
}
void TestPacking() {
    Setup(); mp::Capabilities();
    for(unsigned i=662;i<=665;++i)
        Check((storage.supportedCapabilities[i/64]&(1ull<<(i%64)))!=0,"advertised capability");
    Check(scene.controllable && player_health::Common(context),"real player and gameplay state admission");
    for(unsigned world:{2u,10u}) {
        Setup(0,false,world);
        for(unsigned bits=0;bits<4096;++bits) {
            for(unsigned f=0;f<6;f++) Rank(f,(bits>>(2*f))&3);
            // All six family slots can vary independently. Cure alone has no action.
            const uint64_t expected=bits|(60ull<<18)|(100ull<<26);
            Check(Publish() && Value(662)==expected && !storage.values[663] && !storage.values[665] &&
                  Valid(664)==((bits&~(3u<<6))!=0),"all learned levels on ordinary and world-10 rows");
        }
    }
    Setup();
    for(unsigned n=0;n<256;n++) {
        At<unsigned>(Status+384)=n; At<unsigned>(Status+388)=255;
        Check(Publish() && ((Value(662)>>18)&65535)==(n|0xff00u),"full MP range");
    }
    At<unsigned>(Status+384)=0; At<unsigned>(Status+388)=0; Check(Publish(),"zero maximum is readable");
    Setup(); At<int>(Status+384)=0;
    for(float t:{0.f,0.5f,60.125f,15300.f}) {
        At<float>(Status+444)=t; At<float>(Status+448)=15300.f;
        Check(Publish() && ((Value(662)>>34)&1) && storage.values[663]==15300 && storage.values[665]==t,
              "separate remaining and total charge including zero remaining");
    }
    Setup(); At<WORD>(Script+4)=0x800;
    Check(Publish() && (Value(662)>>40)==1 && !Valid(664),"script lock blocks changes");
    Setup(); At<uintptr_t>(0x2A0FF68)=0;
    Check(Publish() && !(Value(662)>>40),"missing map has no script override");
    for(unsigned f=1;f<=6;f++) {
        Setup(f); Check(Publish() && ((Value(662)>>35)&15)==f && !Valid(664),"Drive / Anti read only");
    }
    for(unsigned f:{0u,10u}) {
        Setup(f,true);
        Check(Publish() && ((Value(662)>>35)&31)==(f|16) && !Valid(664),"Roxas read only");
    }
    Setup(); At<BYTE>(Status+431)=3; Check(Publish() && !Valid(664),"summon read only");
    Setup(); scene.controllable=false; scene.blockers=gameplay_state::Menu;
    Check(Publish() && !Valid(664),"menu read only");
    Setup(); Check(Publish(0) && !Valid(664),"no generation read only");
}
void TestSettings() {
    Setup();
    for(unsigned low=0;low<64;low++) {
        for(unsigned family=0;family<6;family++) for(unsigned allow=0;allow<=1;allow++) {
            const unsigned before=0xd35b8780u|low;
            At<unsigned>(mp::Rules)=before;
            const auto t=Offer();
            const auto bit=1u<<family;
            const auto expected=family==3 ? before : allow ? before&~bit : before|bit;
            Check(t && ((Value(662)>>12)&63)==low && Apply(t,family,allow)==(family==3?38:0) &&
                  At<unsigned>(mp::Rules)==expected && Apply(t,family,allow)==37,
                  "all six rules, Cure never changed, 31 other bits preserved, single use");
        }
    }
    Setup(); const auto buffer=&At<BYTE>(progression::SaveRva);
    static BYTE copy[progression::SaveSize];
    memcpy(copy,buffer,sizeof copy); copy[0x3744]|=1u<<4;
    const auto t=Offer();
    Check(t>0 && t==Offer() && t<=double(mp::TicketMask),"stable exactly represented ticket");
    Check(!Apply(t,4) && !memcmp(buffer,copy,sizeof copy) && At<int>(Status+384)==60,
          "only Magnet preference differs throughout save, unchanged MP");
    auto next=Offer(); At<int>(Status+384)=0;
    At<float>(Status+448)=1200; At<float>(Status+444)=600;
    Check(next==Offer() && !Apply(next,4,1) && At<float>(Status+444)==600 &&
          At<float>(Status+448)==1200 && At<int>(Status+384)==0,"normal MP changes do not reset charge or select a different spell");
    Setup(); Rank(2,0); Check(Apply(Offer(),2)==38 && !At<unsigned>(mp::Rules),"unlearned family");
    Setup(); for(unsigned i=0;i<6;i++) Rank(i,i==3?3:0);
    Check(!Offer(),"Cure alone has no editable rule");
    for(int i=3;i<8;i++) { Setup(); auto a=Offer(); Check(Apply(a,0,0,42,i) && Apply(a) && !At<unsigned>(mp::Rules),"reserved fields"); }
    for(double f:{-1.,1.5,6.,double(NAN)}) { Setup(); Check(Apply(Offer(),f) && !At<unsigned>(mp::Rules),"bad family"); }
    for(double v:{-1.,0.5,2.,double(NAN)}) { Setup(); Check(Apply(Offer(),0,v) && !At<unsigned>(mp::Rules),"bad option"); }
    Setup(); auto a=Offer(); Check(Apply(a+1) && Apply(a,0,0,43) && !At<unsigned>(mp::Rules),"wrong ticket or generation");
    Setup(); a=Offer(); mp::target.sampled-=1001; Check(Apply(a) && !At<unsigned>(mp::Rules),"expired ticket");
    Setup(); a=Offer(); At<BYTE>(0x717009)++; Check(Apply(a) && !At<unsigned>(mp::Rules),"room changed");
    Setup(); a=Offer(); Rank(1,2); Check(Apply(a) && !At<unsigned>(mp::Rules),"sibling spell level changed");
    Setup(); a=Offer(); At<unsigned>(mp::Rules)=1u<<5; Check(Apply(a) && At<unsigned>(mp::Rules)==32,"rule changed externally");
    Setup(); a=Offer(); At<WORD>(Script+4)=0x800; Check(Apply(a) && !At<unsigned>(mp::Rules),"magic now blocked");
    Setup(); a=Offer(); At<BYTE>(Status+431)=3; Check(Apply(a) && !At<unsigned>(mp::Rules),"summon started");
    Setup(); a=Offer(); At<uintptr_t>(0x2AE9FA8)=1; Check(Apply(a) && !At<unsigned>(mp::Rules),"transition started");
    Setup(); a=Offer(); At<BYTE>(0x9006B0)=1; Check(Apply(a) && !At<unsigned>(mp::Rules),"menu active");
    Setup(); a=Offer(); g_gameThread=0; Check(Apply(a) && !At<unsigned>(mp::Rules),"wrong thread");
    Setup(); a=Offer(); storage.hostHeartbeat=0; Check(Apply(a) && !At<unsigned>(mp::Rules),"expired host");
    Setup(); a=Offer(); actor_lifetime::bridgeInstance++; Check(Apply(a) && !At<unsigned>(mp::Rules),"bridge changed");
    Setup(); a=Offer(); mp::afterCapture=[]{Rank(0,0);}; Check(Apply(a) && !At<unsigned>(mp::Rules),"spell lost during validation");
    Setup(); a=Offer(); mp::beforeExchange=[]{At<unsigned>(mp::Rules)=0x80000000u;};
    Check(Apply(a)==37 && At<unsigned>(mp::Rules)==0x80000000u,"concurrent change preserved by compare and exchange");
    Setup(); a=Offer(); mp::afterExchange=[]{At<unsigned>(mp::Rules)=16;};
    Check(Apply(a)==39 && Apply(a)==37 && At<unsigned>(mp::Rules)==16,"no confirmation means no retry or rollback");
    Setup(); a=Offer(); DWORD old=0,ignored=0;
    auto word=&At<unsigned>(mp::Rules);
    if(VirtualProtect(word,4,PAGE_READONLY,&old)) {
        Check(Apply(a) && !*word && Publish() && !Valid(664),"read-only save cannot receive an action");
        Check(VirtualProtect(word,4,old,&ignored)!=0,"restore synthetic page");
    } else Check(false,"protect synthetic page");
}
void TestGuards() {
    for(auto pin:mp::Decisions) {
        Setup(); At<BYTE>(pin.rva)^=1; Check(!Publish(),"altered decision bytes");
    }
    Setup(); At<BYTE>(Items+100)^=1; Check(!Publish(),"changed item table");
    Setup(); At<BYTE>(Magic+100)^=1; Check(!Publish(),"changed spell table");
    Setup(); At<BYTE>(Commands+100)^=1; Check(!Publish(),"changed command table");
    Setup(); At<uintptr_t>(0x2A23C68)=1; Check(!Publish(),"invalid spell table pointer");
    Setup(); At<uintptr_t>(0x2A161E8)=0; Check(!Publish(),"command table absent");
    Setup(); At<uintptr_t>(0x2A25370)=0; Check(!Publish(),"item table absent");
    Setup(); At<uintptr_t>(mp::Selected)=0; Check(!Publish(),"missing active spell");
    Setup(); At<BYTE>(0x9ACE30+20)=0; Check(!Publish(),"active spell is no longer learned");
    Setup(); At<BYTE>(0x9ACE30+20)=4; Check(!Publish(),"stock level beyond retail");
    Setup(); At<uintptr_t>(mp::Selected)+=56; Check(!Publish(),"wrong world row");
    Setup(0,false,10); At<uintptr_t>(mp::Selected)-=56; Check(!Publish(),"world-10 row required");
    Setup(); At<uintptr_t>(mp::Selected+80*5)=1; Check(!Publish(),"last family stale pointer");
    Setup(); At<int>(Status+384)=-1; Check(!Publish(),"negative MP");
    Setup(); At<int>(Status+384)=101; Check(!Publish(),"MP above maximum");
    Setup(); At<int>(Status+388)=256; Check(!Publish(),"bad maximum");
    Setup(); At<float>(Status+448)=10; Check(!Publish(),"nonzero MP during charge");
    Setup(); At<float>(Status+444)=1; Check(!Publish(),"remaining exceeds duration");
    Setup(); At<float>(Status+444)=-1; Check(!Publish(),"negative timer");
    Setup(); At<float>(Status+448)=NAN; Check(!Publish(),"invalid duration");
    Setup(); At<int>(Status+384)=0; At<float>(Status+448)=15301; Check(!Publish(),"timer exceeds byte seconds");
    Setup(); At<uintptr_t>(Map+8)=0; Check(!Publish(),"script missing");
    Setup(); At<unsigned>(Status+608)=14; Check(!Publish(),"wrong status");
    Setup(); At<int>(Status)=0; Check(!Publish(),"dead");
    Setup(); At<BYTE>(0x9ACDD4)++; Check(!Publish(),"active form mismatch");
    Setup(); At<uint32_t>(Status+592)=Pack(Character+276); Check(!Publish(),"other save owner");
    Setup(); scene.known=false; Check(!Publish(),"unknown scene");
    Setup(); scene.role=player_role::Mickey; Check(!Publish(),"other actor");
    Setup(); for(int i:{2,3,12,23,66,67,457,461,462}) Check(!Publish(42,i),"inconsistent companion slot");
    Setup(); mp::afterCapture=[]{At<BYTE>(0x717009)++;}; Check(!Publish(),"room changed between captures");
    Setup(); mp::afterCapture=[]{At<int>(Status+384)--;}; Check(!Publish(),"MP changed between captures");
    Setup(); mp::afterCapture=[]{At<BYTE>(Commands+24)^=1;}; Check(!Publish(),"table changed between captures");
    Setup(); mp::afterCapture=[]{At<unsigned>(mp::Rules)^=64;}; Check(!Publish(),"upper bit changed between captures");
    Setup(); mp::afterCapture=[]{Rank(5,2);}; Check(!Publish(),"rank changed between captures");
}
}
int main() {
    g_base=reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr,0x2c00000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
    if(!g_base) return 2;
    magic_setup::TestPacking(); magic_setup::TestSettings(); magic_setup::TestGuards();
    VirtualFree(reinterpret_cast<void*>(g_base),0,MEM_RELEASE);
    printf("Magic planner: %d checks, %d failures. Synthetic memory only.\n",magic_setup::checks,magic_setup::failures);
    return magic_setup::failures?1:0;
}
