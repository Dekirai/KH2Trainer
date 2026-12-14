#pragma once
// The spell list follows 3C5DC0. The optional action changes one menu preference,
// never the learned stock, command binding, MP, cooldown or Cure behavior.
namespace magic_planner {
#include "MagicRows.inl"
using field_snapshot::Read;
constexpr unsigned Slot=662, ActionSlot=664, TimerSlot=665;
constexpr uintptr_t Rules=0x9ACFF4, Selected=0x2A23AC8;
constexpr uint64_t TicketMask=(1ull<<52)-1;
static_assert(_countof(Families)==6 && Rules==progression::SaveRva+0x3744);
static_assert(MagicBytes==8+36*56 && CommandBytes==8+751*48);
void Capabilities() { for(unsigned i=Slot;i<=TimerSlot;++i) SupportCapability(i); }

struct Reading {
    unsigned mp=0, maximum=0, levels[6]{}, rules=0, form=0, mode=0;
    bool roxas=false, mapBlocked=false;
    float remaining=0, duration=0;
    uintptr_t actor=0, status=0, heap=0, field=0, actors=0, map=0, script=0, object=0;
    uintptr_t magic=0, commands=0, items=0;
    BYTE room[10]{};
};
struct Ticket { Reading sample; uint64_t generation, instance; DWORD sampled; };
Ticket target{};
uint64_t token=0, serial=0;
#ifdef KH2_MAGIC_PLANNER_TESTS
void (*afterCapture)()=nullptr;
void (*beforeExchange)()=nullptr;
void (*afterExchange)()=nullptr;
#endif
bool OriginalCode() {
    field_snapshot::SampleRegions pages{};
    for(const auto& pin:Decisions) {
        const auto address=g_base+pin.rva;
        if(!pages.Covers(address,pin.length) ||
           world_level::Hash(reinterpret_cast<const BYTE*>(address),pin.length)!=pin.hash) return false;
    }
    return true;
}
bool SameSelection(const Reading& a,const Reading& b) {
    return a.actor==b.actor && a.status==b.status && a.object==b.object && a.form==b.form &&
        a.mode==b.mode && a.roxas==b.roxas && a.maximum==b.maximum && a.rules==b.rules &&
        a.heap==b.heap && a.field==b.field && a.actors==b.actors && a.map==b.map &&
        a.script==b.script && a.mapBlocked==b.mapBlocked && a.items==b.items &&
        a.magic==b.magic && a.commands==b.commands && !memcmp(a.room,b.room,sizeof a.room) &&
        !memcmp(a.levels,b.levels,sizeof a.levels);
}
bool OriginalTable(field_snapshot::SampleRegions& pages,uintptr_t address,unsigned length,uint64_t hash) {
    return !(address&3) && pages.Covers(address,length) &&
        world_level::Hash(reinterpret_cast<const BYTE*>(address),length)==hash;
}
bool Spells(field_snapshot::SampleRegions& pages,Reading& s) {
    s.magic=At<uintptr_t>(0x2A23C68);
    s.commands=At<uintptr_t>(0x2A161E8);
    s.items=At<uintptr_t>(0x2A25370);
    if(!OriginalTable(pages,s.magic,MagicBytes,MagicHash) ||
       !OriginalTable(pages,s.commands,CommandBytes,CommandHash) ||
       !OriginalTable(pages,s.items,ability_planner::ItemBytes,ability_planner::ItemHash)) return false;
    for(unsigned family=0;family<6;++family) {
        const auto& spec=Families[family];
        const uintptr_t item=s.items+8+24*spec.itemIndex;
        if(Read<WORD>(item,0)!=spec.item || Read<BYTE>(item,2)!=18 || Read<BYTE>(item,3) ||
           Read<WORD>(item,4)!=family || Read<WORD>(item,18)!=spec.stock) return false;
        const unsigned level=At<BYTE>(progression::SaveRva+progression::Stock+spec.stock);
        const uintptr_t live=At<uintptr_t>(Selected+family*80);
        if(level>3 || (!level && live)) return false;
        s.levels[family]=level;
        if(!level) continue;
        // Every retail level has a default row followed by the world-10 row.
        // Never follow an unverified active pointer into another table.
        const unsigned index=6*family+2*(level-1)+(s.room[0]==10 ? 1u : 0u);
        if(live!=s.magic+8+56*index || Read<BYTE>(live,0)!=family ||
           Read<BYTE>(live,1)!=level || Read<BYTE>(live,2)!=(s.room[0]==10 ? 10 : 0) ||
           Read<WORD>(live,36)!=spec.item || Read<WORD>(live,38)!=spec.command[level-1]) return false;
        const uintptr_t cmd=s.commands+8+48*spec.commandIndex[level-1];
        if(Read<WORD>(cmd,0)!=spec.command[level-1] || Read<WORD>(cmd,2)!=2 ||
           Read<WORD>(cmd,4)!=family || Read<BYTE>(cmd,28)!=spec.cost) return false;
    }
    return true;
}
bool Capture(const TrainerContext& c,const gameplay_state::State& game,Reading& s) {
    if(!g_base || c.base!=g_base || !c.sceneReady || !c.player || !c.status || !game.known ||
       (game.blockers&(gameplay_state::Unknown|gameplay_state::Loading|gameplay_state::Transition|
                       gameplay_state::NoPlayer|gameplay_state::Dead)) ||
       At<uintptr_t>(0x2A105D0)!=c.player || At<uintptr_t>(0x2AE9FA8) || At<uintptr_t>(0x9BA928) ||
       At<BYTE>(0x9BA8D0)!=1 || At<BYTE>(0x9BA8D1) || At<BYTE>(0xABAC58) || At<BYTE>(0xABAC59) ||
       At<uint64_t>(progression::SaveRva)!=0x0000003A4A32484BULL) return false;
    s.roxas=game.role==player_role::Roxas;
    if(s.roxas ? (game.characterId!=14 || (game.form && game.form!=10)) :
        (game.role!=player_role::Sora || game.characterId!=1 || game.form<0 || game.form>6 ||
         At<BYTE>(0x9ACDD4)!=game.form)) return false;
    s.form=unsigned(game.form); s.actor=c.player; s.status=c.status;
    field_snapshot::SampleRegions pages{};
    const auto save=progression::Character(c,1);
    const uintptr_t form=s.form ? save+3588+56*(s.form-1) : 0;
    uintptr_t actor=0,character=0,record=0,descriptor=0;
    if(!pages.Covers(c.player,3556) || !pages.Covers(c.status,632) ||
       Read<uintptr_t>(c.player,1472)!=c.status || Read<unsigned>(c.player,3552)!=s.form ||
       (Read<unsigned>(c.player,1736)&0x1000080)!=0x1000080 ||
       !field_snapshot::Link(c.player,0,descriptor) || descriptor!=g_base+0x750300 ||
       !field_snapshot::Link(c.player,8,s.object) || !pages.Covers(s.object,96) ||
       Read<WORD>(s.object,76)!=game.characterId || Read<BYTE>(s.object,87)!=s.form ||
       Read<int>(c.status,0)<=0 || Read<unsigned>(c.status,608)!=game.characterId ||
       !field_snapshot::Link(c.status,616,actor) || actor!=c.player ||
       !field_snapshot::Link(c.status,592,character) || character!=save ||
       !field_snapshot::Link(c.status,596,record) || record!=form) return false;
    s.mode=Read<BYTE>(c.status,431);
    s.mp=Read<unsigned>(c.status,384); s.maximum=Read<unsigned>(c.status,388);
    s.remaining=Read<float>(c.status,444); s.duration=Read<float>(c.status,448);
    if(s.maximum>255 || s.mp>s.maximum || !isfinite(s.remaining) || !isfinite(s.duration) ||
       s.remaining<0 || s.remaining>s.duration || s.duration>15300 || (s.duration>0 && s.mp)) return false;
    s.rules=At<unsigned>(Rules);
    s.heap=At<uintptr_t>(0x9BA920); s.field=At<uintptr_t>(0x716868); s.actors=At<uintptr_t>(0x2A17180);
    memcpy(s.room,&At<BYTE>(0x717008),sizeof s.room);
    if(s.room[0]<2 || s.room[0]>18 || s.room[0]==3 || s.room[0]==15 || s.room[1]>=64) return false;
    s.map=At<uintptr_t>(0x2A0FF68);
    s.script=0; s.mapBlocked=false;
    if(s.map) {
        if(!pages.Covers(s.map,16)) return false;
        s.script=Read<uintptr_t>(s.map,8);
        if(!pages.Covers(s.script,6)) return false;
        s.mapBlocked=(Read<WORD>(s.script,4)&0x800)!=0;
    }
    return Spells(pages,s);
}
bool Stable(const TrainerContext& c,const gameplay_state::State& game,Reading& data) {
    Reading again{};
    if(!Capture(c,game,data)) return false;
#ifdef KH2_MAGIC_PLANNER_TESTS
    if(afterCapture) afterCapture();
#endif
    return OriginalCode() && Capture(c,game,again) && SameSelection(data,again) &&
           data.mp==again.mp && data.remaining==again.remaining && data.duration==again.duration;
}
// Cheap expiry checks shared with immediate command validation. MP and its
// countdown may advance normally without changing a preference target.
bool Scene(const TrainerContext& c,const Reading& s) {
    return c.sceneReady && c.base==g_base && c.player==s.actor && c.status==s.status &&
        At<uintptr_t>(0x2A105D0)==c.player && s.heap && s.field && s.actors &&
        At<uintptr_t>(0x9BA920)==s.heap && At<uintptr_t>(0x716868)==s.field &&
        At<uintptr_t>(0x2A17180)==s.actors && At<uintptr_t>(0x2A0FF68)==s.map &&
        !memcmp(&At<BYTE>(0x717008),s.room,sizeof s.room) && !At<uintptr_t>(0x2AE9FA8) &&
        !At<uintptr_t>(0x9BA928) && !At<BYTE>(0x9BA8D1) && At<BYTE>(0x9BA8D0)==1 &&
        At<int>(0x716884)==1 && !At<BYTE>(0x9006B0) && !At<uintptr_t>(0xAC0F48) &&
        !At<uintptr_t>(0x2A11478) && !At<BYTE>(0x9ACDD4) && !Read<unsigned>(c.player,3552) &&
        Read<unsigned>(c.status,608)==1 && !Read<uint32_t>(c.status,596) && Read<BYTE>(c.status,431)==1 &&
        !drive_features::trainerFormInFlight && drive_features::queue.phase==drive_features::Idle;
}
void Expire(const TrainerContext& c,uint64_t generation) {
    if(token && (!generation || generation!=target.generation || target.instance!=actor_lifetime::BridgeInstance() ||
       DWORD(GetTickCount()-target.sampled)>1000 || !Scene(c,target.sample) ||
       At<unsigned>(Rules)!=target.sample.rules)) token=0;
}
bool Ready(const TrainerContext& c,const gameplay_state::State& game,const Reading& s) {
    if(s.roxas || s.form || s.mode!=1 || s.mapBlocked || !game.controllable || game.blockers ||
       !drive_features::AllowedThread() || !Scene(c,s) || !PlayerLiving(c) || !progression::SaveReady(c)) return false;
    for(unsigned family=0;family<6;++family)
        if(s.levels[family] && Families[family].cost!=255) return true;
    return false;
}
void Snapshot(const TrainerContext& c,const gameplay_state::State& game,uint64_t generation,Reading* published=nullptr) {
    Reading data{};
    if(!Stable(c,game,data)) { token=0; return; }
    const auto matches=[](unsigned slot,double expected) {
        return (g_shared->validValues[slot/64]&(1ull<<(slot%64))) && g_shared->values[slot]==expected;
    };
    if(!matches(2,data.mp) || !matches(3,data.maximum) || !matches(12,data.form) ||
       !matches(23,data.remaining) || !matches(66,data.room[0]) || !matches(67,data.room[1]) ||
       !matches(457,game.role) || !matches(461,game.characterId) || !matches(462,data.form)) {
        token=0; return;
    }
    uint64_t header=(uint64_t(data.rules&63)<<12)|(uint64_t(data.mp)<<18)|(uint64_t(data.maximum)<<26)|
        (uint64_t(data.duration>0)<<34)|(uint64_t(data.form)<<35)|(uint64_t(data.roxas)<<39)|
        (uint64_t(data.mapBlocked)<<40);
    for(unsigned family=0;family<6;++family) header|=uint64_t(data.levels[family])<<(2*family);
    SnapshotValue(Slot,static_cast<double>(header));
    SnapshotValue(Slot+1,data.duration);
    SnapshotValue(TimerSlot,data.remaining);
    if(published) *published=data;
    Expire(c,generation);
    const auto instance=actor_lifetime::BridgeInstance();
    if(!generation || !instance || !Ready(c,game,data)) { token=0; return; }
    if(!token || !SameSelection(data,target.sample)) {
        target={data,generation,instance,0};
        do { token=(instance+0x67d2bf3100000ull+(++serial))&TicketMask; } while(!token);
    }
    target.sampled=GetTickCount();
    SnapshotValue(ActionSlot,static_cast<double>(token));
}
void Handle(const TrainerContext& c,const gameplay_state::State& game,uint64_t generation,
            const double args[8],TrainerResult& result) {
    result={37,L"Spell choice expired. Check the current scene and learned spell list."};
    Expire(c,generation);
    if(!token || args[0]!=static_cast<double>(token)) return;
    token=0;
    if(!IsInteger(args[1],0,5) || !IsInteger(args[2],0,1)) return;
    for(unsigned i=3;i<8;i++) if(args[i]!=0) return;
    const unsigned family=unsigned(args[1]);
    Reading data{};
    if(!Stable(c,game,data) || !SameSelection(data,target.sample) || !Ready(c,game,data)) return;
    if(!data.levels[family] || Families[family].cost==255) {
        result={38,L"Choose a learned non-Cure spell. Cure always has its own MP rule."}; return;
    }
    // Setting a family bit prevents the low-MP exception. The original menu
    // clears that same bit when allowing it. Preserve all 31 unrelated bits.
    const unsigned bit=1u<<family;
    const unsigned next=args[2]!=0 ? data.rules&~bit : data.rules|bit;
    auto word=&At<LONG>(Rules);
    if(!Scene(c,data) || !Writable(word,sizeof *word) || DWORD(GetTickCount()-target.sampled)>1000) return;
    if(next==data.rules) {
        if(At<unsigned>(Rules)==data.rules) result={0,L"The selected MP rule is already active."};
        return;
    }
#ifdef KH2_MAGIC_PLANNER_TESTS
    if(beforeExchange) beforeExchange();
#endif
    if(unsigned(InterlockedCompareExchange(word,LONG(next),LONG(data.rules)))!=data.rules) return;
#ifdef KH2_MAGIC_PLANNER_TESTS
    if(afterExchange) afterExchange();
#endif
    result={39,L"MP rule change was not confirmed. Inspect the spell menu before making another change."};
    data.rules=next;
    Reading confirmed{};
    if(!Scene(c,data) || !Capture(c,game,confirmed) || !SameSelection(data,confirmed)) return;
    result={0,args[2]!=0 ? L"Low-MP charge allowed for the selected spell." :
                           L"Low-MP charge prevented for the selected spell."};
}
}
