#pragma once
// Four in-game field shortcuts. The trainer's own keyboard shortcuts are unrelated.
namespace shortcut_planner {
#include "ShortcutRows.inl"
using field_snapshot::Read;
constexpr unsigned Slot=667, ActionSlot=673;
constexpr uintptr_t Saved=0x9ACFA8, Controller=0x2A10620, Bag=progression::SaveRva+progression::Stock;
static_assert(Saved==progression::SaveRva+0x36F8 && Saved%8==0 && _countof(Items)==7 && _countof(Limits)==4);
inline bool challengeRunning=false;
struct Reading {
    magic_planner::Reading spells{};
    WORD saved[4]{}, active[4]{}, equipped[8]{};
    BYTE amount[4]{}, count[7]{}, bag[7]{}, capacity=0;
};
struct Ticket { Reading sample; uint64_t generation, instance; DWORD sampled; };
Ticket target{};
uint64_t token=0, serial=0;
#ifdef KH2_SHORTCUT_PLANNER_TESTS
void (*afterCapture)()=nullptr;
void (*beforeExchange)()=nullptr;
void (*afterExchange)()=nullptr;
#endif
void Capabilities() {
    for(unsigned i=Slot;i<=Slot+4;++i) SupportCapability(i);
    SupportCapability(ActionSlot);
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
unsigned Item(unsigned command) {
    for(unsigned i=0;i<7;i++) if(Items[i]==command) return i+1;
    return 0;
}
bool Learned(const magic_planner::Reading& spells,unsigned command) {
    for(unsigned family=0;family<6;family++) {
        const auto rank=spells.levels[family];
        if(rank && rank<=3 && command==magic_planner::Families[family].command[rank-1]) return true;
    }
    return false;
}
bool Same(const Reading& a,const Reading& b) {
    return magic_planner::SameSelection(a.spells,b.spells) && a.capacity==b.capacity &&
        !memcmp(a.saved,b.saved,sizeof a.saved) && !memcmp(a.active,b.active,sizeof a.active) &&
        !memcmp(a.amount,b.amount,sizeof a.amount) && !memcmp(a.equipped,b.equipped,sizeof a.equipped) &&
        !memcmp(a.bag,b.bag,sizeof a.bag) && !memcmp(a.count,b.count,sizeof a.count);
}
// The caller supplies the same publication's validated spell/table sample. A stale
// level can be resolved by 3B68B0, but allow native normalization before editing it.
bool Capture(const TrainerContext& c,const magic_planner::Reading& spells,Reading& data) {
    if(!g_base || c.base!=g_base || !c.sceneReady || !spells.actor || !spells.status ||
       spells.actor!=c.player || spells.status!=c.status || At<uintptr_t>(0x2A105D0)!=c.player ||
       At<uintptr_t>(0x2A161E8)!=spells.commands || At<uintptr_t>(0x2A25370)!=spells.items ||
       At<uintptr_t>(0x2A23C68)!=spells.magic || !spells.commands || !spells.items || !spells.magic ||
       memcmp(&At<BYTE>(0x717008),spells.room,sizeof spells.room)) return false;
    const auto character=progression::Character(c,1);
    uintptr_t owner=0;
    if(Read<uintptr_t>(c.player,1472)!=c.status || Read<unsigned>(c.player,3552)!=spells.form ||
       Read<unsigned>(c.status,608)!=(spells.roxas?14u:1u) ||
       !field_snapshot::Link(c.status,592,owner) || owner!=character) return false;
    for(unsigned f=0;f<6;f++)
        if(At<BYTE>(Bag+magic_planner::Families[f].stock)!=spells.levels[f]) return false;
    data={};
    data.spells=spells;
    data.capacity=Read<BYTE>(character,18);
    if(data.capacity>8) return false;
    for(unsigned i=0;i<data.capacity;i++) {
        // The separate +68 refill list and bag stock are never counted here.
        const WORD item=Read<WORD>(character,52+2*i);
        if(item>7) return false;
        data.equipped[i]=item;
        if(item) ++data.count[item-1];
    }
    memcpy(data.bag,&At<BYTE>(Bag),sizeof data.bag);
    for(const auto n:data.bag) if(n>99) return false;
    memcpy(data.saved,&At<uint64_t>(Saved),sizeof data.saved);
    for(unsigned i=0;i<4;i++) {
        const WORD cmd=data.saved[i];
        const unsigned item=Item(cmd);
        if(cmd && !item && !Learned(spells,cmd)) return false;
        data.active[i]=spells.form==3 && !item ? Limits[i] : cmd;
        data.amount[i]=item ? data.count[item-1] : BYTE(1);
    }
    return true;
}
bool Stable(const TrainerContext& c,const magic_planner::Reading& spells,Reading& data) {
    Reading again{};
    if(!Capture(c,spells,data)) return false;
#ifdef KH2_SHORTCUT_PLANNER_TESTS
    if(afterCapture) afterCapture();
#endif
    return OriginalCode() && Capture(c,spells,again) && Same(data,again);
}
// Fast path for the existing FIELD_COMMAND callback. Fixed global storage only.
// Never dereference a caller-provided controller or follow an entry's auxiliary data.
bool Runtime(uintptr_t controller,const Reading& data,BYTE* status=nullptr) {
    if(!g_base || controller!=g_base+Controller || !data.spells.actor ||
       At<uintptr_t>(Controller+2784)!=data.spells.actor || At<uintptr_t>(Controller+3128)!=data.spells.actor ||
       At<uintptr_t>(Controller+3032) || At<unsigned>(Controller+680)!=5 ||
       At<uintptr_t>(Controller+688)!=controller || At<unsigned>(Controller+696)!=4 ||
       memcmp(&At<uint64_t>(Saved),data.saved,sizeof data.saved)) return false;
    BYTE checks[4]{};
    for(unsigned i=0;i<4;i++) {
        const auto row=Controller+700+12*i;
        const unsigned cmd=data.active[i];
        const BYTE check=At<BYTE>(row+5);
        if(At<WORD>(row) || At<uint32_t>(row+8) || At<WORD>(row+2)!=cmd ||
           At<BYTE>(row+4)!=data.amount[i] || At<BYTE>(row+6)!=i+1 || check>6 ||
           (!cmd && check!=5)) return false;
        // Mega-items use submenu 11. Its own check can overwrite "empty" (6).
        if(!data.amount[i] && check!=6 && !((check==1 || check==5) && cmd>=242 && cmd<=244)) return false;
        checks[i]=check;
    }
    if(status) memcpy(status,checks,sizeof checks);
    return true;
}
// Subset of ordinary field-menu admission, without calling the game. A nonempty
// magic list is conservatively refused instead of traversing a live linked list.
bool MenuGlobals() {
    const auto flags=At<uint64_t>(0x9AB580);
    if(At<unsigned>(0xABB878) || At<unsigned>(0xABB4B8) || At<uintptr_t>(0x2A0D628) ||
       At<BYTE>(0x9A8738) || (At<unsigned>(0x749804)&0x02000000) || At<unsigned>(0x2A10504) ||
       ((flags&0x800000) && !(flags&0x10000000000000ull)) || At<uintptr_t>(0x2A23A70)) return false;
    for(unsigned i=1;i<=5;i++) if(At<WORD>(0x2A114A0+64*i)) return false;
    return true;
}
bool MenuAvailable(const TrainerContext& c) {
    if(!MenuGlobals() || (Read<unsigned>(c.player,396)&0x4000)) return false;
    field_snapshot::SampleRegions pages{};
    for(unsigned i=0;i<3;i++) {
        const auto actor=i ? At<uintptr_t>(0x2A239B0+8*(i-1)) : c.player;
        if(!actor) continue;
        if(!pages.Covers(actor,3440) || (Read<unsigned>(actor,288)&0x10080000)) return false;
        // 3ABBB0 tests both combat targets of each party member. No need to
        // follow an unverified target pointer: wait for both slots to clear.
        if(Read<uintptr_t>(actor,3424) || Read<uintptr_t>(actor,3432)) return false;
    }
    return true;
}
void Expire(const TrainerContext& c,uint64_t generation) {
    if(!token) return;
    if(!generation || target.generation!=generation || target.instance!=actor_lifetime::BridgeInstance() ||
       DWORD(GetTickCount()-target.sampled)>1000 || challengeRunning || !MenuGlobals() ||
       !magic_planner::Scene(c,target.sample.spells) ||
       memcmp(&At<uint64_t>(Saved),target.sample.saved,sizeof target.sample.saved)) token=0;
}
bool Ready(const TrainerContext& c,const gameplay_state::State& game,const Reading& data) {
    const auto& spells=data.spells;
    return !challengeRunning && !spells.roxas && !spells.form && !spells.mapBlocked && spells.mode==1 &&
        game.known && game.controllable && !game.blockers && game.role==player_role::Sora &&
        game.characterId==1 && game.form==0 && drive_features::AllowedThread() &&
        magic_planner::Scene(c,spells) && PlayerLiving(c) && progression::SaveReady(c) && MenuAvailable(c);
}
template<typename T, size_t N>
uint64_t Pack(const T (&fields)[N],unsigned width) {
    uint64_t word=0;
    for(unsigned i=0;i<N;i++) word|=uint64_t(fields[i])<<(i*width);
    return word;
}
void Snapshot(const TrainerContext& c,const gameplay_state::State& game,uint64_t generation,
              const magic_planner::Reading& spells,Reading* published=nullptr) {
    Expire(c,generation);
    Reading data{};
    if(!Stable(c,spells,data)) { token=0; return; }
    SnapshotValue(Slot,static_cast<double>(Pack(data.saved,10)));
    SnapshotValue(Slot+1,static_cast<double>(Pack(data.active,10)));
    SnapshotValue(Slot+2,static_cast<double>(Pack(data.count,4)|(uint64_t(data.capacity)<<28)));
    SnapshotValue(Slot+3,static_cast<double>(Pack(data.bag,7)));
    if(published) *published=data;
    BYTE status[4]{};
    if(!Runtime(g_base+Controller,data,status)) { token=0; return; }
    SnapshotValue(Slot+4,static_cast<double>(Pack(status,8)));
    const auto instance=actor_lifetime::BridgeInstance();
    if(!generation || !instance || !Ready(c,game,data)) { token=0; return; }
    if(!token || !Same(data,target.sample)) {
        do { token=(instance+0x9bcfac3100000ull+(++serial))&magic_planner::TicketMask; } while(!token);
    }
    target={data,generation,instance,GetTickCount()};
    SnapshotValue(ActionSlot,static_cast<double>(token));
}
// Single aligned compare-and-exchange commits exactly one assignment or an
// ordered pair swap. Every other save byte, command row and runtime list stays put.
void Handle(const TrainerContext& c,const gameplay_state::State& game,uint64_t generation,
            const double args[8],TrainerResult& result) {
    result={42,L"Shortcut selection expired. Return to normal field control and check all four positions."};
    Expire(c,generation);
    if(!token || args[0]!=static_cast<double>(token)) return;
    token=0;
    if(!IsInteger(args[1],0,3) || !IsInteger(args[2],0,1023) || !IsInteger(args[3],0,4)) return;
    for(unsigned i=4;i<8;i++) if(args[i]!=0) return;
    const unsigned slot=unsigned(args[1]), swap=unsigned(args[3]);
    const WORD command=WORD(args[2]);
    if(swap && (swap==slot+1 || command)) return;
    magic_planner::Reading spells{};
    Reading data{};
    if(!magic_planner::Stable(c,game,spells) || !Stable(c,spells,data) || !Same(data,target.sample) ||
       !Ready(c,game,data) || !Runtime(g_base+Controller,data)) return;
    WORD next[4]{};
    memcpy(next,data.saved,sizeof next);
    if(swap) {
        next[slot]=data.saved[swap-1];
        next[swap-1]=data.saved[slot];
    } else {
        const unsigned item=Item(command);
        if(command && !(item ? data.count[item-1]!=0 : Learned(spells,command))) {
            result={43,L"Choose a learned spell at its current tier or an equipped consumable."}; return;
        }
        next[slot]=command;
    }
    LONG64 before=0,after=0;
    memcpy(&before,data.saved,sizeof before); memcpy(&after,next,sizeof after);
    auto word=&At<LONG64>(Saved);
#ifdef KH2_SHORTCUT_PLANNER_TESTS
    if(beforeExchange) beforeExchange();
#endif
    const auto current=gameplay_state::Inspect(c);
    magic_planner::Reading latest{};
    Reading finalCheck{};
    if(!magic_planner::Capture(c,current,latest) || !Capture(c,latest,finalCheck) || !Same(data,finalCheck) ||
       !Ready(c,current,finalCheck) || !Runtime(g_base+Controller,finalCheck) || !Writable(word,sizeof *word) ||
       target.instance!=actor_lifetime::BridgeInstance() || DWORD(GetTickCount()-target.sampled)>1000) return;
    if(before==after) { result={0,L"Shortcut assignment already matches."}; return; }
    if(InterlockedCompareExchange64(word,after,before)!=before) return;
#ifdef KH2_SHORTCUT_PLANNER_TESTS
    if(afterExchange) afterExchange();
#endif
    result={44,L"Shortcut change was not confirmed. Inspect all four entries before another change."};
    Reading confirmed{};
    if(!magic_planner::Scene(c,spells) || !Capture(c,spells,confirmed) ||
       memcmp(confirmed.saved,next,sizeof next) || *word!=after) return;
    result={0,swap ? L"Shortcut positions swapped." : command ? L"Shortcut assigned." : L"Shortcut removed."};
}
}
