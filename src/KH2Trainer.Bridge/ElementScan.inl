#pragma once
// One publication with the manual damage inspector. No command handler or actor retention.
namespace element_scan {
using field_snapshot::Read;
constexpr unsigned Slot=109;
struct Pin { unsigned rva,length; uint64_t hash; };
constexpr Pin Decisions[]={
#include "ElementScanPins.inl"
};
bool OriginalCode() {
    field_snapshot::SampleRegions pages{};
    for(const auto& pin:Decisions) {
        const auto address=g_base+pin.rva;
        if(!pages.Covers(address,pin.length)) return false;
        uint64_t hash=14695981039346656037ULL;
        for(unsigned i=0;i<pin.length;++i) hash=treasure_progress::HashByte(hash,Read<BYTE>(address,i));
        if(hash!=pin.hash) return false;
    }
    return true;
}
#ifdef KH2_ELEMENT_SCAN_TESTS
void (*afterCapture)()=nullptr;
#endif
bool Capture(const TrainerContext& c,const gameplay_state::State& game,
             const damage_tuning::Observation& target,uint64_t& word) {
    // Resolve already validated the complete actor list on this game-thread update.
    // Re-check the identities and exact bytes paired with the published values.
    field_snapshot::SampleRegions memory{};
    uintptr_t row=0;
    if(!combat::PlayerReady(c,true) || At<int>(combat::LockRva)!=2 || At<uint32_t>(combat::LockRva+12) ||
       At<uintptr_t>(combat::LockRva+56)!=c.player || Read<uintptr_t>(c.player,3528)!=c.base+combat::LockRva ||
       DecodePacked(At<uint32_t>(combat::LockRva+4))!=target.actor || !memory.Covers(target.actor,3408) ||
       !memory.Covers(target.status,632) || Read<uintptr_t>(target.actor,1472)!=target.status ||
       DecodePacked(Read<uint32_t>(target.status,616))!=target.actor ||
       (Read<unsigned>(target.actor,1736)&0x12)!=0x12 || (Read<unsigned>(target.actor,288)&0x10080000) ||
       (Read<unsigned>(target.actor,2488)&4) || Read<int>(target.status,0)<=0 ||
       !damage_tuning::EnemyRow(target.status,row) || row!=target.row ||
       Read<unsigned>(c.status,608)!=game.characterId || Read<int>(target.status,612)<=0) return false;
    const auto matches=[](unsigned slot,unsigned expected) {
        return (g_shared->validValues[slot/64] & (uint64_t(1)<<(slot%64))) && g_shared->values[slot]==expected;
    };
    if(!matches(294,Read<WORD>(row,0)) || !matches(296,Read<unsigned>(target.status,612))) return false;
    for(unsigned i=0;i<7;++i) if(!matches(279+i,Read<BYTE>(target.status,424+i))) return false;
    word=Read<WORD>(c.status,536) | (uint64_t(Read<WORD>(c.status,538))<<16) |
        (uint64_t(Read<WORD>(c.status,540))<<32);
    return true;
}
void Snapshot(const TrainerContext& c,const gameplay_state::State& game,const damage_tuning::Observation& target) {
    if(!target.row || !g_base || c.base!=g_base || !game.known ||
       (game.role!=player_role::Sora && game.role!=player_role::Roxas) ||
       (game.blockers & (gameplay_state::Unknown|gameplay_state::Loading|gameplay_state::Transition|
                         gameplay_state::NoPlayer|gameplay_state::Dead))) return;
    uint64_t first=0,second=0;
    if(!Capture(c,game,target,first) || !OriginalCode()) return;
#ifdef KH2_ELEMENT_SCAN_TESTS
    if(afterCapture) afterCapture();
#endif
    if(Capture(c,game,target,second) && second==first) SnapshotValue(Slot,static_cast<double>(first));
}
}
