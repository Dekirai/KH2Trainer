#pragma once
// Read-only accessory menu comparison. No gear command or retained player pointer.
namespace accessory_ap {
using field_snapshot::Read;
constexpr unsigned Slot=641;
struct Pin { unsigned rva,length; uint64_t hash; };
struct Accessory { unsigned index,statIndex,stock,title; uint64_t item,stat; };
#include "AccessoryRows.inl"
static_assert(_countof(Catalog)==33);
void Capabilities(){ for(unsigned i=Slot;i<=Slot+6;++i) SupportCapability(i); }
bool OriginalCode() {
    field_snapshot::SampleRegions pages{};
    for(const auto& pin:Decisions) {
        const auto address=g_base+pin.rva;
        if(!pages.Covers(address,pin.length) ||
           world_level::Hash(reinterpret_cast<const BYTE*>(address),pin.length)!=pin.hash) return false;
    }
    return true;
}
struct Reading {
    uintptr_t items=0,stats=0;
    uint64_t words[7]{};
    WORD abilities[80]{};
};
static_assert(sizeof(Reading)==232);
#ifdef KH2_ACCESSORY_TESTS
void (*afterCapture)()=nullptr;
#endif
bool Capture(const TrainerContext& c,const gameplay_state::State& game,Reading& s) {
    if(!g_base || c.base!=g_base || !c.sceneReady || !c.player || !c.status ||
       At<uint64_t>(progression::SaveRva)!=0x0000003A4A32484BULL || At<uintptr_t>(0x2AE9FA8) ||
       c.player!=At<uintptr_t>(0x2A105D0) || At<BYTE>(0x9ACDD4)) return false;
    field_snapshot::SampleRegions pages{};
    const auto character=progression::Character(c,1);
    if(!pages.Covers(c.player,1480) || !pages.Covers(c.status,632) ||
       Read<uintptr_t>(c.player,1472)!=c.status || DecodePacked(Read<uint32_t>(c.status,616))!=c.player ||
       Read<unsigned>(c.status,608)!=game.characterId || DecodePacked(Read<uint32_t>(c.status,592))!=character ||
       Read<uint32_t>(c.status,596)) return false;
    s.items=At<uintptr_t>(0x2A25370);
    s.stats=At<uintptr_t>(0x2AEA8A0);
    if(!pages.Covers(s.items,8+535*24) || !pages.Covers(s.stats,8+151*16) ||
       Read<int>(s.items,4)!=535 || Read<int>(s.stats,4)!=151) return false;
    // ITEM lookup is linear, STAT lookup is binary. Reject duplicate or unsorted inputs.
    WORD indices[602]{};
    for(unsigned i=0;i<535;++i) {
        const auto id=Read<WORD>(s.items,8+24*i);
        if(id>=_countof(indices) || indices[id]) return false;
        indices[id]=WORD(i+1);
    }
    for(unsigned i=1;i<151;++i)
        if(Read<WORD>(s.stats,8+16*(i-1))>=Read<WORD>(s.stats,8+16*i)) return false;
    const auto bag=g_base+progression::SaveRva+progression::Stock;
    for(unsigned i=0;i<_countof(Catalog);++i) {
        const auto& row=Catalog[i];
        const auto item=s.items+8+24*row.index;
        const auto stat=s.stats+8+16*row.statIndex;
        if(Read<uint64_t>(item,0)!=row.item || Read<WORD>(item,8)!=row.title ||
           Read<WORD>(item,18)!=row.stock || Read<uint64_t>(stat,0)!=row.stat) return false;
        const auto count=Read<BYTE>(bag,row.stock);
        if(count>99) return false;
        s.words[i/7]|=uint64_t(count)<<(7*(i%7));
    }
    const auto slots=Read<BYTE>(character,17);
    if(slots>8) return false;
    s.words[5]=uint64_t(slots)<<48;
    const unsigned base=Read<WORD>(c.status,406), maximum=Read<WORD>(c.status,398);
    unsigned sum=base,used=0;
    for(unsigned i=0;i<slots;++i) {
        const auto id=Read<WORD>(character,36+2*i);
        if(!id) continue;
        unsigned n=0;
        while(n<_countof(Catalog) && WORD(Catalog[n].item)!=id) ++n;
        if(n==_countof(Catalog)) return false;
        sum+=unsigned(Catalog[n].stat>>56);
        s.words[5]|=uint64_t(n+1)<<(6*i);
    }
    if(base>199 || maximum!=sum) return false;
    memcpy(s.abilities,reinterpret_cast<const void*>(character+84),sizeof s.abilities);
    for(auto raw:s.abilities) {
        if(!(raw&0x8000) || !(raw&0x7fff)) continue;
        const unsigned id=raw&0x7fff;
        if(id>=_countof(indices) || !indices[id]) return false;
        const auto item=s.items+8+24*(indices[id]-1);
        if(Read<BYTE>(item,2)!=19) return false;
        used+=Read<BYTE>(item,7);
    }
    s.words[6]=base|(uint64_t(maximum)<<16)|(uint64_t(used)<<32);
    return true;
}
void Snapshot(const TrainerContext& c,const gameplay_state::State& game) {
    if(!game.known || game.form!=0 || (game.role!=player_role::Sora && game.role!=player_role::Roxas) ||
       (game.role==player_role::Sora ? game.characterId!=1 : game.characterId!=14) ||
       (game.blockers & (gameplay_state::Unknown|gameplay_state::Loading|gameplay_state::Transition|
                         gameplay_state::NoPlayer|gameplay_state::Dead))) return;
    Reading a{},b{};
    if(!Capture(c,game,a) || !OriginalCode()) return;
#ifdef KH2_ACCESSORY_TESTS
    if(afterCapture) afterCapture();
#endif
    if(!Capture(c,game,b) || memcmp(&a,&b,sizeof a)) return;
    for(unsigned i=0;i<7;++i) SnapshotValue(Slot+i,static_cast<double>(a.words[i]));
}
}
