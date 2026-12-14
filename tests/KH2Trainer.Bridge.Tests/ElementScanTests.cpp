#define KH2DEV_PAYLOAD_TESTS
#define KH2_ELEMENT_SCAN_TESTS
#include "../../src/KH2Trainer.Bridge/TrainerBridge.cpp"
#include <cstdio>
#include <chrono>
namespace {
namespace scan=element_scan;
constexpr uintptr_t P=0x100000,E=0x110000,S=0x2A17290,T=S+632,Enemies=0x130000,Lock=combat::LockRva;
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
    g_disabled=0;g_gameThread=GetCurrentThreadId();
    context={g_base,g_base+P,g_base+S,true};
    scene={};scene.known=true;scene.blockers=0;scene.characterId=1;scene.form=0;scene.role=player_role::Sora;
    At<BYTE>(0x9BA8D0)=1;At<BYTE>(0x9BA8D1)=0;At<int>(0x716884)=1;At<uintptr_t>(0x716868)=g_base+0x90000;
    At<uintptr_t>(0x2A105D0)=At<uintptr_t>(0x2A171C8)=context.player;
    At<uint32_t>(P+2704)=Pack(E);
    At<uintptr_t>(P+1472)=context.status;At<unsigned>(P+1736)=0x1000080;
    At<uintptr_t>(E+1472)=g_base+T;At<unsigned>(E+1736)=0x12;
    At<uintptr_t>(P+3528)=g_base+Lock;At<uintptr_t>(Lock+56)=context.player;
    At<int>(Lock)=2;At<uint32_t>(Lock+4)=Pack(E);
    for(auto offset:{S,T}) {
        At<int>(offset)=50;At<int>(offset+4)=100;At<int>(offset+612)=1;
        At<uint32_t>(offset+616)=Pack(offset==S?P:E);
    }
    At<unsigned>(S+608)=1;
    At<WORD>(S+536)=120;At<WORD>(S+538)=100;At<WORD>(S+540)=140;
    At<uintptr_t>(0x2AE57C0)=g_base+Enemies;At<unsigned>(Enemies)=2;At<int>(Enemies+4)=2;
    At<WORD>(Enemies+8)=121;
    At<WORD>(Enemies+8+76)=300;
    At<uint32_t>(T+624)=Pack(Enemies+8);
    BYTE factors[]={100,0,44,100,100,100,100};
    memcpy(&At<BYTE>(T+424),factors,sizeof factors);
    scan::afterCapture=nullptr;
#include "ElementScanFixture.inl"
}
bool Sample() {
    ZeroMemory(storage.validValues,sizeof(storage.validValues));
    const auto target=DamageTuningSnapshot(context);
    scan::Snapshot(context,scene,target);
    return (storage.validValues[scan::Slot/64]&(1ull<<(scan::Slot%64)))!=0;
}
}
int main() {
    g_base=reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr,0x2c00000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
    if(!g_base)return 2;
    Setup();
    Check(scan::OriginalCode(),"verified code regions");
    Check(Sample() && storage.values[109]==(120ull|(100ull<<16)|(140ull<<32)) &&
        storage.values[281]==44 && storage.values[294]==121,"manual target with low-byte ENMP and separate ability words");
    At<WORD>(S+536)=At<WORD>(S+538)=At<WORD>(S+540)=65535;
    Check(Sample() && storage.values[109]==(1ull<<48)-1,"all 48 bits preserved");
    At<WORD>(S+536)=At<WORD>(S+538)=At<WORD>(S+540)=0;
    Check(Sample() && storage.values[109]==0,"valid zero word");
    for(unsigned i=0;i<7;++i) {
        Setup();At<BYTE>(T+424+i)=255;
        Check(Sample() && storage.values[279+i]==255,"live factors replace defaults");
        Setup();At<BYTE>(T+424+i)=0;
        Check(Sample() && storage.values[279+i]==0,"zero is data");
    }
    Setup();At<int>(T+612)=2;Check(Sample() && storage.values[296]==2,"shared STATUS");
    Setup();At<int>(Lock)=1;Check(!Sample(),"auto target");
    Setup();At<int>(T)=0;Check(!Sample(),"dead enemy");
    Setup();At<unsigned>(S+608)=14;scene.characterId=14;scene.role=player_role::Roxas;
    Check(Sample(),"Roxas");scene.role=player_role::Mickey;Check(!Sample(),"rescue role");
    Setup();scene.blockers=gameplay_state::Loading;Check(!Sample(),"loading");
    for(auto pin:scan::Decisions){Setup();At<BYTE>(pin.rva)^=1;Check(!Sample(),"modified decision");}
    Setup();scan::afterCapture=[]{At<uint32_t>(Lock+4)=0;};Check(!Sample(),"lost manual lock");
    Setup();scan::afterCapture=[]{At<uint32_t>(T+624)=Pack(Enemies+100);};Check(!Sample(),"target changed ENMP");
    Setup();scan::afterCapture=[]{At<BYTE>(T+426)++;};Check(!Sample(),"target ice changed");
    Setup();scan::afterCapture=[]{At<BYTE>(T+430)++;};Check(!Sample(),"general factor changed");
    Setup();scan::afterCapture=[]{At<WORD>(S+538)++;};Check(!Sample(),"own boost changed");
    Setup();scan::afterCapture=[]{At<int>(T+612)++;};Check(!Sample(),"changed status users");
    Setup();scan::afterCapture=[]{storage.values[294]++;};Check(!Sample(),"changed parameter");
    Setup();scan::afterCapture=[]{storage.values[279]++;};Check(!Sample(),"mixed publication");
    Setup();const auto target=DamageTuningSnapshot(context);
    auto start=std::chrono::steady_clock::now();
    for(unsigned i=0;i<1000;++i)scan::Snapshot(context,scene,target);
    printf("Additional cost per publication (synthetic): %.6f ms\n",std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()/1000);
    VirtualFree(reinterpret_cast<void*>(g_base),0,MEM_RELEASE);
    printf("%d checks, %d failures. Synthetic manual lock only.\n",checks,failures);
    return failures?1:0;
}
