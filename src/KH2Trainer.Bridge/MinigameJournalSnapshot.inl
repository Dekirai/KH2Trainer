#pragma once
namespace minigame_journal {
constexpr unsigned GameCount=40, HintSlot=259;
constexpr uintptr_t RecordRva=0x9ad664, StoryRva=0x9ab540, LocalFlagRva=0x9abc40;
struct Quest { unsigned char game,chapter; uint16_t status,gate,target; bool timeGoal; };
#include "MinigameJournalRows.inl"
static_assert(_countof(RecordSlots)==GameCount && _countof(Quests)==GameCount);
struct Record { BYTE kind,reserved[3]; uint32_t value; };
static_assert(sizeof(Record)==8 && offsetof(Record,value)==4);
struct Saved { Record records[GameCount]; uint32_t story[19*8],local[4]; };
enum Progress : unsigned { Hidden,Open,Achieved,Revealed };
constexpr treasure_progress::Pin Decisions[]={
    {0x33c630,480,0xd24598b9acd3ce36ULL}, {0x3e6690,15,0x5af6cc52ececfc65ULL},
    {0x1575d0,102,0xc972215f91463e3bULL}, {0x3e38f0,32,0x488ba1bd34c628d5ULL},
    {0x39a980,62,0x09b0ae7f46e1eeb7ULL}, {0x2f5db0,10,0x602138d65fad0343ULL},
};
bool OriginalCode() {
    for(const auto& pin:Decisions) {
        const auto* code=reinterpret_cast<const BYTE*>(g_base+pin.rva);
        uint64_t hash=14695981039346656037ULL;
        for(unsigned n=0;n<pin.length;++n) hash=treasure_progress::HashByte(hash,code[n]);
        if(hash!=pin.hash) return false;
    }
    return true;
}
bool Story(const Saved& save,unsigned flag) {
    return (save.story[8*(flag>>10)+((flag&1023)>>5)]&(1u<<(flag&31)))!=0;
}
Progress State(const Quest& q,const Saved& save) {
    const Record& r=save.records[q.game];
    const bool gate=(q.status&1) ? Story(save,q.gate) : (save.local[q.gate>>5]&(1u<<(q.gate&31)))!=0;
    if(!gate || ((q.status&4) && !r.kind)) return Story(save,0x4837)?Revealed:Hidden;
    if(r.kind<2) return Open;
    const uint32_t score=r.kind==4 ? r.value/60+(r.value%60!=0) : r.value;
    const bool achieved=(q.status&0x100) ? score<=q.target : score>=q.target;
    return achieved?Achieved:Open;
}
uint64_t Packed(const Record& r,Progress state) {
    // All 32 raw score bits survive the double transport. The journal hides
    // values below rank 2 and keeps spoiler-only entries visually distinct.
    const bool shown=state==Open || state==Achieved;
    return (uint64_t(state)<<40) | (shown ? (uint64_t(r.kind)<<32) : 0) | (shown && r.kind>=2 ? r.value : 0u);
}
uint64_t Hint(const Record& r,unsigned game) {
    return (uint64_t(r.kind)<<38)|(uint64_t(r.kind>=2?r.value:0)<<6)|(game+1);
}
#ifdef KH2_MINIGAME_JOURNAL_TESTS
void (*afterCapture)()=nullptr;
#endif
bool SameSave(const Saved& sample) {
    return !memcmp(sample.records,&At<Record>(RecordRva),sizeof(sample.records))
        && !memcmp(sample.story,&At<uint32_t>(StoryRva),sizeof(sample.story))
        && !memcmp(sample.local,&At<uint32_t>(LocalFlagRva),sizeof(sample.local));
}
void Snapshot(const TrainerContext& c,const gameplay_state::State& game) {
    if(!c.sceneReady || c.base!=g_base || !g_base || !game.known || !c.player ||
       (game.blockers&(gameplay_state::Unknown|gameplay_state::Transition|gameplay_state::NoPlayer|gameplay_state::Loading))) return;
    if(!rescue_features::ContextReady(c) || c.player!=At<uintptr_t>(0x2a105d0) || !OriginalCode()) return;
    const auto location=At<uint16_t>(0x717008);
    const int chapter=treasure_progress::Chapter(location&255);
    Saved sample;
    memcpy(sample.records,&At<Record>(RecordRva),sizeof(sample.records));
    memcpy(sample.story,&At<uint32_t>(StoryRva),sizeof(sample.story));
    memcpy(sample.local,&At<uint32_t>(LocalFlagRva),sizeof(sample.local));
    uint64_t values[GameCount]{}, hint=0;
    bool valid[GameCount]{}, inChapter=false, unknownOpen=false;
    for(const auto& q:Quests) {
        const Record& r=sample.records[q.game];
        const Progress progress=State(q,sample);
        if(r.kind>6 && (progress==Open || progress==Achieved)) {
            unknownOpen=true;
            continue;
        }
        valid[q.game]=true;
        values[q.game]=Packed(r,progress);
        if(progress!=Open) continue;
        const bool local=q.chapter==chapter;
        if(!hint || (local && !inChapter)) { hint=Hint(r,q.game);inChapter=local; }
    }
#ifdef KH2_MINIGAME_JOURNAL_TESTS
    if(afterCapture) afterCapture();
#endif
    if(c.player!=At<uintptr_t>(0x2a105d0) || location!=At<uint16_t>(0x717008) || At<uintptr_t>(0x2ae9fa8) ||
       !rescue_features::ContextReady(c) || !SameSave(sample)) return;
    for(unsigned i=0;i<GameCount;++i) if(valid[i]) SnapshotValue(RecordSlots[i],double(values[i]));
    if(hint || !unknownOpen) SnapshotValue(HintSlot,double(hint));
}
void Capabilities() {
    for(unsigned slot:RecordSlots) SupportCapability(slot);
    SupportCapability(HintSlot);
}
}
