#pragma once
// The loaded battle level can be fixed by ARD or retained from before a progress
// event. Publish it separately from the flags used to compute regular world levels.
namespace world_level {
constexpr unsigned Slot=1015;
constexpr uintptr_t Flags=0x9acfd4, Override=0x2a0f834, Modifiers=0x2ae5948, Cache=0x2ae5950;
constexpr uintptr_t Source=0x2ae5968, Active=0x2ae5970, Levels=0x2ae5978, ActiveRow=0x2ae5980;
constexpr uint32_t FlagMask=0x1ffdffu; // row IDs 0..20, except 9
constexpr unsigned ModBytes=8+20*32, LevelBytes=99*12;
constexpr uint64_t RetailBtlv=0x606ed893c689f810ULL, RetailLvpm=0x1c87c028ab6e2095ULL;
constexpr treasure_progress::Pin Decisions[]={
    {0x3ee1d0,578,0xce83b018d10c74ebULL}, // BTLV sum, fallback 1, fixed-level selection
    {0x3ee490,8,0x51ab1014ac1fb9d2ULL}, {0x3ee8d0,8,0x3337d01656c0c4beULL},
    {0x3ee8e0,29,0x58f387f78c9773f8ULL}, // LVPM row selection
    {0x3a23a4,11,0x1eb3f181bb922d82ULL}, {0x3a2a27,9,0xa7b978028cc70be8ULL},
    {0x4109fa,18,0x476f94fe90ee33cbULL} // pre-multiplier EXP at LVPM +10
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
struct Sample {
    uintptr_t btlv=0,lvpm=0;
    uint32_t flags=0,active=0,fixedLevel=0;
    BYTE room[10]{};
    BYTE cached=0;
};
bool Capture(const TrainerContext& c,Sample& s) {
    if(!rescue_features::ContextReady(c) || !c.player || c.player!=At<uintptr_t>(0x2a105d0)
       || At<uintptr_t>(0x2ae9fa8)) return false;
    memcpy(s.room,&At<BYTE>(0x717008),sizeof s.room);
    if(s.room[0]<2 || s.room[0]>18 || s.room[0]==3 || s.room[0]==15 || s.room[1]>=64) return false;
    s.btlv=At<uintptr_t>(Modifiers);
    s.lvpm=At<uintptr_t>(Levels);
    if((s.btlv&3) || (s.lvpm&1) || !player_role::Range(s.btlv,ModBytes) ||
       !player_role::Range(s.lvpm,LevelBytes)) return false;
    s.flags=At<uint32_t>(Flags);
    s.active=At<uint32_t>(Active);
    s.fixedLevel=At<uint32_t>(Override);
    if(s.active<1 || s.active>99 || At<uintptr_t>(ActiveRow)!=s.lvpm+12u*(s.active-1u)) return false;
    const auto source=At<uintptr_t>(Source);
    if(s.fixedLevel) return !source && s.fixedLevel==s.active;
    if(source!=g_base+Cache) return false;
    s.cached=At<BYTE>(Cache+s.room[0]);
    return s.active==(s.cached?s.cached:1u);
}
#ifdef KH2_WORLD_LEVEL_TESTS
void (*afterCapture)()=nullptr;
#endif
void Snapshot(const TrainerContext& c,const gameplay_state::State& game) {
    if(!game.known || (game.role!=player_role::Sora && game.role!=player_role::Roxas)
       || (game.blockers&(gameplay_state::Unknown|gameplay_state::Loading|gameplay_state::NoPlayer|gameplay_state::Transition|gameplay_state::Dead))) return;
    Sample a{},b{};
    if(!Capture(c,a) || !OriginalCode()) return;
    BYTE mods[ModBytes],levels[LevelBytes];
    memcpy(mods,reinterpret_cast<const void*>(a.btlv),sizeof mods);
    memcpy(levels,reinterpret_cast<const void*>(a.lvpm),sizeof levels);
    if(Hash(mods,ModBytes)!=RetailBtlv || Hash(levels,LevelBytes)!=RetailLvpm) return;
#ifdef KH2_WORLD_LEVEL_TESTS
    if(afterCapture) afterCapture();
#endif
    if(!Capture(c,b) || a.btlv!=b.btlv || a.lvpm!=b.lvpm || a.flags!=b.flags || a.active!=b.active ||
       a.fixedLevel!=b.fixedLevel || a.cached!=b.cached || memcmp(a.room,b.room,sizeof a.room) ||
       memcmp(mods,reinterpret_cast<const void*>(b.btlv),sizeof mods) ||
       memcmp(levels,reinterpret_cast<const void*>(b.lvpm),sizeof levels)) return;
    // 40 bits are exact even at the largest world, room and level.
    const uint64_t packed=(a.flags&FlagMask)|(uint64_t(a.active)<<21)|(uint64_t(a.fixedLevel!=0)<<28)
        |(uint64_t(a.room[0])<<29)|(uint64_t(a.room[1])<<34);
    SnapshotValue(Slot,double(packed));
}
void Capabilities() { SupportCapability(Slot); }
}
