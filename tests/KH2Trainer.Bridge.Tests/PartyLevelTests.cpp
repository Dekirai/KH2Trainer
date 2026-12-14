#define KH2DEV_PAYLOAD_TESTS
#define KH2_PARTY_LEVEL_TESTS
#include "../../src/KH2Trainer.Bridge/TrainerBridge.cpp"
#include <cstdio>
namespace {
#include "PartyLevelFixture.inl"
namespace pl=party_levels;
constexpr uintptr_t P=0x100000,S=0x110000,Objects=0x120000,Levels=0x140000,Map=0x160000,
     Party=0x9ACDE4,Char=0x9ABDA0;
SharedState storage{};
TrainerContext context{};
gameplay_state::State scene{};
int checks=0,failures=0;
void Check(bool ok,const char* why){++checks;if(!ok){++failures;printf("FAIL %s\n",why);}}
uint32_t Pack(uintptr_t rva) {
    auto p=g_base+rva;unsigned slot=unsigned((p>>25)&63);
    At<uintptr_t>(0x2b0d720+8*slot)=p&~uintptr_t(0x1ffffff);
    return 0x80000000u|(slot<<25)|uint32_t(p&0x1ffffff);
}
void Setup() {
    ZeroMemory(&storage,sizeof(storage)); g_shared=&storage;
    context={g_base,g_base+P,g_base+S,true};
    scene={};scene.known=true;scene.blockers=0;scene.characterId=1;scene.form=0;scene.role=player_role::Sora;
    At<uintptr_t>(0x2A105D0)=context.player;At<uintptr_t>(P+1472)=context.status;
    At<uint32_t>(S+616)=Pack(P);At<unsigned>(S+608)=1;At<unsigned>(S+476)=0;
    At<uint64_t>(0x9A98B0)=0x0000003A4A32484BULL;
    At<unsigned>(0x9ACF90)=620;At<unsigned>(0x9ABD48)=1;At<BYTE>(0x717008)=8;
    At<BYTE>(0x717009)=1;At<uintptr_t>(0x2AE9FA8)=0;
    At<uintptr_t>(0x2AE58A8)=g_base+Levels;
    memcpy(&At<BYTE>(Levels),pl::OriginalTable,sizeof pl::OriginalTable);
    At<uintptr_t>(0x2A25030)=g_base+Objects;At<int>(Objects+4)=15;
    for(unsigned i=0;i<15;++i) {
        At<unsigned>(Objects+8+96*i)=100+i;At<WORD>(Objects+8+96*i+76)=WORD(i+1);
        At<WORD>(0x2A25300+2*i)=WORD(100+i);
        if(i<13)At<BYTE>(Char+276*i+15)=7;
    }
    At<WORD>(0x2A25306)=114;
    At<BYTE>(Char+14)=1;
    At<unsigned>(Party+32)=0x83020100;
    At<uintptr_t>(0x2A0FF68)=g_base+Map;At<uintptr_t>(Map+8)=g_base+Map+128;At<WORD>(Map+132)=0;
    unsigned offset=0;
    for(auto pin:pl::Decisions) {
        memcpy(reinterpret_cast<void*>(g_base+pin.rva),LevelCode+offset,pin.length);
        offset+=pin.length;
    }
    pl::afterCapture=nullptr;
}
bool Sample(int changed=-1) {
    ZeroMemory(storage.validValues,sizeof(storage.validValues));
    unsigned world=At<BYTE>(0x717008);
    SnapshotValue(81,At<unsigned>(0x9ACF90));
    SnapshotValue(66,world);SnapshotValue(67,At<BYTE>(0x717009));
    if(world<19)for(unsigned i=0;i<4;i++)SnapshotValue(62+i,At<BYTE>(Party+4*world+i));
    if(changed>=0)storage.values[changed]++;
    pl::Snapshot(context,scene);
    auto valid=[](int slot){return (storage.validValues[slot/64]&(1ull<<(slot%64)))!=0;};
    if(valid(363)!=valid(364) || valid(363)!=valid(365)){++failures;puts("FAIL partial publication");}
    return valid(363);
}
uint64_t Word(int slot){return static_cast<uint64_t>(storage.values[slot]);}
}
int main() {
    g_base=reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr,0x2c00000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
    if(!g_base)return 2;
    Setup();Check(Sample() && Word(365)==0x20f321 && (Word(364)>>42)==18,"saved party with Ping, high flags ignored");
    for(unsigned id=0;id<13;id++) {
        for(unsigned n=1;n<=99;n++){
            At<BYTE>(Char+276*id+15)=BYTE(n);
            Check(Sample() && ((Word(363+id/7)>>(7*(id%7)))&127)==n,"all 1287 rank fields");
            auto addr=Levels+68+1588*id+16*(n-1)+4;
            At<BYTE>(addr)^=1;Check(!Sample(),"changed stat row");At<BYTE>(addr)^=1;
        }
        At<BYTE>(Char+276*id+15)=100;Check(!Sample(),"invalid level");At<BYTE>(Char+276*id+15)=7;
    }
    Setup();At<WORD>(0x2A25306)=105;Check(Sample() && (Word(365)&65535)==0x6321 && !(Word(364)>>46),"Mulan");
    At<BYTE>(0x717008)=2;At<unsigned>(Party+8)=0x12121200;At<WORD>(0x2A25300)=113;
    At<unsigned>(S+608)=14;scene.characterId=14;scene.role=player_role::Roxas;
    Check(Sample() && (Word(365)&65535)==14 && (Word(364)&(1ull<<45)),"Roxas, three empty slots");
    At<unsigned>(0x9ABD48)=3;At<unsigned>(S+476)=0x100000;At<WORD>(Map+132)=0x400;
    Check(Sample() && (Word(365)&0x30000)==0x30000 && (Word(364)&(1ull<<42)),"Critical and both EXP restrictions");
    Setup();At<unsigned>(Party+32)=0x03020101;Check(!Sample(),"missing lead or duplicate");
    Setup();At<BYTE>(Party+33)=31;Check(!Sample(),"corrupt selector");
    Setup();At<WORD>(0x2A25302)=566;Check(!Sample(),"unresolved costume");
    Setup();At<WORD>(0x2A25306)=103;Check(!Sample(),"wrong special guest");
    Setup();At<unsigned>(0x9ABD48)=4;Check(!Sample(),"unknown difficulty");
    Setup();At<BYTE>(Char+14)=3;Check(!Sample(),"unknown path");
    Setup();At<uintptr_t>(0x2AE58A8)=1;Check(!Sample(),"unreadable table");
    Setup();At<uintptr_t>(0x2A0FF68)=1;Check(!Sample(),"unreadable event data");
    Setup();At<unsigned>(0x9ACF90)=10000000;Check(!Sample(),"EXP out of range");
    Setup();At<BYTE>(0x717008)=15;Check(!Sample(),"cursor world");
    Setup();scene.characterId=14;Check(!Sample(),"inconsistent player identity");
    Setup();scene.blockers=gameplay_state::Transition;Check(!Sample(),"transition");
    Setup();for(int i:{62,63,64,65,66,67,81})Check(!Sample(i),"mismatched publication");
    for(auto pin:pl::Decisions){Setup();At<BYTE>(pin.rva)^=1;Check(!Sample(),"modified original code");}
    Setup();pl::afterCapture=[]{At<BYTE>(Char+15)++;};Check(!Sample(),"level changed");
    Setup();pl::afterCapture=[]{At<unsigned>(0x9ACF90)++;};Check(!Sample(),"EXP advanced");
    Setup();pl::afterCapture=[]{At<BYTE>(0x717009)++;};Check(!Sample(),"changed room");
    Setup();pl::afterCapture=[]{At<WORD>(0x2A25306)=105;};Check(!Sample(),"guest changed");
    Setup();pl::afterCapture=[]{At<BYTE>(Party+33)^=0x80;};Check(!Sample(),"party high bit changed");
    Setup();pl::afterCapture=[]{At<BYTE>(Levels+20500)^=1;};Check(!Sample(),"table changed during read");
    VirtualFree(reinterpret_cast<void*>(g_base),0,MEM_RELEASE);
    printf("Party levels: %d checks, %d failures. Synthetic memory only.\n",checks,failures);
    return failures?1:0;
}
