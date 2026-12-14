#define KH2DEV_PAYLOAD_TESTS
#include "../../src/KH2Trainer.Bridge/TrainerBridge.cpp"
#include <cstdio>
#include <limits>
#include <chrono>
namespace {
#include "../../src/KH2Trainer.Bridge/PartyGateSnapshot.inl"
using namespace party_gate;
constexpr uintptr_t Player=0x110000, One=0x112000, Two=0x114000, Child=0x116000, Extra=0x200000;
constexpr uintptr_t Row=0x120008, Table=Row-8;
SharedState shared{};
unsigned checks=0, failures=0;
void Check(bool ok,const char* why) { ++checks;if(!ok){++failures;printf("FAIL %s\n",why);} }
uint32_t Packed(uintptr_t rva) {
    const uintptr_t p=g_base+rva;
    const unsigned slot=unsigned((p>>25)&63);
    At<uintptr_t>(0x2b0d720+8*slot)=p&~uintptr_t(0x1ffffff);
    return 0x80000000u|(slot<<25)|uint32_t(p&0x1ffffff);
}
TrainerContext context{};
gameplay_state::State state{};
void Setup() {
    memset(reinterpret_cast<void*>(g_base+Player),0,0x20000);
    memset(reinterpret_cast<void*>(g_base+Extra),0,0x2000);
    g_shared=&shared; context={g_base,g_base+Player,g_base+0x129000,true};
    state.known=true; state.role=player_role::Sora; state.form=0; state.blockers=0;
    At<uintptr_t>(0x2a105d0)=g_base+Player;
    At<uintptr_t>(0x2a171c8)=g_base+Player;
    At<uintptr_t>(0x2a239b0)=g_base+One; At<uintptr_t>(0x2a239b8)=g_base+Two;
    At<uintptr_t>(0x2a25030)=g_base+Table; At<uintptr_t>(0x2a25038)=At<uintptr_t>(0x2a25040)=0;
    At<int>(Table+4)=3;
    for(unsigned i=0;i<3;++i) {
        At<unsigned>(Row+96*i)=100+i; At<uint16_t>(Row+96*i+76)=uint16_t(1+i);
        At<uint16_t>(0x2a25300+2*i)=uint16_t(100+i); At<BYTE>(0x9acde4+4*2+i)=BYTE(i);
    }
    At<uint32_t>(Player+8)=Packed(Row); At<uint32_t>(One+8)=Packed(Row+96); At<uint32_t>(Two+8)=Packed(Row+192);
    At<uint32_t>(Player+2704)=Packed(One); At<uint32_t>(One+2704)=Packed(Two); At<uint32_t>(Two+2704)=Packed(Child);
    At<BYTE>(0x9acde4+4*2+3)=18; At<BYTE>(0x717008)=2; At<BYTE>(0x717009)=1;
    At<uintptr_t>(0xbf2ac8)=0; At<int>(0x2a24edc)=0; At<int>(0x2ae9790)=0;
    At<uintptr_t>(mission_features::kMission)=0;
}
Results Sample() { SampleRegions memory{};return Inspect(context,memory); }
void Expect(int anti,int rescue,const char* why) {
    Results r=Sample(); Check(r.anti==anti && r.rescue==rescue,why);
}
bool Valid(unsigned slot){return (shared.validValues[slot/64]&(uint64_t(1)<<(slot%64)))!=0;}
void Published(){ ZeroMemory(shared.validValues,sizeof(shared.validValues)); Snapshot(context,state); }
void Measure(const char* label,bool codeLoaded) {
    using Clock=std::chrono::steady_clock;
    double total=0, peak=0;
    for(unsigned n=0;n<100;++n) {
        const auto start=Clock::now();
        if(codeLoaded) Published();
        else { const Results r=Sample(); SnapshotValue(AntiSlot,r.anti); SnapshotValue(RescueSlot,r.rescue); }
        const double ms=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
        total+=ms; if(ms>peak) peak=ms;
    }
    printf("%s (%s) mean %.5f ms, maximum %.5f ms across 100 samples.\n",
        label,codeLoaded ? "original code gate + publishing":"isolated observation",total/100,peak);
}
// An optional data-only file mapping exercises the real code gate in addition
// to the standalone installed-original verification. No target code executes.
bool LoadOriginal() {
    wchar_t path[32768];
    const DWORD n=GetEnvironmentVariableW(L"KH2_PARTY_TEST_RETAIL_EXE",path,_countof(path));
    if(!n || n>=_countof(path)) return false;
    HANDLE f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(f==INVALID_HANDLE_VALUE) return false;
    HANDLE m=CreateFileMappingW(f,nullptr,PAGE_READONLY|SEC_IMAGE_NO_EXECUTE,0,0,nullptr);
    const auto* base=m?static_cast<const BYTE*>(MapViewOfFile(m,FILE_MAP_READ,0,0,0)):nullptr;
    if(base) for(const auto& pin:Code) memcpy(reinterpret_cast<void*>(g_base+pin.rva),base+pin.rva,pin.length);
    if(base) UnmapViewOfFile(base);
    if(m) CloseHandle(m);
    CloseHandle(f);
    return base!=nullptr;
}
}
int main() {
    g_base=reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr,0x2c00000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
    if(!g_base) return 2;
    Setup(); Expect(Ready,1,"normal base Sora with two valid partners");
    At<uintptr_t>(0x2a239b8)=0; Expect(PartnerMissing,1,"empty second slot skips rescue");
    At<uintptr_t>(0x2a239b0)=0; Expect(PartnerMissing,1,"empty party can pass rescue");
    Setup(); At<uintptr_t>(0x2a239b0)=g_base+Extra; Expect(PartnerMissing,1,"off-list partner ignored by native validity");
    Setup(); At<unsigned>(One+288)=0x10080000; Expect(PartnerMissing,1,"flagged partner is not present for either gate");
    Setup(); At<uint16_t>(Row+96+76)=0; Expect(PartnerMissing,1,"zero character type fails Drive only");
    Setup(); At<uint32_t>(Two+2488)=4; Expect(PartnerBusy,1,"Drive-only actor busy flag");
    At<uintptr_t>(0x2a239b0)=0; Expect(PartnerMissing,1,"missing slot takes priority before a busy partner");
    Setup(); At<unsigned>(One+2488)=4; At<uintptr_t>(0x2a239b8)=0; Expect(PartnerMissing,1,"missing slot takes priority after busy");
    Setup(); At<unsigned>(One+396)=0x4000; Expect(PartnerBusy,0,"common partner flag");
    Setup(); At<BYTE>(One+1612)=1; Expect(PartnerBusy,0,"paused actor state");
    Setup(); At<int>(0x2a24edc)=1; Expect(PartnerBusy,0,"global update mode affects ordinary partner");
    At<unsigned>(One+1736)=4; At<unsigned>(Two+1736)=0x40; Expect(Ready,1,"both native exemption bits");
    Setup(); At<unsigned>(Two+288)=0x400; Expect(PartnerBusy,0,"actor update pause");
    Setup(); At<uintptr_t>(0xbf2ac8)=g_base+Extra; At<uintptr_t>(Extra+104)=1; Expect(PartnerBusy,0,"fourth global modal cell");
    Setup(); At<uint32_t>(Child+1696)=Packed(Two); Expect(PartnerBusy,0,"other actor owns partner");
    At<unsigned>(Child+1736)=0x40; Expect(Ready,1,"excluded category does not claim a partner");
    At<unsigned>(Child+1736)=0; At<unsigned>(Child+288)=0x80000; Expect(Ready,1,"inactive holder excluded by filtered actor list");
    Setup(); At<BYTE>(0x9acde4+8)=1; Expect(PartnerBusy,1,"slot zero in saved world party blocks");
    Setup(); At<BYTE>(0x9acde4+9)=0x81; Expect(PartnerBusy,1,"world party restricted bit");
    Setup(); At<int>(0x2ae9790)=1; At<int>(0x2ae9788)=2; Expect(PartnerBusy,1,"consumed selector list");
    Setup(); At<BYTE>(0x9acde4+9)=18; Expect(Ready,1,"character missing in saved roster is not restricted");
    Setup(); At<BYTE>(0x9acde4+8)=31; Expect(-1,1,"unknown saved selector leaves independent rescue visible");
    Setup(); At<uint16_t>(0x2a25300)=566; Expect(-1,1,"context-dependent object aliases are unknown");
    Setup(); At<int>(0x2ae9790)=3; Expect(-1,1,"out-of-range retained party count");
    Setup(); At<int>(Table+4)=65537; Expect(-1,1,"corrupt object table");
    Setup(); At<uint32_t>(One+8)=0; Expect(-1,1,"unknown partner object");
    Setup(); At<uintptr_t>(mission_features::kMission)=g_base+mission_features::kStorage;
    At<float>(mission_features::kStorage+1704)=1.0f; At<unsigned>(One+396)=0x4000;
    Expect(PartnerBusy,0,"neutral mission factor still checks party");
    At<float>(mission_features::kStorage+1704)=1.00001f; Expect(MissionBypass,0,"mission bypass applies only to Drive");
    At<float>(mission_features::kStorage+1704)=std::numeric_limits<float>::quiet_NaN(); Expect(-1,0,"invalid mission factor leaves rescue independent");
    At<uintptr_t>(mission_features::kMission)=g_base+Extra; Expect(-1,0,"foreign mission leaves known rescue intact");
    Setup(); At<uint32_t>(Child+2704)=Packed(One); Expect(-1,-1,"cycle bounded");
    Setup(); At<uint32_t>(Child+2704)=0x80000000u|(63u<<25)|5u;
    At<uintptr_t>(0x2b0d720+63*8)=0; Expect(-1,-1,"malformed nonnull link");
    Setup(); At<uintptr_t>(0x2a239b8)=At<uintptr_t>(0x2a239b0); Expect(-1,-1,"duplicate partner roots");
    Setup(); At<BYTE>(0x717008)=255; Expect(-1,-1,"invalid world");
    Setup(); At<uintptr_t>(0x2a105d0)=0; Expect(-1,-1,"changed player");
    Setup(); Published(); Check(!Valid(AntiSlot)&&!Valid(RescueSlot),"missing original code hides both");
    const bool codeLoaded=LoadOriginal();
    if(codeLoaded) {
        Published(); Check(Valid(AntiSlot)&&Valid(RescueSlot)&&shared.values[AntiSlot]==Ready&&shared.values[RescueSlot]==1,"original code and ordinary scene publish");
        for(unsigned b:{unsigned(gameplay_state::Unknown),unsigned(gameplay_state::Transition),unsigned(gameplay_state::NoPlayer),unsigned(gameplay_state::Loading)}) {
            state.blockers=b; Published(); Check(!Valid(AntiSlot)&&!Valid(RescueSlot),"unstable context skipped");
        }
        state.blockers=0; state.form=4; Published(); Check(!Valid(AntiSlot)&&!Valid(RescueSlot),"Drive form skipped"); state.form=0;
        for(auto role:{player_role::Roxas,player_role::Mickey,player_role::Other}) {
            state.role=role; Published(); Check(!Valid(AntiSlot)&&!Valid(RescueSlot),"alternative player skipped");
        }
        state.role=player_role::Sora;
        for(const auto& pin:Code) {
            At<BYTE>(pin.rva)^=1; Published(); Check(!Valid(AntiSlot)&&!Valid(RescueSlot),"changed predicate omitted"); At<BYTE>(pin.rva)^=1;
        }
    } else std::puts("Optional installed-retail code fixture unavailable.");
    Setup(); Measure("Ordinary four-actor field",codeLoaded);
    for(unsigned i=0;i<188;++i) {
        const uintptr_t next=Extra+i*4096; if(i) At<uint32_t>(next-4096+2704)=Packed(next);
        else At<uint32_t>(Child+2704)=Packed(next);
        At<uint32_t>(next+2704)=0;
    }
    for(unsigned n=0;n<100;++n) Expect(Ready,1,"complete 192-actor list");
    Measure("Maximum 192 actors",codeLoaded);
    DWORD old=0;
    for(unsigned i=0;i<SampleRegions::Limit;++i)
        Check(VirtualProtect(reinterpret_cast<void*>(g_base+Extra+8192*i),4096,PAGE_READONLY,&old)!=0,"split fixture pages");
    Expect(-1,-1,"sample budget aborts fragmented list");
    Measure("Fragmented list exceeds region budget",codeLoaded);
    for(unsigned i=0;i<SampleRegions::Limit;++i)
        Check(VirtualProtect(reinterpret_cast<void*>(g_base+Extra+8192*i),4096,PAGE_READWRITE,&old)!=0,"restore fixture pages");
    At<uint32_t>(Extra+187*4096+2704)=Packed(Extra+188*4096); Expect(-1,-1,"193 actors exceed budget");
    VirtualFree(reinterpret_cast<void*>(g_base),0,MEM_RELEASE);
    printf("%u checks, %u failures. Synthetic gameplay memory only.\n",checks,failures);
    return failures?1:0;
}
