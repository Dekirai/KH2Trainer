#define KH2DEV_PAYLOAD_TESTS
#define KH2_WORLD_LEVEL_TESTS
#include "../../src/KH2Trainer.Bridge/TrainerBridge.cpp"
#include <cstdio>
namespace {
namespace wl=world_level;
SharedState link{};
TrainerContext context{};
gameplay_state::State scene{};
constexpr uintptr_t btlv=0x100000,lvpm=0x110000;
int checks=0,errors=0;
void Check(bool ok,const char* why){++checks;if(!ok){++errors;std::printf("FAIL %s\n",why);}}
void Set(unsigned world,unsigned room,unsigned active,unsigned fixed){
    At<BYTE>(0x717008)=BYTE(world);
    At<BYTE>(0x717009)=BYTE(room);
    At<uint32_t>(wl::Active)=active;
    At<uint32_t>(wl::Override)=fixed;
    At<uintptr_t>(wl::Source)=fixed?0:g_base+wl::Cache;
    At<BYTE>(wl::Cache+world)=BYTE(active);
    At<uintptr_t>(wl::ActiveRow)=g_base+lvpm+12u*(active-1u);
}
void Setup(){
    context={g_base,g_base+0x200000,g_base+0x210000,true};
    scene={};scene.known=true;scene.blockers=0;scene.role=player_role::Sora;
    At<uint64_t>(0x9a98b0)=0x0000003A4A32484BULL;
    At<BYTE>(0x9ba8d0)=1;At<BYTE>(0x9ba8d1)=0;At<uintptr_t>(0x9ba928)=0;At<uintptr_t>(0x2ae9fa8)=0;
    At<int>(0x716884)=1;At<uintptr_t>(0x716868)=g_base+0x130000;At<uintptr_t>(0x2a105d0)=context.player;
    At<uintptr_t>(wl::Modifiers)=g_base+btlv;
    At<uintptr_t>(wl::Levels)=g_base+lvpm;
    At<uint32_t>(wl::Flags)=1;
    Set(4,9,7,0);
    link.hostHeartbeat=GetTickCount();wl::afterCapture=nullptr;
    #include "WorldLevelFixture.inl"
}
void Observe(){ZeroMemory(link.validValues,sizeof(link.validValues));wl::Snapshot(context,scene);}
bool Valid(){return (link.validValues[1015/64]&(1ULL<<(1015%64)))!=0;}
void Reject(const char* label){Observe();Check(!Valid(),label);Setup();}
void Expect(unsigned world,unsigned room,unsigned active,bool fixed,unsigned bits,const char* label){
    Observe();
    auto expected=bits|(uint64_t(active)<<21)|(uint64_t(fixed)<<28)|(uint64_t(world)<<29)|(uint64_t(room)<<34);
    Check(Valid()&&link.values[1015]==double(expected),label);
}
}
int main(){
    g_base=reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr,0x2c00000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
    if(!g_base)return 2;
    g_shared=&link;g_gameThread=GetCurrentThreadId();Setup();wl::Capabilities();
    for(unsigned i=0;i<1024;++i)
        Check(bool(link.supportedCapabilities[i/64]&(1ULL<<(i%64)))==(i==1015),"exact capability set");
    Expect(4,9,7,false,1,"ordinary world");
    for(unsigned bit=0;bit<32;++bit){
        At<uint32_t>(wl::Flags)=1u<<bit;
        Expect(4,9,7,false,bit==9||bit>20?0:1u<<bit,"only BTLV bits");
    }
    At<uint32_t>(wl::Flags)=UINT32_MAX;
    for(unsigned active=1;active<=99;++active) {
        Set(18,63,active,active);
        Expect(18,63,active,true,0x1ffdff,"all exact levels, including fixed levels");
        Set(18,63,active,0);
        Expect(18,63,active,false,0x1ffdff,"regular cache follows current row");
    }
    Setup();Set(2,7,1,0);At<BYTE>(wl::Cache+2)=0;
    Expect(2,7,1,false,1,"empty world level falls back to one");
    scene.role=player_role::Roxas;Expect(2,7,1,false,1,"Roxas can browse");
    Set(15,0,1,0);Reject("world map");
    Set(3,0,1,0);Reject("non-combat scene");
    At<BYTE>(0x717009)=64;Reject("invalid room");
    At<BYTE>(0x717008)=19;Reject("invalid world");
    At<uint32_t>(wl::Active)=0;Reject("level zero");
    At<uint32_t>(wl::Active)=100;Reject("level beyond table");
    At<uintptr_t>(wl::Source)=0;Reject("ordinary route without cache");
    Set(4,9,99,99);At<uintptr_t>(wl::Source)=g_base+wl::Cache;Reject("fixed route with ordinary pointer");
    Set(4,9,98,99);Reject("mismatched fixed level");
    At<BYTE>(wl::Cache+4)=8;Reject("mismatched regular cache");
    At<uintptr_t>(wl::ActiveRow)+=12;Reject("inconsistent LVPM row");
    At<uint64_t>(0x9a98b0)=0;Reject("bad save");
    At<uintptr_t>(wl::Modifiers)=0;Reject("missing BTLV");
    At<uintptr_t>(wl::Levels)=UINTPTR_MAX-1;Reject("overflow LVPM");
    At<BYTE>(btlv+wl::ModBytes-1)^=1;Reject("modified BTLV");
    At<BYTE>(lvpm+10)^=1;Reject("modified LVPM");
    for(const auto& pin:wl::Decisions){At<BYTE>(pin.rva)^=1;Reject("foreign code");}
    scene.known=false;Reject("unknown gameplay");
    scene.role=player_role::Mickey;Reject("wrong protagonist");
    scene.blockers=gameplay_state::Transition;Reject("loading");
    wl::afterCapture=[](){At<uint32_t>(wl::Flags)^=1;};Reject("story changed");
    wl::afterCapture=[](){Set(4,9,99,99);};Reject("fixed override appeared");
    wl::afterCapture=[](){At<BYTE>(0x717009)++;};Reject("room changed");
    wl::afterCapture=[](){At<BYTE>(lvpm+10)^=1;};Reject("base row changed");
    wl::afterCapture=[](){At<BYTE>(btlv+10)^=1;};Reject("modifiers changed");
    wl::afterCapture=[](){At<uintptr_t>(0x2a105d0)=0;};Reject("new player");
    wl::afterCapture=[](){At<uintptr_t>(0x2ae9fa8)=1;};Reject("new transition");
    VirtualFree(reinterpret_cast<void*>(g_base),0,MEM_RELEASE);
    std::printf("World levels: %d checks, %d failed\n",checks,errors);
    return errors?1:0;
}
