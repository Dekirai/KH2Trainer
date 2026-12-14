#pragma once
// Shared EXP, separate character levels. No game functions are called by this publisher.
namespace party_levels {
using field_snapshot::Read;
constexpr unsigned Slot=363;
#include "PartyLevelRows.inl"
void Capabilities() { for(unsigned i=Slot;i<=Slot+2;++i) SupportCapability(i); }
bool OriginalCode() {
    field_snapshot::SampleRegions pages{};
    for(const auto& pin:Decisions) {
        const auto address=g_base+pin.rva;
        if(!pages.Covers(address,pin.length) ||
           world_level::Hash(reinterpret_cast<const BYTE*>(address),pin.length)!=pin.hash) return false;
    }
    return true;
}
struct Sample {
    uintptr_t table=0, map=0, script=0;
    uint64_t words[3]{};
    unsigned exp=0;
    BYTE room[10]{}, party[4]{};
    WORD models[18]{};
};
bool Capture(const TrainerContext& c,const gameplay_state::State& game,Sample& s) {
    if(!g_base || c.base!=g_base || !c.sceneReady || !c.player || !c.status ||
       At<uint64_t>(progression::SaveRva)!=0x0000003A4A32484BULL || At<uintptr_t>(0x2AE9FA8) ||
       c.player!=At<uintptr_t>(0x2A105D0)) return false;
    field_snapshot::SampleRegions pages{};
    if(!pages.Covers(c.player,1480) || !pages.Covers(c.status,632) ||
       Read<uintptr_t>(c.player,1472)!=c.status || DecodePacked(Read<uint32_t>(c.status,616))!=c.player ||
       Read<unsigned>(c.status,608)!=game.characterId) return false;
    memcpy(s.room,&At<BYTE>(0x717008),sizeof s.room);
    const unsigned world=s.room[0], difficulty=At<unsigned>(0x9ABD48);
    if(world<2 || world>18 || world==3 || world==15 || s.room[1]>=64 || difficulty>3) return false;
    s.table=At<uintptr_t>(0x2AE58A8);
    if((s.table&3) || !pages.Covers(s.table,sizeof OriginalTable) ||
       memcmp(reinterpret_cast<const void*>(s.table),OriginalTable,sizeof OriginalTable)) return false;
    s.exp=At<unsigned>(0x9ACF90);
    if(s.exp>9999999) return false;
    const unsigned path=Read<BYTE>(progression::Character(c,1),14);
    if(path>2) return false;
    for(unsigned i=0;i<13;++i) {
        const unsigned level=Read<BYTE>(progression::Character(c,i+1),15);
        if(level>99 || (!i && !level)) return false;
        s.words[i/7]|=uint64_t(level)<<(7*(i%7));
    }
    memcpy(s.models,&At<WORD>(0x2A25300),sizeof s.models);
    memcpy(s.party,&At<BYTE>(0x9ACDE4+4*world),sizeof s.party);
    unsigned leader=0,guest=6;
    if(!party_gate::CostumeCharacter(pages,0,leader) || leader!=game.characterId ||
       (leader!=1 && leader!=14)) return false;
    if(world==8 && (!party_gate::CostumeCharacter(pages,3,guest) || (guest!=6 && guest!=15))) return false;
    // In the Land of Dragons the game looks up selector 3 to distinguish Ping from Mulan.
    s.words[1]|=(uint64_t(difficulty==3)<<42)|(uint64_t(path)<<43)|(uint64_t(leader==14)<<45)|
                (uint64_t(guest==15)<<46);
    unsigned seen=0;
    for(unsigned i=0;i<4;++i) {
        unsigned member=0;
        if(!party_gate::CostumeCharacter(pages,s.party[i]&31u,member) || member>15) return false;
        if(!member) continue;
        const unsigned index=progression::CharacterIndex(member);
        if((index==1 && member!=leader) || (index==6 && member!=guest) || (seen&(1u<<index))) return false;
        seen|=1u<<index;
        s.words[2]|=uint64_t(member)<<(4*i);
    }
    if(!(seen&2u)) return false;
    s.map=At<uintptr_t>(0x2A0FF68);
    if(s.map) {
        if(!pages.Covers(s.map,16)) return false;
        s.script=Read<uintptr_t>(s.map,8);
        if(!pages.Covers(s.script,6)) return false;
        if(Read<WORD>(s.script,4)&0x400) s.words[2]|=1ull<<16;
    }
    if(Read<unsigned>(c.status,476)&0x100000) s.words[2]|=1ull<<17;
    s.words[2]|=uint64_t(world)<<18;
    return true;
}
#ifdef KH2_PARTY_LEVEL_TESTS
void (*afterCapture)()=nullptr;
#endif
bool Same(const Sample& a,const Sample& b) {
    return a.table==b.table && a.map==b.map && a.script==b.script && a.exp==b.exp &&
        !memcmp(a.words,b.words,sizeof a.words) && !memcmp(a.models,b.models,sizeof a.models) &&
        !memcmp(a.room,b.room,sizeof a.room) && !memcmp(a.party,b.party,sizeof a.party);
}
void Snapshot(const TrainerContext& c,const gameplay_state::State& game) {
    if(!game.known || (game.role!=player_role::Sora && game.role!=player_role::Roxas) ||
       (game.role==player_role::Sora ? game.characterId!=1 : game.characterId!=14) ||
       (game.blockers&(gameplay_state::Unknown|gameplay_state::Loading|gameplay_state::Transition|
                      gameplay_state::NoPlayer|gameplay_state::Dead))) return;
    Sample a{},b{};
    if(!Capture(c,game,a) || !OriginalCode()) return;
#ifdef KH2_PARTY_LEVEL_TESTS
    if(afterCapture) afterCapture();
#endif
    if(!Capture(c,game,b) || !Same(a,b)) return;
    const auto matches=[](unsigned slot,unsigned expected) {
        return (g_shared->validValues[slot/64]&(uint64_t(1)<<(slot%64))) && g_shared->values[slot]==expected;
    };
    if(!matches(81,a.exp) || !matches(66,a.room[0]) || !matches(67,a.room[1])) return;
    for(unsigned i=0;i<4;++i) if(!matches(62+i,a.party[i])) return;
    for(unsigned i=0;i<3;++i) SnapshotValue(Slot+i,static_cast<double>(a.words[i]));
}
}
