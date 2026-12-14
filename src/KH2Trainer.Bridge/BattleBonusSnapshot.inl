#pragma once
// Mission rewards and shared, once-per-save bonus bits. See battle-bonuses-20261212.
// Runs with the existing game-thread publication. No callbacks or game writes.
namespace battle_bonus {
constexpr unsigned LowSlot=1013, HighSlot=1014;
constexpr uintptr_t Table=0x2ae58f8, Status=0x9acfb4, Difficulty=0x9abd48;
constexpr unsigned TableBytes=8+179*16;
constexpr uint64_t RetailBons=0x7ff2576be4fd8c03ULL;
constexpr treasure_progress::Pin Decisions[]={
    {0x3a41f7,21,0x8d199ad86ab8fdb2ULL},  // descriptor + 13 to reward routine
    {0x3edc70,8,0x0f7f304ac820f6aaULL},  // original table binding
    {0x3edca0,210,0x0c38032eb721dd95ULL},// lookup and shared save flag
    {0x3edfc7,408,0x5fbc336b20417041ULL} // difficulty, stats, slots, both items
};
uint64_t Hash(const BYTE* data,unsigned length) {
    uint64_t h=14695981039346656037ULL;
    for(unsigned i=0;i<length;++i) h=treasure_progress::HashByte(h,data[i]);
    return h;
}
bool OriginalCode() {
    for(const auto& p:Decisions)
        if(Hash(reinterpret_cast<const BYTE*>(g_base+p.rva),p.length)!=p.hash) return false;
    return true;
}
bool Context(const TrainerContext& c) {
    return rescue_features::ContextReady(c) && c.player && c.player==At<uintptr_t>(0x2a105d0)
        && !At<uintptr_t>(0x2ae9fa8);
}
struct Sample {
    uint32_t bits[3]{}, difficulty=0;
    uintptr_t table=0;
    BYTE room[10]{};
    unsigned active=0, bonus=0;
    mission_features::View view{};
};
bool Capture(const TrainerContext& c,Sample& observed) {
    if(!Context(c)) return false;
    observed.difficulty=At<uint32_t>(Difficulty);
    observed.table=At<uintptr_t>(Table);
    if(observed.difficulty>3 || (observed.table&3) || !player_role::Range(observed.table,TableBytes)) return false;
    memcpy(observed.bits,&At<uint32_t>(Status),sizeof observed.bits);
    memcpy(observed.room,&At<BYTE>(0x717008),sizeof observed.room);
    if(!At<uintptr_t>(mission_features::kMission)) return true;
    auto& view=observed.view;
    if(!mission_features::ReadView(c,view) || memcmp(view.room,observed.room,sizeof view.room)) return false;
    if(view.phase!=1) return true;
    const unsigned id=mission_features::Field<uint16_t>(view.descriptor,2);
    const unsigned bonus=mission_features::Field<BYTE>(view.descriptor,13);
    if(id!=view.id || bonus>73) return false;
    if(!bonus) return true;
    if(!id || id>1023) return false;
    observed.active=id;
    observed.bonus=bonus;
    return true;
}
#ifdef KH2_BATTLE_BONUS_TESTS
void (*afterCapture)()=nullptr;
#endif
void Snapshot(const TrainerContext& c,const gameplay_state::State& game) {
    if(!game.known || (game.role!=player_role::Sora && game.role!=player_role::Roxas)
       || (game.blockers&(gameplay_state::Unknown|gameplay_state::Loading|gameplay_state::NoPlayer|gameplay_state::Transition))) return;
    Sample a{},b{};
    if(!Capture(c,a) || !OriginalCode()) return;
    BYTE stable[TableBytes];
    memcpy(stable,reinterpret_cast<const void*>(a.table),sizeof stable);
    if(Hash(stable,TableBytes)!=RetailBons) return;
#ifdef KH2_BATTLE_BONUS_TESTS
    if(afterCapture) afterCapture();
#endif
    if(!Capture(c,b) || a.table!=b.table || a.difficulty!=b.difficulty || a.active!=b.active || a.bonus!=b.bonus ||
       memcmp(a.bits,b.bits,sizeof a.bits) || memcmp(a.room,b.room,sizeof a.room) ||
       !mission_features::SameView(a.view,b.view) || memcmp(stable,reinterpret_cast<const void*>(b.table),sizeof stable)) return;
    // 48 and 45 significant bits respectively. Every integer is exact as a double.
    const uint64_t low=a.bits[0]|(uint64_t(a.bits[1]&0xffff)<<32);
    const uint64_t high=(a.bits[1]>>16)|(uint64_t(a.bits[2]&0x3ff)<<16)|(uint64_t(a.difficulty)<<26)|
        (uint64_t(a.active)<<28)|(uint64_t(a.bonus)<<38);
    SnapshotValue(LowSlot,double(low));
    SnapshotValue(HighSlot,double(high));
}
void Capabilities() {
    SupportCapability(LowSlot);
    SupportCapability(HighSlot);
}
}
