#define KH2DEV_PAYLOAD_TESTS
#define KH2_BATTLE_BONUS_TESTS
#include "../../src/KH2Trainer.Bridge/TrainerBridge.cpp"
#include <cstdio>
namespace {
namespace bb=battle_bonus;
namespace mf=mission_features;
SharedState link{};
TrainerContext context{};
gameplay_state::State scene{};
constexpr uintptr_t tableRva=0x100000, desc=0x110000;
int checks=0,errors=0;
void Check(bool ok,const char* why) { ++checks; if(!ok){++errors;std::printf("FAIL %s\n",why);} }
void Setup(){
    context={g_base,g_base+0x200000,g_base+0x210000,true};
    scene={};scene.known=true;scene.blockers=0;scene.role=player_role::Sora;
    At<uint64_t>(0x9a98b0)=0x0000003A4A32484BULL;
    At<BYTE>(0x9ba8d0)=1;At<BYTE>(0x9ba8d1)=0;At<uintptr_t>(0x9ba928)=0;At<uintptr_t>(0x2ae9fa8)=0;
    At<int>(0x716884)=1;At<uintptr_t>(0x716868)=g_base+0x130000;At<uintptr_t>(0x2a105d0)=context.player;
    At<uintptr_t>(0x9ba920)=g_base+0x122000;At<uintptr_t>(0x9ba888)=g_base+0x123000;
    At<uint16_t>(0x717008)=0x1512;
    At<uintptr_t>(bb::Table)=g_base+tableRva;
    At<uint32_t>(bb::Difficulty)=3;
    memset(&At<uint32_t>(bb::Status),0,12);
    memset(&At<BYTE>(mf::kStorage),0,1708);
    At<uintptr_t>(mf::kMission)=g_base+mf::kStorage;
    At<uintptr_t>(mf::kDescriptor)=At<uintptr_t>(mf::kStorage+8)=g_base+desc;
    At<uintptr_t>(mf::kStorage+96)=g_base+0x125000;
    At<unsigned>(mf::kStorage)=At<uint16_t>(desc+2)=239;
    At<int>(mf::kStorage+1072)=1;
    At<BYTE>(desc+13)=69;
    link.hostHeartbeat=GetTickCount();bb::afterCapture=nullptr;
    #include "BattleBonusFixture.inl"
}
void Observe(){ZeroMemory(link.validValues,sizeof(link.validValues));bb::Snapshot(context,scene);}
bool Valid(unsigned slot){return (link.validValues[slot/64]&(1ULL<<(slot%64)))!=0;}
void Reject(const char* label){Observe();Check(!Valid(bb::LowSlot)&&!Valid(bb::HighSlot),label);Setup();}
void Expect(uint64_t lo,uint64_t hi,const char* label){
    Observe();
    Check(Valid(bb::LowSlot)&&Valid(bb::HighSlot)&&link.values[bb::LowSlot]==double(lo)&&link.values[bb::HighSlot]==double(hi),label);
}
}
int main(){
    g_base=reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr,0x2c00000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
    if(!g_base)return 2;
    g_shared=&link;g_gameThread=GetCurrentThreadId();Setup();bb::Capabilities();
    for(unsigned i=0;i<1024;++i)
        Check(bool(link.supportedCapabilities[i/64]&(1ULL<<(i%64)))==(i==1013||i==1014),"exact capability set");
    const uint64_t active=(239ULL<<28)|(69ULL<<38),critical=3ULL<<26;
    Expect(0,active|critical,"Roxas opponent in Critical Mode");
    for(unsigned bit=0;bit<96;++bit){
        auto& mask=At<uint32_t>(bb::Status+4*(bit/32));mask=1u<<(bit%32);
        Expect(bit<48?(1ULL<<bit):0,active|critical|(bit>=48&&bit<74?1ULL<<(bit-48):0),"one-time bit, no high-bit leak");
        mask=0;
    }
    memset(&At<uint32_t>(bb::Status),0xff,12);
    Expect((1ULL<<48)-1,active|critical|((1ULL<<26)-1),"all bits exact");
    Setup();scene.role=player_role::Roxas;
    for(unsigned d=0;d<4;++d) {At<uint32_t>(bb::Difficulty)=d;Expect(0,active|(uint64_t(d)<<26),"difficulty and Roxas");}
    At<uint32_t>(bb::Difficulty)=4;Reject("unknown difficulty");
    At<int>(mf::kStorage+1072)=2;Expect(0,critical,"no current preview after completion");
    At<uintptr_t>(mf::kMission)=0;Expect(0,critical,"browse progress outside missions");
    Setup(); At<BYTE>(desc+13)=0;Expect(0,critical,"no reward");
    At<BYTE>(desc+13)=74;Reject("unknown bonus");
    At<uint16_t>(desc+2)=240;Reject("wrong descriptor");
    At<uintptr_t>(mf::kDescriptor)=1;Reject("invalid descriptor pointer");
    At<uint64_t>(0x9a98b0)=0;Reject("bad save");
    At<uintptr_t>(bb::Table)=0;Reject("null table");
    At<uintptr_t>(bb::Table)=UINTPTR_MAX-3;Reject("overflow table");
    At<BYTE>(tableRva+bb::TableBytes-1)^=1;Reject("randomized BONS");
    for(const auto& pin:bb::Decisions){At<BYTE>(pin.rva)^=1;Reject("foreign code");}
    scene.known=false;Reject("unknown gameplay");
    scene.role=player_role::Mickey;Reject("wrong protagonist");
    scene.blockers=gameplay_state::Transition;Reject("load in progress");
    bb::afterCapture=[](){At<uint32_t>(bb::Status+8)^=32u;};Reject("reward granted during sample");
    bb::afterCapture=[](){At<uint32_t>(bb::Difficulty)=1;};Reject("changed difficulty");
    bb::afterCapture=[](){At<uint16_t>(0x717008)++;};Reject("changed room");
    bb::afterCapture=[](){At<uintptr_t>(mf::kMission)=0;};Reject("mission ended");
    bb::afterCapture=[](){At<BYTE>(desc+13)=70;};Reject("changed descriptor reward");
    bb::afterCapture=[](){At<BYTE>(tableRva+12)^=1;};Reject("changed table");
    bb::afterCapture=[](){At<uintptr_t>(0x2a105d0)=0;};Reject("changed player");
    bb::afterCapture=[](){At<uintptr_t>(0x2ae9fa8)=1;};Reject("transition");
    VirtualFree(reinterpret_cast<void*>(g_base),0,MEM_RELEASE);
    std::printf("Battle bonus: %d checks, %d failed\n",checks,errors);
    return errors?1:0;
}
