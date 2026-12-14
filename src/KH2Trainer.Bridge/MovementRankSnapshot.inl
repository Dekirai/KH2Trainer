#pragma once
// Prediction of the standard jump selector only. Never invoke a game function
// or retain a player pointer outside this read-only snapshot.
namespace movement_ranks {
#include "MovementRankPins.inl"
#include "MovementTable.inl"
using field_snapshot::Read;
constexpr unsigned Slot=597;
static_assert(sizeof OriginalTable==364 && sizeof RankBits==25);
static_assert(ability_planner::ActionSlot<Slot && Slot+2<600);

void Capabilities() {
    for(unsigned i=Slot;i<=Slot+2;++i) SupportCapability(i);
}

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
    uintptr_t table=0, object=0, parameters=0, map=0, field=0, actors=0;
    unsigned packed=0;
    float base=0, selected=0;
    BYTE bits[32]{}, room[10]{};
};
bool Same(const Sample& a,const Sample& b) {
    return a.table==b.table && a.object==b.object && a.parameters==b.parameters &&
        a.map==b.map && a.field==b.field && a.actors==b.actors && a.packed==b.packed &&
        a.base==b.base && a.selected==b.selected &&
        !memcmp(a.room,b.room,sizeof a.room) && !memcmp(a.bits,b.bits,sizeof a.bits);
}

// 4014A0 searches each group from highest to lowest. The fifth bit number
// is zero in every group. No retail ability can set that reserved bit.
bool Ranks(uintptr_t status,Sample& s) {
    memcpy(s.bits,reinterpret_cast<const void*>(status+464),sizeof s.bits);
    if(s.bits[0]&1) return false;
    for(unsigned group=0;group<5;++group) {
        unsigned rank=0;
        for(unsigned n=0;n<4;++n) {
            const unsigned bit=RankBits[group*5+n];
            if(s.bits[bit/8]&(1u<<(bit%8))) rank=n+1;
        }
        if(Read<BYTE>(status,496+group)!=rank) return false;
        s.packed|=rank<<(group*3);
    }
    return true;
}

bool Capture(const TrainerContext& c,const gameplay_state::State& game,Sample& s) {
    if(!g_base || c.base!=g_base || !c.sceneReady || !c.player || !c.status || !game.known ||
       (game.blockers&(gameplay_state::Unknown|gameplay_state::Loading|gameplay_state::Transition|
                       gameplay_state::NoPlayer|gameplay_state::Dead)) ||
       At<uintptr_t>(0x2A105D0)!=c.player || At<uintptr_t>(0x2AE9FA8) || At<uintptr_t>(0x9BA928) ||
       At<BYTE>(0x9BA8D0)!=1 || At<BYTE>(0x9BA8D1) || At<BYTE>(0xABAC58) || At<BYTE>(0xABAC59)) return false;
    const bool roxas=game.role==player_role::Roxas;
    if(roxas ? (game.characterId!=14 || (game.form && game.form!=10)) :
        (game.role!=player_role::Sora || game.characterId!=1 || game.form<0 || game.form>6 ||
         At<BYTE>(0x9ACDD4)!=game.form)) return false;

    // GameplayStateSnapshot already validated the actor list, controller and role.
    // Recheck the local identity, ownership and form links in both passes.
    const auto save=progression::Character(c,1);
    const auto form=unsigned(game.form);
    const uintptr_t expected=form ? save+3588+56*(form-1) : 0;
    field_snapshot::SampleRegions pages{};
    uintptr_t actor=0, character=0, record=0, descriptor=0;
    if(!pages.Covers(c.player,3556) || !pages.Covers(c.status,632) ||
       Read<uintptr_t>(c.player,1472)!=c.status || Read<unsigned>(c.player,3552)!=form ||
       !field_snapshot::Link(c.player,0,descriptor) || descriptor!=g_base+0x750300 ||
       !field_snapshot::Link(c.player,8,s.object) || !pages.Covers(s.object,96) ||
       Read<WORD>(s.object,76)!=game.characterId || Read<BYTE>(s.object,87)!=form ||
       Read<int>(c.status,0)<=0 || Read<unsigned>(c.status,608)!=game.characterId ||
       Read<uintptr_t>(c.status,504)!=c.status ||
       !field_snapshot::Link(c.status,616,actor) || actor!=c.player ||
       !field_snapshot::Link(c.status,592,character) || character!=save ||
       !field_snapshot::Link(c.status,596,record) || record!=expected) return false;
    s.map=At<uintptr_t>(0x2A0FF68); s.field=At<uintptr_t>(0x716868); s.actors=At<uintptr_t>(0x2A17180);
    memcpy(s.room,&At<BYTE>(0x717008),sizeof s.room);
    if(s.room[0]<2 || s.room[0]>18 || s.room[0]==3 || s.room[0]==15 || s.room[1]>=64 ||
       !Ranks(c.status,s)) return false;
    const bool specialRoom=s.room[0]==18 && s.room[1]==23;
    const bool specialFlag=(At<unsigned>(0x2A11400)&0x2000)!=0;
    const unsigned rank=(specialRoom || specialFlag) ? 5 : s.packed&7;
    s.packed|=(unsigned(specialRoom)<<15)|(unsigned(specialFlag)<<16)|(form<<17)|(unsigned(roxas)<<21);

    s.table=At<uintptr_t>(0x2AE5778);
    if((s.table&3) || !pages.Covers(s.table,sizeof OriginalTable) ||
       memcmp(reinterpret_cast<const void*>(s.table),OriginalTable,sizeof OriginalTable)) return false;
    s.base=Read<float>(c.player,304);
    if(!isfinite(s.base) || s.base<0 || s.base>1000) return false;
    s.selected=s.base;
    const auto flags=Read<unsigned>(c.player,1736);
    if((flags&0x1000080)!=0x1000080) return false;
    if(!(flags&4)) return true;
    // 3B59B0 short-circuits before the packed parameter read when bit 2 is clear.
    s.packed|=1u<<24;
    if(!field_snapshot::Link(c.player,12,s.parameters) || (s.parameters&3) ||
       !pages.Covers(s.parameters,16)) return false;
    if(Read<unsigned>(s.parameters,12)&0x800) {
        s.packed|=1u<<25;
        return true;
    }
    if(!rank) return true;
    // The pinned fmab has all five positive ranks with nonzero relative
    // offsets. Modded or incomplete tables cannot enter this branch.
    const auto offset=Read<unsigned>(s.table,4*rank);
    if(offset>sizeof OriginalTable-sizeof(float)) return false;
    s.selected=Read<float>(s.table,offset);
    s.packed|=(1u<<22)|(1u<<23); // motion 201 and a table height instead of motion 3
    return isfinite(s.selected) && s.selected>=0 && s.selected<=1000;
}

#ifdef KH2_MOVEMENT_RANK_TESTS
void (*afterCapture)()=nullptr;
#endif
void Snapshot(const TrainerContext& c,const gameplay_state::State& game) {
    Sample a{},b{};
    if(!Capture(c,game,a)) return;
#ifdef KH2_MOVEMENT_RANK_TESTS
    if(afterCapture) afterCapture();
#endif
    if(!OriginalCode() || !Capture(c,game,b) || !Same(a,b)) return;
    const auto matches=[](unsigned slot,double expected) {
        return (g_shared->validValues[slot/64]&(1ull<<(slot%64))) && g_shared->values[slot]==expected;
    };
    if(!matches(12,game.form) || !matches(66,a.room[0]) || !matches(67,a.room[1]) ||
       !matches(457,game.role) || !matches(461,game.characterId) || !matches(462,game.form)) return;
    // The older base-height control has additional input and scene guards.
    if((g_shared->validValues[347/64]&(1ull<<(347%64))) && !matches(347,a.base)) return;
    SnapshotValue(Slot,a.packed);
    SnapshotValue(Slot+1,a.base);
    SnapshotValue(Slot+2,a.selected);
}
}
