#define KH2DEV_PAYLOAD_TESTS
#define KH2_MINIGAME_JOURNAL_TESTS
#include "../../src/KH2Trainer.Bridge/TrainerBridge.cpp"
#include <chrono>
#include <cstdio>
namespace {
#include "../../src/KH2Trainer.Bridge/TreasureProgressSnapshot.inl"
#include "../../src/KH2Trainer.Bridge/MinigameJournalSnapshot.inl"
#include "MinigameJournalPins.inl"
namespace journal=minigame_journal;
SharedState journalShared{};
TrainerContext context{};
gameplay_state::State scene{};
unsigned checks=0,failures=0;
void Check(bool ok,const char* why){++checks;if(!ok){++failures;std::printf("FAIL %s\n",why);}}
void SetStory(unsigned gate){At<uint32_t>(journal::StoryRva+4u*(8*(gate>>10)+((gate&1023)>>5)))|=1u<<(gate&31);}
void SetLocal(unsigned gate){At<uint32_t>(journal::LocalFlagRva+4u*(gate>>5))|=1u<<(gate&31);}
journal::Record& Rec(unsigned game){return At<journal::Record>(journal::RecordRva+8*game);}
void Setup(){
    context={g_base,g_base+0x200000,g_base+0x210000,true};
    scene={};scene.known=true;scene.blockers=0;scene.role=player_role::Sora;
    At<uint64_t>(0x9a98b0)=0x0000003A4A32484BULL;
    At<BYTE>(0x9ba8d0)=1;At<BYTE>(0x9ba8d1)=0;At<uintptr_t>(0x9ba928)=0;At<uintptr_t>(0x2ae9fa8)=0;
    At<int>(0x716884)=1;At<uintptr_t>(0x716868)=g_base+0x130000;At<uintptr_t>(0x2a105d0)=context.player;
    At<uint16_t>(0x717008)=2;
    memset(&At<uint32_t>(journal::StoryRva),0,19*8*4);memset(&At<uint32_t>(journal::LocalFlagRva),0,4*4);
    memset(&Rec(0),0,journal::GameCount*8);
    for(unsigned i=0;i<_countof(journal::Decisions);++i){
        auto pin=journal::Decisions[i];memcpy(reinterpret_cast<void*>(g_base+pin.rva),JournalRetailPinBytes[i],pin.length);
    }
    journalShared.hostHeartbeat=GetTickCount();journal::afterCapture=nullptr;
}
void Sample(){ZeroMemory(journalShared.validValues,sizeof(journalShared.validValues));journal::Snapshot(context,scene);}
bool Valid(unsigned slot){return (journalShared.validValues[slot/64]&(1ULL<<(slot%64)))!=0;}
uint64_t Value(unsigned slot){return Valid(slot)?static_cast<uint64_t>(journalShared.values[slot]):UINT64_MAX;}
unsigned StateOf(unsigned game){return unsigned(Value(journal::RecordSlots[game])>>40);}
void ExpectNone(const char* label){Sample();bool any=Valid(journal::HintSlot);for(unsigned slot:journal::RecordSlots)any|=Valid(slot);Check(!any,label);}
}
int main(){
    g_base=reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr,0x2c00000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
    if(!g_base)return 2;
    g_shared=&journalShared;g_gameThread=GetCurrentThreadId();Setup();Sample();
    bool distinct[1024]{};distinct[journal::HintSlot]=true;
    for(unsigned slot:journal::RecordSlots){Check(slot<1024&&!distinct[slot]&&Valid(slot),"unique, valid per-game slot");distinct[slot]=true;}
    Check(StateOf(14)==journal::Hidden&&Value(259)==0,"no recorded story or game state");
    SetStory(0x4837);Sample();Check(StateOf(14)==journal::Revealed&&Value(259)==0,"global reveal is not an open task");
    Setup();SetStory(0x08b0);Sample();Check(StateOf(14)==journal::Hidden,"job needs a nonzero record kind to register");
    Rec(14).kind=1;Rec(14).value=777;Sample();Check(StateOf(14)==journal::Open&&Value(259)==((1ULL<<38)|15),"registered job without a record");
    Rec(14).kind=4;
    for(unsigned ticks:{0u,1u,839u,840u,841u,UINT32_MAX}){
        Rec(14).value=ticks;Sample();Check(StateOf(14)==(ticks<=840?journal::Achieved:journal::Open),"mail target boundaries at 60 ticks/second");
        Check(uint32_t(Value(journal::RecordSlots[14]))==ticks,"all raw record bits survive transmission");
    }
    Rec(16).kind=6;Rec(16).value=6;Sample();Check(StateOf(16)==journal::Open,"six swings misses fewer than six");
    Rec(16).value=5;Sample();Check(StateOf(16)==journal::Achieved,"five swings clears the cap inclusively");
    Rec(15).kind=3;Rec(15).value=99;Sample();Check(StateOf(15)==journal::Open,"99 points below a 100-point goal");
    Rec(15).value=100;Sample();Check(StateOf(15)==journal::Achieved,"exactly 100 points meets goal");
    Setup();SetStory(0x61);Rec(0).kind=2;Rec(0).value=3;Sample();Check(StateOf(0)==journal::Hidden,"Olympus cup uses separate local flags");
    SetLocal(0x61);Sample();Check(StateOf(0)==journal::Open&&Value(journal::RecordSlots[0])==((1ULL<<40)|(2ULL<<32)|3),"unfinished cup preserves achieved round");
    Rec(0).kind=3;Rec(0).value=2000;Sample();Check(StateOf(0)==journal::Achieved,"cup can be cleared with score");
    Setup();SetStory(0x08f5);SetStory(0x10c3);At<uint16_t>(0x717008)=4;Sample();
    Check(StateOf(34)==journal::Open&&StateOf(36)==journal::Open&&Value(259)==37,"Mushrooms need only story; current chapter wins");
    At<uint16_t>(0x717008)=11;Sample();Check(Value(259)==35,"first available original task is fallback");
    Rec(34).kind=255;Rec(36).kind=255;Sample();Check(!Valid(journal::RecordSlots[34])&&!Valid(259)&&Valid(journal::RecordSlots[14]),"unknown records leave independent tasks readable");
    Rec(36).kind=1;Sample();Check(Value(259)==((1ULL<<38)|37),"a known open task survives an invalid sibling");
    Setup();for(const auto& q:journal::Quests){
        if(q.status&1)SetStory(q.gate);else SetLocal(q.gate);
        Rec(q.game).kind=q.timeGoal?4:static_cast<BYTE>(q.game==16?6:3);
        Rec(q.game).value=q.timeGoal?q.target*60u:q.target;
    }
    Sample();for(const auto& q:journal::Quests)Check(StateOf(q.game)==journal::Achieved,"every retail target equality compares in its own unit");
    Check(Value(259)==0,"all complete suppresses recommendations");
    using Clock=std::chrono::steady_clock;auto begin=Clock::now();
    for(unsigned i=0;i<200;++i)Sample();
    std::printf("40 retail targets: %.5f ms mean across 200 synthetic publications.\n",
        std::chrono::duration<double,std::milli>(Clock::now()-begin).count()/200);
    for(const auto& pin:journal::Decisions){Setup();At<BYTE>(pin.rva)^=1;ExpectNone("changed original predicate hides data");}
    for(unsigned block:{unsigned(gameplay_state::Transition),unsigned(gameplay_state::NoPlayer),unsigned(gameplay_state::Loading)}){
        Setup();scene.blockers=block;ExpectNone("unstable field state");
    }
    const auto races=std::initializer_list<void(*)()>{[]{Rec(14).value=1;},[]{SetStory(0x08b0);},[]{SetLocal(0x61);},
        []{++At<uint16_t>(0x717008);},[]{++At<uintptr_t>(0x2a105d0);},[]{At<uintptr_t>(0x2ae9fa8)=1;},
        []{At<uint64_t>(0x9a98b0)=0;}};
    for(auto race:races){Setup();journal::afterCapture=race;ExpectNone("changing source suppresses complete publication");}
    VirtualFree(reinterpret_cast<void*>(g_base),0,MEM_RELEASE);
    std::printf("%u checks, %u failures. Synthetic gameplay memory only.\n",checks,failures);
    return failures?1:0;
}

