#pragma once
// XP forecast for the existing damage inspector's manual target. Never performs a game call.
namespace enemy_exp {
using field_snapshot::Read;
constexpr unsigned Slot=173;
#include "EnemyExperienceRows.inl"
bool OriginalCode() {
    field_snapshot::SampleRegions pages{};
    for (const auto& pin:Decisions) {
        const auto address=g_base+pin.rva;
        if(!pages.Covers(address,pin.length)) return false;
        uint64_t hash=14695981039346656037ULL;
        for(unsigned i=0;i<pin.length;++i) hash=treasure_progress::HashByte(hash,Read<BYTE>(address,i));
        if(hash!=pin.hash)return false;
    }
    return true;
}
struct Reading {
    uintptr_t table=0, levels=0, object=0, hero=0, map=0, params=0, mapData=0;
    uint64_t word=0;
    unsigned total=0, playerHp=0, maxHp=0, param=0, leader=0, leaderObject=0;
};
static_assert(sizeof(Reading)==88); // Stable byte comparison with no padding.
#ifdef KH2_ENEMY_XP_TESTS
void (*afterCapture)()=nullptr;
#endif
bool Capture(const TrainerContext& c,const gameplay_state::State& game,const damage_tuning::Observation& target,Reading& s) {
    // Same update, no saved pointers and no second walk of the actor list.
    field_snapshot::SampleRegions memory{};
    if(!combat::PlayerReady(c,true) || At<uint64_t>(progression::SaveRva)!=0x0000003A4A32484BULL ||
       At<int>(combat::LockRva)!=2 || At<uint32_t>(combat::LockRva+12) ||
       At<uintptr_t>(combat::LockRva+56)!=c.player || Read<uintptr_t>(c.player,3528)!=c.base+combat::LockRva ||
       DecodePacked(At<uint32_t>(combat::LockRva+4))!=target.actor || !memory.Covers(target.actor,3408) ||
       !memory.Covers(target.status,632) || Read<uintptr_t>(target.actor,1472)!=target.status ||
       DecodePacked(Read<uint32_t>(target.status,616))!=target.actor ||
       DecodePacked(Read<uint32_t>(target.status,624))!=target.row ||
       (Read<unsigned>(target.actor,1736)&0x12)!=0x12 || (Read<unsigned>(target.actor,288)&0x10080000) ||
       (Read<unsigned>(target.actor,2488)&4) || Read<int>(target.status,0)<=0) return false;
    s.table=At<uintptr_t>(damage_tuning::EnemyParamsRva);
    if(!memory.Covers(s.table,8+229*92) || Read<unsigned>(s.table,0)!=2 || Read<int>(s.table,4)!=229 ||
       target.row<s.table+8 || target.row-s.table-8>=229*92 || (target.row-s.table-8)%92) return false;
    const unsigned index=static_cast<unsigned>((target.row-s.table-8)/92);
    s.param=Read<WORD>(target.row,0);
    const unsigned rate=Read<WORD>(target.row,86);
    if(((s.param<<16)|rate)!=RateRows[index]) return false;
    s.object=DecodePacked(Read<uint32_t>(target.actor,8));
    s.hero=DecodePacked(Read<uint32_t>(c.player,8));
    if(!player_role::ObjectMember(s.object) || !player_role::ObjectMember(s.hero)) return false;
    const unsigned objectId=Read<unsigned>(s.object,0);
    const unsigned character=Read<WORD>(s.hero,76);
    s.leaderObject=At<WORD>(0x2A25300);
    if(!objectId || objectId>65535 || character!=game.characterId ||
       character!=Read<unsigned>(c.status,608) || !party_gate::CostumeCharacter(memory,0,s.leader)) return false;
    s.levels=At<uintptr_t>(0x2AE5978);
    const auto active=At<uintptr_t>(0x2AE5980);
    const unsigned level=At<unsigned>(0x2AE5970), difficulty=At<unsigned>(0x9ABD48);
    if(level<1 || level>99 || difficulty>3 || !memory.Covers(s.levels,12*99) ||
       active!=s.levels+12*(level-1) || Read<WORD>(active,10)!=BaseExp[level-1]) return false;
    s.params=At<uintptr_t>(0x2AE5760);
    if(!memory.Covers(s.params,328) || Read<float>(s.params,324)!=0.5f) return false;
    s.map=At<uintptr_t>(0x2A0FF68);
    if(s.map) {
        if(!memory.Covers(s.map,16)) return false;
        s.mapData=Read<uintptr_t>(s.map,8);
        if(!memory.Covers(s.mapData,6)) return false;
    }
    const bool gated=s.mapData && (Read<WORD>(s.mapData,4)&0x400);
    const bool noExp=(Read<unsigned>(c.status,476)&0x100000)!=0;
    const auto factor=Read<BYTE>(c.status,515);
    s.total=At<unsigned>(0x9ACF90);
    if(!factor || s.total>9999999) return false;
    s.playerHp=Read<unsigned>(c.status,0);
    s.maxHp=Read<unsigned>(c.status,4);
    s.word=objectId | (uint64_t(level)<<16) | (uint64_t(rate)<<23) | (uint64_t(factor)<<33) |
        (uint64_t(difficulty==3)<<41) | (uint64_t(s.playerHp*2<=s.maxHp)<<42) |
        (uint64_t(gated)<<43) | (uint64_t(noExp)<<44) | (uint64_t(s.leader!=character)<<45);
    return true;
}
void Snapshot(const TrainerContext& c,const gameplay_state::State& game,const damage_tuning::Observation& target) {
    if(!target.row || !g_base || c.base!=g_base || !game.known ||
       (game.role!=player_role::Sora && game.role!=player_role::Roxas) ||
       (game.blockers & (gameplay_state::Unknown|gameplay_state::Loading|gameplay_state::Transition|
                         gameplay_state::NoPlayer|gameplay_state::Dead))) return;
    Reading a{},b{};
    if(!Capture(c,game,target,a) || !OriginalCode()) return;
#ifdef KH2_ENEMY_XP_TESTS
    if(afterCapture) afterCapture();
#endif
    if(!Capture(c,game,target,b) || memcmp(&a,&b,sizeof(a))) return;
    // Require the same EXP and target parameter that the UI will use with this reading.
    const auto published=[](unsigned slot,unsigned expected) {
        return (g_shared->validValues[slot/64] & (uint64_t(1)<<(slot%64))) && g_shared->values[slot]==expected;
    };
    if(!published(81,a.total) || !published(294,a.param)) return;
    SnapshotValue(Slot,static_cast<double>(a.word));
}
}
