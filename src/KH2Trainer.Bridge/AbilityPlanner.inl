#pragma once
// Base-page AP accounting from the retail ability menu. Drive inheritance
// changes which effects apply, never the budget available for another copy.
namespace ability_planner {
#include "AbilityRows.inl"
using field_snapshot::Read;
constexpr unsigned Slot=579, ActionSlot=596;
constexpr uint64_t TicketMask=(1ull<<52)-1;
constexpr unsigned ItemRows=535, StatOffset=8+24*ItemRows, StatRows=151;
static_assert(ItemBytes==StatOffset+8+16*StatRows && ActionSlot==Slot+1+80/5);
void Capabilities() { for(unsigned i=Slot;i<=ActionSlot;++i) SupportCapability(i); }

struct Sample {
    uintptr_t actor, status, heap, field, actors, map, items, levels, params;
    unsigned maximum, base, used, form, mode, difficulty, boost, level;
    bool roxas;
    BYTE room[10], equipment[36]; // armor/accessory slot counts and all sixteen slots
    WORD weapons[2], learned[80];
};
struct Ticket { Sample data; uint64_t generation, instance; DWORD sampled; };
Ticket target{};
uint64_t token=0, serial=0;
#ifdef KH2_ABILITY_TESTS
void (*afterCapture)()=nullptr;
void (*refreshForTest)(const TrainerContext&,const progression::RefreshSet&)=nullptr;
#endif
bool Same(const Sample& a,const Sample& b) {
    return a.actor==b.actor && a.status==b.status && a.heap==b.heap && a.field==b.field &&
        a.actors==b.actors && a.map==b.map && a.items==b.items && a.levels==b.levels && a.params==b.params &&
        a.maximum==b.maximum && a.base==b.base && a.used==b.used && a.form==b.form && a.mode==b.mode &&
        a.difficulty==b.difficulty && a.boost==b.boost && a.level==b.level && a.roxas==b.roxas &&
        !memcmp(a.room,b.room,sizeof a.room) && !memcmp(a.weapons,b.weapons,sizeof a.weapons) &&
        !memcmp(a.equipment,b.equipment,sizeof a.equipment) && !memcmp(a.learned,b.learned,sizeof a.learned);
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
bool ReadBudget(const TrainerContext& c,Sample& s) {
    const auto save=progression::Character(c,1);
    s.boost=Read<BYTE>(save,8);
    s.level=Read<BYTE>(save,15);
    s.difficulty=At<unsigned>(0x9ABD48);
    if(s.boost>100 || !s.level || s.level>99 || s.difficulty>3) return false;
    // In the pinned Steam table, row 1 of character 1 starts at 68.
    const unsigned ap=Read<BYTE>(s.levels,68+16*(s.level-1)+7);
    s.base=s.boost+(s.difficulty==3 ? 3*ap/2 : ap);
    if(s.base>199 || s.base!=Read<WORD>(c.status,406)) return false;
    s.maximum=s.base;
    memcpy(s.weapons,reinterpret_cast<const void*>(save),sizeof s.weapons);
    memcpy(s.equipment,reinterpret_cast<const void*>(save+16),sizeof s.equipment);
    if(s.equipment[0]>8 || s.equipment[1]>8 || s.equipment[2]>8) return false;
    const progression::ItemTable table{s.items+8,ItemRows};
    for(auto id:s.weapons) if(id) {
        auto row=progression::FindItem(table,id);
        if(!row || row[2]<2 || row[2]>13) return false;
    }
    // All retail weapon and armor stat records grant zero AP. Only accessories
    // use a nonzero bonus. Their stat IDs are sparse, not array positions.
    for(unsigned group=0;group<2;++group) for(unsigned i=0;i<s.equipment[group];++i) {
        WORD id=0;
        memcpy(&id,s.equipment+4+group*16+2*i,sizeof id);
        if(!id) continue;
        auto row=progression::FindItem(table,id);
        if(!row || row[2]!=14+group) return false;
        if(group==0) continue;
        const auto stat=*reinterpret_cast<const WORD*>(row+4);
        const uintptr_t stats=s.items+StatOffset+8;
        unsigned n=0;
        while(n<StatRows && Read<WORD>(stats,n*16)!=stat) ++n;
        if(n==StatRows) return false;
        s.maximum+=Read<BYTE>(stats,16*n+7);
    }
    return s.maximum<=439 && Read<WORD>(c.status,398)==s.maximum;
}
bool Capture(const TrainerContext& c,const gameplay_state::State& game,Sample& s) {
    if(!g_base || c.base!=g_base || !c.sceneReady || !c.player || !c.status || !game.known ||
        (game.blockers&(gameplay_state::Unknown|gameplay_state::Loading|gameplay_state::Transition|
                        gameplay_state::NoPlayer|gameplay_state::Dead)) ||
        At<uintptr_t>(0x2A105D0)!=c.player || At<uintptr_t>(0x2AE9FA8) ||
        At<uint64_t>(progression::SaveRva)!=0x0000003A4A32484BULL) return false;
    s.roxas=game.role==player_role::Roxas;
    if(s.roxas ? (game.characterId!=14 || (game.form && game.form!=10)) :
        (game.role!=player_role::Sora || game.characterId!=1 || game.form<0 || game.form>6)) return false;
    field_snapshot::SampleRegions pages{};
    s.actor=c.player; s.status=c.status; s.form=unsigned(game.form);
    const auto save=progression::Character(c,1);
    const uintptr_t form=s.form ? save+3588+56*(s.form-1) : 0;
    uintptr_t actor=0,character=0,record=0;
    if(!pages.Covers(c.player,3556) || !pages.Covers(c.status,632) || !pages.Covers(save,276) ||
       Read<uintptr_t>(c.player,1472)!=c.status || Read<unsigned>(c.player,3552)!=s.form ||
       Read<unsigned>(c.status,608)!=game.characterId ||
       !field_snapshot::Link(c.status,616,actor) || actor!=c.player ||
       !field_snapshot::Link(c.status,592,character) || character!=save ||
       !field_snapshot::Link(c.status,596,record) || record!=form) return false;
    s.mode=Read<BYTE>(c.status,431);
    s.heap=At<uintptr_t>(0x9BA920); s.field=At<uintptr_t>(0x716868);
    s.actors=At<uintptr_t>(0x2A17180); s.map=At<uintptr_t>(0x2A0FF68);
    memcpy(s.room,&At<BYTE>(0x717008),sizeof s.room);
    s.items=At<uintptr_t>(0x2A25370); s.levels=At<uintptr_t>(0x2AE58A8); s.params=At<uintptr_t>(0x2AE5760);
    if((s.items&3) || (s.levels&3) || !pages.Covers(s.items,ItemBytes) ||
       At<uintptr_t>(0x2AEA8A0)!=s.items+StatOffset ||
       !pages.Covers(s.levels,sizeof party_levels::OriginalTable) ||
       memcmp(reinterpret_cast<const void*>(s.levels),party_levels::OriginalTable,sizeof party_levels::OriginalTable) ||
       world_level::Hash(reinterpret_cast<const BYTE*>(s.items),ItemBytes)!=ItemHash || !ReadBudget(c,s)) return false;
    memcpy(s.learned,reinterpret_cast<const void*>(save+84),sizeof s.learned);
    s.used=0;
    for(WORD word:s.learned) if(word) {
        const auto id=word&0x7fffu;
        if(!id || id>=_countof(CodesById) || !CodesById[id]) return false;
        const auto& skill=Skills[CodesById[id]];
        if(skill.id!=id || skill.cost>5) return false;
        if(word&0x8000) s.used+=skill.cost;
    }
    return s.used<=400;
}
bool Stable(const TrainerContext& c,const gameplay_state::State& game,Sample& data) {
    Sample again{};
    if(!Capture(c,game,data)) return false;
#ifdef KH2_ABILITY_TESTS
    if(afterCapture) afterCapture();
#endif
    return OriginalCode() && Capture(c,game,again) && Same(data,again);
}
bool Scene(const TrainerContext& c,const Sample& s) {
    return c.sceneReady && c.base==g_base && c.player==s.actor && c.status==s.status &&
        At<uintptr_t>(0x2A105D0)==c.player && s.heap && s.field && s.actors &&
        At<uintptr_t>(0x9BA920)==s.heap && At<uintptr_t>(0x716868)==s.field &&
        At<uintptr_t>(0x2A17180)==s.actors && At<uintptr_t>(0x2A0FF68)==s.map &&
        !memcmp(&At<BYTE>(0x717008),s.room,sizeof s.room) && !At<uintptr_t>(0x2AE9FA8) &&
        !At<uintptr_t>(0x9BA928) && !At<BYTE>(0x9BA8D1) && At<BYTE>(0x9BA8D0) && At<int>(0x716884)==1 &&
        !At<BYTE>(0x9006B0) && !At<uintptr_t>(0xAC0F48) && !At<uintptr_t>(0x2A11478) &&
        !At<BYTE>(0x9ACDD4) && !Read<unsigned>(c.player,3552) && Read<unsigned>(c.status,608)==1 &&
        !Read<uint32_t>(c.status,596) && Read<BYTE>(c.status,431)==1 &&
        !drive_features::trainerFormInFlight && drive_features::queue.phase==drive_features::Idle;
}
void Expire(const TrainerContext& c,uint64_t generation) {
    if(token && (!generation || generation!=target.generation || target.instance!=actor_lifetime::BridgeInstance() ||
       DWORD(GetTickCount()-target.sampled)>1000 || !Scene(c,target.data))) token=0;
}
bool Ready(const TrainerContext& c,const gameplay_state::State& game,const Sample& data,
           progression::RefreshSet& refresh) {
    uintptr_t drive=0;
    if(data.roxas || data.form || data.mode!=1 || !game.controllable || game.blockers ||
       !drive_features::AllowedThread() || !Scene(c,data) || !PlayerLiving(c) || !progression::SaveReady(c) ||
       !field_snapshot::Link(c.status,620,drive) || drive!=progression::Character(c,1) ||
       Read<BYTE>(c.status,433)>Read<BYTE>(c.status,434) || Read<BYTE>(c.status,434)>9) return false;
    // KH2's 3C2120 writes integer seconds into bytes before rebuilding.
    for(unsigned offset:{444u,448u}) {
        const auto value=Read<float>(c.status,offset);
        if(!isfinite(value) || value<0 || value>15300) return false;
    }
    for(unsigned offset:{436u,440u}) if(!isfinite(Read<float>(c.status,offset))) return false;
    progression::ItemTable items{};
    return progression::Items(c,items) && items.data==data.items+8 && items.count==ItemRows &&
        progression::CanRefresh(c,1,items,refresh) && refresh.count==1 && refresh.status[0]==c.status;
}
bool Fits(const Sample& data,unsigned index,unsigned id) {
    if(index>=80 || !id || id>=_countof(CodesById) || !CodesById[id] || data.learned[index]!=id) return false;
    const auto& skill=Skills[CodesById[id]];
    return skill.support && skill.kind==0 && skill.cost && data.used+skill.cost<=data.maximum;
}
void Snapshot(const TrainerContext& c,const gameplay_state::State& game,uint64_t generation) {
    Sample data{};
    if(!Stable(c,game,data)) { token=0; return; }
    uint64_t words[16]{};
    bool candidate=false;
    for(unsigned i=0;i<80;i++) {
        const auto w=data.learned[i];
        const auto code=CodesById[w&0x7fff];
        words[i/5]|=uint64_t(code|((w&0x8000)>>7))<<(9*(i%5));
        if(Fits(data,i,w)) candidate=true;
    }
    const uint64_t header=data.maximum|(uint64_t(data.base)<<16)|(uint64_t(data.used)<<32)|
        (uint64_t(data.form==10?7:data.form)<<41)|(uint64_t(data.roxas)<<44)|(uint64_t(data.boost)<<45);
    SnapshotValue(Slot,static_cast<double>(header));
    for(unsigned i=0;i<16;++i) SnapshotValue(Slot+1+i,static_cast<double>(words[i]));
    Expire(c,generation);
    const auto instance=actor_lifetime::BridgeInstance();
    progression::RefreshSet refresh{};
    if(!candidate || !generation || !instance || !Ready(c,game,data,refresh)) { token=0; return; }
    if(!token || !Same(data,target.data)) {
        target={data,generation,instance,0};
        do { token=(instance+0x34d749d120000ull+(++serial))&TicketMask; } while(!token);
    }
    target.sampled=GetTickCount();
    SnapshotValue(ActionSlot,static_cast<double>(token));
}
void Handle(const TrainerContext& c,const gameplay_state::State& game,uint64_t generation,
            const double args[8],TrainerResult& result) {
    result={34,L"Ability selection expired. Check the current scene and ability list."};
    Expire(c,generation);
    if(!token || args[0]!=static_cast<double>(token)) return;
    token=0;
    if(!IsInteger(args[1],0,79) || !IsInteger(args[2],1,_countof(CodesById)-1)) return;
    for(unsigned i=3;i<8;i++) if(args[i]!=0) return;
    const unsigned index=unsigned(args[1]), id=unsigned(args[2]);
    Sample data{};
    progression::RefreshSet refresh{};
    if(!Stable(c,game,data) || !Same(data,target.data) || !Ready(c,game,data,refresh)) return;
    if(!Fits(data,index,id)) {
        result={35,L"Choose an inactive learned support copy that fits the current AP budget."}; return;
    }
    const progression::ItemTable items{data.items+8,ItemRows};
    const auto item=progression::FindItem(items,id);
    if(!progression::AbilityItem(item)) return;
    const auto ordinal=*reinterpret_cast<const WORD*>(item+4);
    const auto learned=reinterpret_cast<WORD*>(progression::Character(c,1)+84);
#ifdef KH2_ABILITY_TESTS
    if(!refreshForTest) return;
#endif
    if(!Scene(c,data) || !Writable(learned,sizeof data.learned) ||
       memcmp(learned,data.learned,sizeof data.learned) ||
       At<uintptr_t>(0x2A25370)!=data.items || At<uintptr_t>(0x2AE58A8)!=data.levels ||
       At<uintptr_t>(0x2AEA8A0)!=data.items+StatOffset || At<uintptr_t>(0x2AE5760)!=data.params ||
       DWORD(GetTickCount()-target.sampled)>1000) return;
    // Compare the exact source slot again. The only direct change sets its enabled bit.
    const auto enabled=WORD(id|0x8000);
    if(WORD(InterlockedCompareExchange16(reinterpret_cast<volatile SHORT*>(learned+index),
                                        SHORT(enabled),SHORT(id)))!=id) return;
    result={36,L"Ability activation was not confirmed. Inspect the ability list before another action."};
#ifdef KH2_ABILITY_TESTS
    refreshForTest(c,refresh);
#else
    progression::Refresh(c,refresh);
#endif
    data.learned[index]=enabled;
    data.used+=Skills[CodesById[id]].cost;
    Sample confirmed{};
    if(!Scene(c,data) || !Capture(c,game,confirmed) || !Same(data,confirmed) ||
       !(Read<unsigned>(c.status,464+4*(ordinal/32))&(1u<<(ordinal%32)))) return;
    result={0,L"One learned support ability copy was enabled."};
}
}
