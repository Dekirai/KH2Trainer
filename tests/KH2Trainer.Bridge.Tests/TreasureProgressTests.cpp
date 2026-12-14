#define KH2DEV_PAYLOAD_TESTS
#define KH2_TREASURE_TESTS
#include "../../src/KH2Trainer.Bridge/TrainerBridge.cpp"
#include <cstdio>
#include <chrono>
#include <algorithm>
namespace {
#include "../../src/KH2Trainer.Bridge/TreasureProgressSnapshot.inl"
namespace treasure=treasure_progress;
#include "TreasureRowsFixture.inl"
#include "MaterialChestFixture.inl"
#include "TreasurePinsFixture.inl"
static_assert(_countof(RetailChests)==317 && _countof(RetailPinBytes)==_countof(treasure::DecisionCode));
constexpr uintptr_t TableOffset=0x200000, PlayerOffset=0x210000;
SharedState journalShared{};
TrainerContext context{};
gameplay_state::State scene{};
unsigned checks=0,failures=0;
void Check(bool ok,const char* name) { ++checks; if(!ok){ ++failures; std::printf("FAIL %s\n",name); } }
treasure::Table& Table() { return At<treasure::Table>(TableOffset); }
void Where(unsigned w,unsigned r=0){At<uint16_t>(0x717008)=uint16_t(w|(r<<8));}
void SetStory(unsigned flag){At<uint32_t>(treasure::StoryRva+4u*(8*(flag>>10)+((flag&1023)>>5)))|=1u<<(flag&31);}
void SetOpen(unsigned bit){At<uint32_t>(treasure::OpenedRva+4u*(bit>>5))|=1u<<(bit&31);}
void Setup(){
    context={g_base,g_base+PlayerOffset,g_base+PlayerOffset+256,true};
    scene={}; scene.known=true; scene.blockers=0; scene.role=player_role::Sora;
    At<uint64_t>(progression::SaveRva)=0x0000003A4A32484BULL;
    At<uintptr_t>(0x2a105d0)=context.player; At<BYTE>(0x9ba8d0)=1; At<BYTE>(0x9ba8d1)=0;
    At<uintptr_t>(treasure::TableRva)=g_base+TableOffset; Where(2);
    memset(&At<uint32_t>(treasure::StoryRva),0,treasure::StoryWords*4);
    memset(&At<uint32_t>(treasure::OpenedRva),0,treasure::OpenedWords*4);
    auto& t=Table(); t={}; t.version=3;t.count=treasure::Rows;
    memcpy(t.rows,RetailChests,sizeof(RetailChests));
    static_assert(_countof(RetailEventRows)==treasure::Rows-treasure::Chests);
    memcpy(t.rows+treasure::Chests,RetailEventRows,sizeof(RetailEventRows));
    for(unsigned i=0;i<_countof(RetailPinBytes);++i){
        auto pin=treasure::DecisionCode[i]; memcpy(reinterpret_cast<void*>(g_base+pin.rva),RetailPinBytes[i],pin.length);
    }
    treasure::testAfterObservation=nullptr;
}
void Sample(){ZeroMemory(journalShared.validValues,sizeof(journalShared.validValues));treasure::Snapshot(context,scene);}
bool Valid(unsigned slot){return (journalShared.validValues[slot/64]&(1ULL<<(slot%64)))!=0;}
bool Is(unsigned slot,unsigned expected){return Valid(slot)&&journalShared.values[slot]==expected;}
constexpr unsigned MaterialSlots[]={367,374,375,419};
bool NoMaterials(){for(unsigned slot:MaterialSlots) if(Valid(slot)) return false; return true;}
void ExpectUnavailable(const char* label){Sample();bool any=false;for(unsigned i=260;i<=265;++i) any|=Valid(i);Check(!any&&NoMaterials(),label);}
void Expect(unsigned w,unsigned op,unsigned all,unsigned seenOp,unsigned listed,const char* label){
    Sample();Check(Is(260,w)&&Is(261,op)&&Is(262,all)&&Is(263,seenOp)&&Is(264,listed),label);
}
void Measure(const char* label){
    using Clock=std::chrono::steady_clock;double sum=0,high=0;
    for(unsigned i=0;i<200;++i){
        auto start=Clock::now();Sample();double ms=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
        sum+=ms;if(ms>high) high=ms;
    }
    std::printf("%s: mean %.5f ms, maximum %.5f ms across 200 publications\n",label,sum/200,high);
}
void CheckMaterialMasks(const uint64_t (&expected)[4],const char* label) {
    bool ok=true;
    for(unsigned i=0;i<4;++i)
        ok=ok&&Valid(MaterialSlots[i])&&journalShared.values[MaterialSlots[i]]==double(expected[i]);
    Check(ok,label);
}
void MaterialChecks(){
    Setup(); Sample();
    uint64_t empty[4]{};
    CheckMaterialMasks(empty,"valid zero material words");
    unsigned sorted[160]{}, materialCount=0;
    for(const auto& row:RetailChests) {
        if(!std::binary_search(std::begin(RetailMaterialIds),std::end(RetailMaterialIds),unsigned(row.item))) continue;
        if(materialCount>=_countof(sorted)){Check(false,"too many physical material chests");return;}
        sorted[materialCount++]=row.openedBit;
    }
    Check(materialCount==_countof(sorted),"independent retail item lookup returns 160 physical source rows");
    if(materialCount!=_countof(sorted)) return;
    std::sort(std::begin(sorted),std::end(sorted));
    for(unsigned i=0;i<materialCount;++i) {
        memset(&At<uint32_t>(treasure::OpenedRva),0,treasure::OpenedWords*4);
        SetOpen(sorted[i]);Sample();
        uint64_t expected[4]{}; expected[i/40]=1ULL<<(i%40);
        CheckMaterialMasks(expected,"individual retail bit appears in ascending order, across all four forty-bit words");
    }
    for(const auto& row:RetailChests)SetOpen(row.openedBit);
    Where(18,1); Sample(); const uint64_t all=(1ULL<<40)-1;
    const uint64_t full[]{all,all,all,all};
    CheckMaterialMasks(full,"all 40 bits in every slot survive exact double IPC");
    Setup();
    for(const auto& row:RetailChests)
        if(!std::binary_search(std::begin(sorted),std::end(sorted),unsigned(row.openedBit))) SetOpen(row.openedBit);
    Sample();CheckMaterialMasks(empty,"all nonmaterial chests can be open without raising any material flag");
    Setup();Where(8);SetStory(0x2024);
    std::swap(Table().rows[0].item,Table().rows[2].item);
    Sample();Check(NoMaterials()&&Valid(265)&&Is(265,(1u<<16)|345u),"swapped rewards disable the fixed map and keep the live randomizer hint");
    Setup();Where(2);Table().rows[0].item=0;Sample();
    Check(NoMaterials()&&Valid(261),"changed material in another world suppresses all four words");
    Setup();Table().rows[1].item+=1;Sample();
    Check(NoMaterials()&&Valid(261),"editing a non-material physical reward is detected");
    Setup();Table().rows[317].item+=1;Sample();
    Check(NoMaterials()&&Valid(261),"edited event row disables fixed material map only");
    Setup();std::swap(Table().rows[317],Table().rows[318]);Sample();
    Check(NoMaterials()&&Valid(261),"event permutation is not an original layout");
    Setup();std::swap(Table().rows[0],Table().rows[1]);ExpectUnavailable("permuted physical locations cannot publish retail labels");
    Setup();Sample();CheckMaterialMasks(empty,"original table restored after a rejected frame");
    Setup();treasure::testAfterObservation=[]{ SetOpen(411); };
    ExpectUnavailable("second observation rejects changed save flags even outside current world");
}
}
int main(){
    g_base=reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr,0x2c00000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
    if(!g_base)return 2;
    g_shared=&journalShared;MaterialChecks();Setup();
    Expect(2,0,55,0,0,"empty story still has 55 physical Twilight Town chests");Check(Is(265,0),"no listed hint");
    SetStory(0x08a2);Expect(2,0,55,0,7,"first Twilight Town gate lists seven");
    SetStory(0x4837);Expect(2,0,55,0,39,"global reveal lists 39 of 55");
    for(const auto& row:RetailChests)if(row.world==2&&row.eventFlag==0x0800)SetOpen(row.openedBit);
    Expect(2,16,55,0,39,"sixteen physical-only chests");
    for(const auto& row:RetailChests)SetOpen(row.openedBit);
    Expect(2,55,55,39,39,"all 55 open, 39 listed and open");Check(Is(265,0),"all listed opened clears hint");
    constexpr unsigned worlds[][3]={{1,0,20},{2,55,39},{4,46,46},{5,21,21},{6,20,20},{7,26,26},{8,21,21},
        {9,20,20},{10,25,25},{11,0,0},{12,8,8},{13,7,7},{14,14,14},{16,21,21},{17,14,14},{18,19,19}};
    for(const auto& w:worlds){Where(w[0]);Expect(w[0],w[1],w[1],w[2],w[2],"retail world and Jiminy chapter totals");}
    for(unsigned w:{0u,3u,15u,19u,255u}){Where(w);ExpectUnavailable("world with no journal chapter unavailable");}
    Setup();Where(8);SetStory(0x2024);
    Expect(8,0,21,0,13,"Land of Dragons first story state lists 13");Check(Is(265,(1u<<16)|280u),"Bamboo Grove Dark Shard");
    Where(8,2);Sample();Check(Is(265,(9u<<16)|2u),"later current room takes precedence over first row");
    for(const auto& row:RetailChests)if(row.world==8&&row.room==2)SetOpen(row.openedBit);
    Sample();Check(Is(265,(1u<<16)|280u),"cleared room falls back to first listed missing chest in chapter");
    SetOpen(1);Sample();Check(Is(265,(367u<<16)|3u),"opened bit advances to next chest without an inventory read");
    Setup();Where(8);SetStory(0x2024);Table().rows[0].item=65535;Sample();
    Check(Is(265,(1u<<16)|65535u),"live randomized item retains actual ID");
    auto tableCopy=Table();uint32_t openedCopy[treasure::OpenedWords],storyCopy[treasure::StoryWords];
    memcpy(openedCopy,&At<uint32_t>(treasure::OpenedRva),sizeof(openedCopy));
    memcpy(storyCopy,&At<uint32_t>(treasure::StoryRva),sizeof(storyCopy));Sample();
    Check(!memcmp(&tableCopy,&Table(),sizeof(tableCopy))&&!memcmp(openedCopy,&At<uint32_t>(treasure::OpenedRva),sizeof(openedCopy))
       &&!memcmp(storyCopy,&At<uint32_t>(treasure::StoryRva),sizeof(storyCopy)),"readout leaves table and save bits unchanged");
    for(auto& row:Table().rows)if(row.world==8)row.item=0;
    Expect(8,0,21,0,13,"missing item IDs preserve counts");Check(!Valid(265),"unknown contents never masquerade as completion");
    Setup();Where(8);SetStory(0x4837);Table().rows[0].eventFlag=0xffff;Sample();Check(Is(264,21),"global reveal includes native sentinel");
    At<uint32_t>(treasure::StoryRva+4*(8*(0x4837>>10)+((0x4837&1023)>>5)))=0;Sample();Check(Is(264,0),"native sentinel itself remains false");
    for(unsigned flag:{0u,0x800u}){Setup();Where(8);SetStory(0x4837);Table().rows[0].eventFlag=uint16_t(flag);Sample();Check(Is(264,20),"never-listed event values excluded under global reveal");}
    for(auto pin:treasure::DecisionCode){Setup();At<BYTE>(pin.rva)^=1;ExpectUnavailable("changed original decision blocks publication");}
    Setup();Table().version=4;ExpectUnavailable("unknown table version");Setup();Table().count=429;ExpectUnavailable("unexpected table count");
    Setup();Where(8);Table().rows[0].eventFlag=0x2100;ExpectUnavailable("story index exceeds byte region");
    Setup();Where(8);Table().rows[0].eventFlag=0xf801;ExpectUnavailable("out of range story world");
    Setup();Table().rows[0].openedBit=0;ExpectUnavailable("physical row with bit zero");
    Setup();Table().rows[0].openedBit=412;ExpectUnavailable("physical row exceeds original maximum");
    Setup();Table().rows[0].openedBit=367;ExpectUnavailable("duplicated location identity");
    Setup();Table().rows[0].room=19;ExpectUnavailable("moved row cannot borrow a retail place label");
    Setup();Table().rows[0].type=2;ExpectUnavailable("unexpected row type");
    Setup();Table().rows[317].openedBit=1;ExpectUnavailable("event rows cannot own physical flags");
    Setup();Table().rows[317].item=65000;Expect(2,0,55,0,0,"irrelevant event award safely ignored");
    Setup();At<uintptr_t>(treasure::TableRva)=0;ExpectUnavailable("absent table");
    Setup();++At<uintptr_t>(treasure::TableRva);ExpectUnavailable("misaligned table");
    Setup();At<uintptr_t>(treasure::TableRva)=UINTPTR_MAX-127;ExpectUnavailable("wrapped data region");
    Setup();At<uintptr_t>(treasure::TableRva)=g_base+0x100000;DWORD previous=0;
    Check(VirtualProtect(reinterpret_cast<void*>(g_base+0x101000),4096,PAGE_NOACCESS,&previous)!=0,"fixture no-access second page");
    ExpectUnavailable("truncated contiguous header and body");Measure("Unreadable second page");
    DWORD ignored=0;VirtualProtect(reinterpret_cast<void*>(g_base+0x101000),4096,previous,&ignored);
    Setup();At<uint64_t>(progression::SaveRva)=0;ExpectUnavailable("absent save");
    Setup();At<uintptr_t>(0x2a105d0)=0;ExpectUnavailable("changed player");
    Setup();At<BYTE>(0x9ba8d1)=1;ExpectUnavailable("closing world");
    for(unsigned b:{unsigned(gameplay_state::Unknown),unsigned(gameplay_state::Loading),unsigned(gameplay_state::NoPlayer),unsigned(gameplay_state::Transition)}){
        Setup();scene.blockers=b;ExpectUnavailable("unstable scene");}
    const auto races=std::initializer_list<void(*)()>{
        []{Where(8,2);},[]{++At<uintptr_t>(treasure::TableRva);},[]{++Table().rows[0].item;},
        []{SetStory(0x2024);},[]{SetOpen(1);},[]{Table().version=2;},[]{++At<uintptr_t>(0x2a105d0);},[]{At<uint64_t>(progression::SaveRva)=0;},
        []{At<BYTE>(0x9ba8d0)=0;},[]{At<BYTE>(0x9ba8d1)=1;}
    };
    for(auto race:races){Setup();treasure::testAfterObservation=race;ExpectUnavailable("change in source during observation aborts all publication");}
    Setup();treasure::testAfterObservation=[]{
        DWORD old=0;VirtualProtect(reinterpret_cast<void*>(g_base+TableOffset+4096),4096,PAGE_NOACCESS,&old);
    };
    ExpectUnavailable("second page becomes inaccessible after first observation");
    VirtualProtect(reinterpret_cast<void*>(g_base+TableOffset+4096),4096,PAGE_READWRITE,&ignored);
    Setup();Measure("All 430 rows, empty journal");SetStory(0x4837);Measure("All 430 rows, global reveal");
    VirtualFree(reinterpret_cast<void*>(g_base),0,MEM_RELEASE);
    std::printf("%u checks, %u failures. Synthetic gameplay memory only.\n",checks,failures);
    return failures?1:0;
}
