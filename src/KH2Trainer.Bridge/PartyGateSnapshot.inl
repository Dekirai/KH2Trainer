#pragma once
// Pure observations of the retail partner checks, sampled on the game thread.
#include "FieldSnapshotMemory.inl"
namespace party_gate {
using field_snapshot::SampleRegions;
using field_snapshot::Read;
using field_snapshot::Link;
constexpr unsigned AntiSlot=1017, RescueSlot=1018, MaxActors=192;
enum Anti { Ready=0, PartnerBusy=1, PartnerMissing=2, MissionBypass=3 };

struct Pin { unsigned rva, length; uint64_t hash; };
constexpr Pin Code[]={
    {0x400740,234,0xed57dad03f5de558ULL},
    {0x3c38f0,81,0x1c28f45781349cfcULL},
    {0x3c3950,136,0xa75c9cec1a2d7fe2ULL},
    {0x3fc7a0,618,0xf73e0dde2d56d2f5ULL},
    {0x3fce10,162,0x225c5760973de494ULL},
    {0x421d60,553,0x73df2a01e275d74eULL},
    {0x3baad0,80,0x012f7ce604de7656ULL},
    {0x3bf4f0,70,0x1b397f72c2832853ULL},
    {0x3e2e20,26,0x3b39cc51853d90e5ULL},
    {0x3e37f0,61,0x827e71e644beb0d9ULL},
    {0x3ba720,46,0x59a55f5ead35d3e6ULL},
    {0x3b5b20,21,0xe843acb6a6669d5aULL},
    {0x3c3270,15,0x0b21f82f9302a967ULL},
    {0x3e3830,129,0x9248d026dc4d4470ULL},
    {0x400880,42,0xd3764bce4d5528daULL},
    {0x40a910,6,0xd4e8bbe962f99e85ULL},
    {0x38ee40,43,0x3166bae1873af5feULL},
    {0x3bfb70,65,0x941ce57c828865e5ULL},
    {0x3a3990,30,0x489ce186125b5b89ULL},
    {0x3baa80,14,0x51242c1af5683c43ULL},
    {0x3dfeb0,677,0x8291df5b040a18b7ULL},
    {0x3e0f10,114,0x03cf8eb06b92f8cbULL},
    {0x1e2300,5,0x32b0d4b72cb99a09ULL},
    {0x3de250,7,0xe4facd70f45624d6ULL},
};
bool RetailCode(SampleRegions& memory) {
    for(const auto& pin:Code) {
        const uintptr_t start=g_base+pin.rva;
        if(!memory.Covers(start,pin.length)) return false;
        uint64_t hash=14695981039346656037ULL;
        for(unsigned n=0;n<pin.length;++n) hash=(hash^Read<BYTE>(start,n))*1099511628211ULL;
        if(hash!=pin.hash) return false;
    }
    return true;
}

struct Slot { uintptr_t actor=0; bool valid=false, bound=false, paused=false, driveBusy=false; };
struct Results { int rescue=-1, anti=-1; };
bool DirectModel(unsigned id) {
    // 3DFEB0 rewrites these aliases using room, player or equipment state.
    switch(id) {
        case 0: case 566: case 567: case 568: case 571: case 572: case 573: case 575: case 576:
        case 704: case 793: case 794: case 1006: case 1578: case 1579: return false;
        default: return true;
    }
}
bool CostumeCharacter(SampleRegions& memory,unsigned selector,unsigned& character) {
    if(selector==18) { character=0;return true; }
    if(selector>17) return false;
    const unsigned id=At<uint16_t>(0x2a25300+2*selector);
    if(!DirectModel(id)) return false;
    // 3E0F10 traverses the three tables in order. The retail rows use a unique
    // object ID and binary search with the comparator 1E2300.
    for(unsigned t=0;t<3;++t) {
        const auto table=At<uintptr_t>(0x2a25030+8*t);
        if(!table) continue;
        if(!memory.Covers(table,8)) return false;
        const int count=Read<int>(table,4);
        if(count<1 || count>65536 || !memory.Covers(table,8+size_t(count)*96)) return false;
        int first=0,last=count;
        while(first<last) {
            const int mid=first+(last-first)/2;
            const size_t offset=8+size_t(mid)*96;
            const unsigned key=Read<unsigned>(table,offset);
            if(key>0x0FFFFFFF) return false;
            if(key<id) first=mid+1;
            else if(key>id) last=mid;
            else {
                if((mid && Read<unsigned>(table,offset-96)>=id) ||
                   (mid+1<count && Read<unsigned>(table,offset+96)<=id)) return false;
                character=Read<uint16_t>(table,offset+76);
                return true;
            }
        }
    }
    return false;
}
bool SavedPartyBlocks(SampleRegions& memory,unsigned world,unsigned character,bool& blocked) {
    for(unsigned i=0;i<4;++i) {
        const BYTE entry=At<BYTE>(0x9acde4+4*world+i);
        const unsigned selector=entry&31;
        unsigned member=0;
        if(!CostumeCharacter(memory,selector,member)) return false;
        if(member!=character) continue;
        if(i==0 || (entry&0x80)) { blocked=true;return true; }
        const int count=At<int>(0x2ae9790);
        if(count<0 || count>2) return false;
        for(int n=0;n<count;++n) {
            const int stored=At<int>(0x2ae9788+4*n);
            if(stored<0 || stored>=18) return false;
            if(unsigned(stored)==selector) { blocked=true;return true; }
        }
        break;
    }
    blocked=false;
    return true;
}
bool InspectList(SampleRegions& memory,Slot (&slots)[2]) {
    const auto window=At<uintptr_t>(0xbf2ac8);
    bool modal=false;
    if(window) {
        if(!memory.Covers(window,112)) return false;
        for(unsigned i=0;i<4;++i) modal|=Read<uintptr_t>(window,80+8*i)!=0;
    }
    const int globalMode=At<int>(0x2a24edc);
    uintptr_t node=At<uintptr_t>(0x2a171c8);
    unsigned count=0;
    while(node) {
        if(++count>MaxActors || (node&7) || !memory.Covers(node,2708)) return false;
        const unsigned flags=Read<unsigned>(node,288);
        if(!(flags&0x10080000)) {
            const unsigned type=Read<unsigned>(node,1736);
            uintptr_t owner=0;
            if(!(type&0x40) && !Link(node,1696,owner)) return false;
            for(Slot& slot:slots) {
                if(!slot.actor) continue;
                slot.bound|=owner==slot.actor;
                if(node!=slot.actor) continue;
                slot.valid=true;
                slot.paused=modal || (Read<unsigned>(node,396)&0x4000) || (Read<BYTE>(node,1612)&1) ||
                    (!(type&0x44) && globalMode==1) || (flags&0x400);
                slot.driveBusy=(Read<unsigned>(node,2488)&4)!=0;
            }
        }
        if(!Link(node,2704,node)) return false;
    }
    return true;
}
int FormParty(SampleRegions& memory,unsigned world,const Slot (&slots)[2],bool bypass) {
    if(bypass) return MissionBypass;
    // 400740(6) gives missing priority over busy, in either slot order.
    int result=Ready;
    for(const auto& slot:slots) {
        if(!slot.valid) return PartnerMissing;
        uintptr_t obj=0;
        if(!Link(slot.actor,8,obj) || !memory.Covers(obj,96) ||
            !player_role::ObjectMember(obj,[&memory](uintptr_t address,SIZE_T length){return memory.Covers(address,length);})) return -1;
        const unsigned character=Read<uint16_t>(obj,76);
        if(!character) return PartnerMissing;
        if(slot.paused || slot.bound || slot.driveBusy) result=PartnerBusy;
        else {
            bool savedBusy=false;
            if(!SavedPartyBlocks(memory,world,character,savedBusy)) return -1;
            if(savedBusy) result=PartnerBusy;
        }
    }
    return result;
}
Results Inspect(const TrainerContext& c,SampleRegions& memory) {
    Results result;
    const unsigned world=At<BYTE>(0x717008);
    if(world>=19) return result;
    const auto player=At<uintptr_t>(0x2a105d0), head=At<uintptr_t>(0x2a171c8);
    const auto mission=At<uintptr_t>(mission_features::kMission);
    const unsigned room=At<BYTE>(0x717009);
    Slot slots[2]={{At<uintptr_t>(0x2a239b0)},{At<uintptr_t>(0x2a239b8)}};
    if(!player || player!=c.player || !head || slots[0].actor==player || slots[1].actor==player ||
       (slots[0].actor && slots[0].actor==slots[1].actor)) return result;
    bool factorKnown=!mission, bypass=false;
    if(mission==g_base+mission_features::kStorage && memory.Covers(mission,1708)) {
        const float factor=Read<float>(mission,1704);
        factorKnown=isfinite(factor)!=0;
        bypass=factorKnown && factor>1.0f;
    }
    if(bypass) result.anti=MissionBypass;
    if((!slots[0].actor && !slots[1].actor) || InspectList(memory,slots)) {
        result.rescue=1;
        for(const auto& slot:slots) if(slot.valid && (slot.paused || slot.bound)) result.rescue=0;
        if(factorKnown) result.anti=FormParty(memory,world,slots,bypass);
    }
    if(player!=At<uintptr_t>(0x2a105d0) || head!=At<uintptr_t>(0x2a171c8) || mission!=At<uintptr_t>(mission_features::kMission) ||
       slots[0].actor!=At<uintptr_t>(0x2a239b0) || slots[1].actor!=At<uintptr_t>(0x2a239b8) ||
       world!=At<BYTE>(0x717008) || room!=At<BYTE>(0x717009)) return {};
    return result;
}
void Snapshot(const TrainerContext& c,const gameplay_state::State& state) {
    if(c.base!=g_base || !c.sceneReady || !state.known || state.role!=player_role::Sora || state.form!=0 ||
       (state.blockers&(gameplay_state::Unknown|gameplay_state::Loading|gameplay_state::NoPlayer|gameplay_state::Transition))) return;
    SampleRegions code{};
    if(!RetailCode(code)) return;
    SampleRegions memory{};
    const Results result=Inspect(c,memory);
    if(result.anti>=0) SnapshotValue(AntiSlot,result.anti);
    if(result.rescue>=0) SnapshotValue(RescueSlot,result.rescue);
}
}
