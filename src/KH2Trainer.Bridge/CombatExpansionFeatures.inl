// Scoped native combat requests. Included after GameplayStateSupport.
// Evidence and original-byte provenance: expansion-implementation-20261101/combat.
#pragma once
#include <intrin.h>
namespace combat_expansion {
using combat::Field;
enum Kind : unsigned { None, Summon, Limit, Reaction, Distract, RetireAttack };
enum Outcome : unsigned { Idle, Queued, Submitted, Cancelled, Expired, Rejected, SceneChanged };
enum Reason : unsigned { Ready, Busy, Unavailable, CodeMismatch, BindingChanged, NativeRefused, HostLost, ForeignHook };
constexpr unsigned First=560,Last=578;
constexpr unsigned Summons[]={447,89,88,306};
constexpr unsigned Limits[]={82,74,139,255,338,282,344,351,357,376,405,415,569,484,620};
constexpr uintptr_t CommandSlot=0x5C4C68+24,AttackSlot=0x5CE6C0+24;
using CommandFn=uintptr_t(__fastcall*)(uintptr_t);
// Optional menu-5 filter. Its lifetime is strictly limited to a shortcut round.
using ShortcutFilter=uintptr_t(*)(CommandFn,uintptr_t);
ShortcutFilter shortcutFilter=nullptr;
using AttackFn=void(__fastcall*)(uintptr_t,uintptr_t);
using SubmitFn=bool(__fastcall*)(uintptr_t,uintptr_t,void*);
#include "CombatExpansionPins.inl"
struct Lease {
    uintptr_t base=0,player=0,status=0,scheduler=0,heap=0,controller=0;
    int generation=0; BYTE map[10]{};
};
struct Pending {
    Kind kind=None;unsigned choice=0;DWORD started=0,timeout=0;Lease lease{};
    uintptr_t target=0,targetStatus=0;int targetGeneration=0;
} pending;
struct Receipt { Outcome outcome=Idle;unsigned kind=0,command=0,nonce=0,serial=0;Reason reason=Ready; } receipt;
uintptr_t commandHookBase=0,attackHookBase=0;
#ifdef KH2_COMBAT_EXPANSION_TESTS
gameplay_state::State (*testScene)(const TrainerContext&)=nullptr;
CommandFn testCommand=nullptr;AttackFn testAttack=nullptr,testDestroy=nullptr;
SubmitFn testSubmit=nullptr;
unsigned testScans=0;
bool testPrivateImage=true;
#endif
uintptr_t __fastcall CommandFrame(uintptr_t controller);
void __fastcall AttackFrame(uintptr_t object,uintptr_t workspace);
bool Thread() {return g_base&&g_gameThread&&g_gameThread==GetCurrentThreadId();}
bool CommandOwned(uintptr_t callback) {
    return commandHookBase==g_base&&g_base&&callback==reinterpret_cast<uintptr_t>(CommandFrame)&&
        At<uintptr_t>(CommandSlot)==callback;
}
bool AttackOwned(uintptr_t callback) {
    return attackHookBase==g_base&&g_base&&callback==reinterpret_cast<uintptr_t>(AttackFrame)&&
        At<uintptr_t>(AttackSlot)==callback;
}
bool CodeReady() {
    if(!g_base)return false;
    for(const auto& p:kPins)if(!drive_features::Range(g_base+p.rva,p.size)||
        memcmp(reinterpret_cast<void*>(g_base+p.rva),p.bytes,p.size))return false;
    const uint16_t formItems[]={0,26,27,563,31,29};
    if(memcmp(reinterpret_cast<void*>(g_base+0x5C5D08),formItems,sizeof(formItems)))return false;
    return (At<uintptr_t>(CommandSlot)==g_base+0x3F2470||CommandOwned(At<uintptr_t>(CommandSlot)))&&
        At<uintptr_t>(0x5CE6C0)==g_base+0x40F4C0&&
        (At<uintptr_t>(AttackSlot)==g_base+0x40F610||AttackOwned(At<uintptr_t>(AttackSlot)));
}
bool SwapHook(uintptr_t rva,uintptr_t original,uintptr_t wrapper,uintptr_t& owner,bool install) {
    if(!Thread())return false;
    auto cell=reinterpret_cast<void* volatile*>(g_base+rva);
    MEMORY_BASIC_INFORMATION mbi{};
    if(!VirtualQuery(const_cast<void*>(reinterpret_cast<const volatile void*>(cell)),&mbi,sizeof(mbi))||mbi.State!=MEM_COMMIT||
        (mbi.Protect&(PAGE_NOACCESS|PAGE_GUARD)))return false;
#ifdef KH2_COMBAT_EXPANSION_TESTS
    if(!testPrivateImage)
#endif
    if(mbi.Type!=MEM_IMAGE||reinterpret_cast<uintptr_t>(mbi.AllocationBase)!=g_base)return false;
    const uintptr_t current=At<uintptr_t>(rva);
    if(!install&&current!=wrapper) {owner=0;return true;}
    if(install&&current==wrapper)return owner==g_base;
    if(current!=(install?original:wrapper))return false;
    DWORD protection=0;
    if(!VirtualProtect(reinterpret_cast<void*>(g_base+rva),8,PAGE_READWRITE,&protection))return false;
    const bool changed=InterlockedCompareExchangePointer(cell,reinterpret_cast<void*>(install?wrapper:original),
        reinterpret_cast<void*>(current))==reinterpret_cast<void*>(current);
    DWORD ignored=0;const bool restored=VirtualProtect(reinterpret_cast<void*>(g_base+rva),8,protection,&ignored)!=FALSE;
    if(changed)owner=install?g_base:0;
    return changed&&restored;
}
void Cleanup() {
    if(!Thread())return;
    if(!shortcutFilter && commandHookBase==g_base)SwapHook(CommandSlot,g_base+0x3F2470,reinterpret_cast<uintptr_t>(CommandFrame),commandHookBase,false);
    if(attackHookBase==g_base)SwapHook(AttackSlot,g_base+0x40F610,reinterpret_cast<uintptr_t>(AttackFrame),attackHookBase,false);
}
bool Fresh(const TrainerContext& c,Lease& out) {
    out={};
    if(!Thread()||!combat::HostFresh()||!c.sceneReady||c.base!=g_base||!c.player||!c.status)return false;
#ifdef KH2_COMBAT_EXPANSION_TESTS
    const auto state=testScene?testScene(c):gameplay_state::Inspect(c);
#else
    const auto state=gameplay_state::Inspect(c);
#endif
    if(!state.known||!state.controllable||state.role!=player_role::Sora||state.form!=0||
        !player_role::AllocatedStatus(c.status)||!drive_features::Range(c.player,3588)||
        Field<uintptr_t>(c.player,1472)!=c.status||DecodePacked(Field<uint32_t>(c.status,616))!=c.player)return false;
    const uintptr_t controller=g_base+0x2A10620;
    if(At<uintptr_t>(0x2A105D0)!=c.player||!drive_features::Range(controller,3137)||
        Field<uintptr_t>(c.player,3536)!=controller||Field<uintptr_t>(c.player,3520)!=controller||
        Field<uintptr_t>(controller,2784)!=c.player||Field<uintptr_t>(controller,3128)!=c.player||
        Field<uintptr_t>(controller,0)!=g_base+0x5C4C68||(Field<unsigned>(controller,36)&3))return false;
    out={g_base,c.player,c.status,At<uintptr_t>(0x716868),At<uintptr_t>(0x9BA920),controller,Field<int>(c.status,612),{}};
    if(!out.scheduler||!out.heap)return false;
    memcpy(out.map,reinterpret_cast<void*>(g_base+0x717008),10);return true;
}
bool Same(const Lease& a,const Lease& b) {
    return a.base==b.base&&a.player==b.player&&a.status==b.status&&a.generation==b.generation&&
        a.scheduler==b.scheduler&&a.heap==b.heap&&a.controller==b.controller&&!memcmp(a.map,b.map,10);
}
void Finish(Outcome result,Reason why=Ready,unsigned command=0) {
    receipt.outcome=result;receipt.reason=why;receipt.command=command;pending={};
}
bool StillPending(const TrainerContext& c) {
    if(!pending.kind)return false;
    if(!combat::HostFresh()){Finish(Cancelled,HostLost);return false;}
    if(DWORD(GetTickCount()-pending.started)>=pending.timeout){Finish(Expired,Unavailable);return false;}
    Lease now{};
    if(!Fresh(c,now)||!Same(now,pending.lease)){Finish(SceneChanged,BindingChanged);return false;}
    if(!CodeReady()){Finish(Rejected,CodeMismatch);return false;}
    return true;
}
bool CommandTable(drive_features::WeaponSpan& span) {
    const uintptr_t bar=At<uintptr_t>(0x2AE5E50);
    if(bar<g_base+drive_features::revert_lock::ArenaRva+16||bar>=g_base+kh2dev::kImageSize||
        !drive_features::Range(bar-16,32)||Field<unsigned>(bar-16,0)>g_base+kh2dev::kImageSize-bar||
        !drive_features::SystemTableSpan(0x00646D63,0x2A161E8,span)||span.size<8)return false;
    const int count=Field<int>(span.data,4);
    if(count<1||count>65536||uint64_t(count)*48+8>span.size)return false;
    unsigned previous=0;
    for(int i=0;i<count;++i){const unsigned id=Field<uint16_t>(span.data+8+48*SIZE_T(i),0);if(i&&id<=previous)return false;previous=id;}
    return true;
}
uintptr_t FindRow(const drive_features::WeaponSpan& span,unsigned id) {
    int low=0,high=Field<int>(span.data,4)-1;
    while(low<=high){const int m=low+(high-low)/2;const uintptr_t r=span.data+8+48*SIZE_T(m);
        const unsigned value=Field<uint16_t>(r,0);if(value==id)return r;if(value<id)low=m+1;else high=m-1;}
    return 0;
}
bool RowReady(const drive_features::WeaponSpan& span,uintptr_t row) {
    if(!row||Field<signed char>(row,6)>=0||Field<BYTE>(row,31)>2)return false;
    // Native admission follows kind aliases. Reject dangling aliases and cycles.
    unsigned seen[32]{},count=0;uintptr_t current=row;
    for(;;){const unsigned id=Field<uint16_t>(current,0),kind=Field<uint16_t>(current,2);
        if(count==_countof(seen))return false;
        for(unsigned i=0;i<count;++i)if(seen[i]==id)return false;
        seen[count++]=id;
        if(Field<uint16_t>(current,44)&1)return false;
        if(kind==2)return false; // 3B68B0 remaps magic IDs through spell level.
        if(kind==id)return true;
        current=FindRow(span,kind);if(!current)return false;}
}
bool GenieReady() {
    // 3DE460 divides by the count of unlocked forms1,2,4,5. Mirror the
    // read-only item getter after validating its table and each required row.
    drive_features::WeaponSpan table{};
    if(!drive_features::SystemTableSpan(0x6D657469,0x2A25370,table)||table.size<8)return false;
    const int count=Field<int>(table.data,4);
    if(count<1||count>65536||uint64_t(count)*24+8>table.size)return false;
    const unsigned items[]={26,27,31,29};unsigned owned=0;
    for(unsigned item:items){uintptr_t row=0;for(int i=0;i<count;++i){const uintptr_t r=table.data+8+24*SIZE_T(i);if(Field<uint16_t>(r,0)==item){row=r;break;}}
        if(!row)return false;const unsigned index=Field<uint16_t>(row,18);
        if(Field<BYTE>(row,3)&1){if(index>=2048)return false;owned+=(At<unsigned>(0x9A98B0+14016+4*(index>>5))>>(index&31))&1;}
        else if(Field<BYTE>(row,2)!=19){if(index>=320)return false;owned+=At<BYTE>(0x9A98B0+13696+index)!=0;}}
    return owned!=0;
}
bool ContextCopy(const TrainerContext& c,uintptr_t entry,BYTE (&aux)[20],bool reaction) {
    const unsigned packed=Field<unsigned>(entry,8);
    uintptr_t source=packed?DecodePacked(packed):g_base+combat::LockRva+4;
    if(reaction&&!packed)return false;
    if(!drive_features::Range(source,20))return false;
    if(!packed&&(Field<uintptr_t>(c.player,3528)!=g_base+combat::LockRva||At<uintptr_t>(combat::LockRva+56)!=c.player))return false;
    memcpy(aux,reinterpret_cast<void*>(source),20);
    const uintptr_t target=DecodePacked(*reinterpret_cast<uint32_t*>(aux));
    if(target&&(!combat::Listed(target)||!drive_features::Range(target,3408)))return false;
    if(reaction){combat::Target enemy{};if(!combat::GetTarget(c,enemy,true)||target!=enemy.actor)return false;}
    return true;
}
struct Offered { uintptr_t row=0,entry=0;unsigned command=0;BYTE aux[20]{}; };
bool AdmissionActor(uintptr_t actor,uintptr_t row) {
    if(!drive_features::Range(actor,3408))return false;
    // 3BA070 may dereference the packed Actor+12 parameter block before any
    // other admission check. A live list entry alone does not prove that block.
    return !(Field<unsigned>(row,12)&2)||drive_features::Range(DecodePacked(Field<uint32_t>(actor,12)),16);
}
bool OfferedEntry(const TrainerContext& c,const drive_features::WeaponSpan& span,uintptr_t entry,bool reaction,Offered& out) {
    out={};const unsigned id=Field<uint16_t>(entry,2);
    if(!id||Field<BYTE>(entry,5)>=4)return false;
    const uintptr_t row=FindRow(span,id);
    if(!RowReady(span,row)||!ContextCopy(c,entry,out.aux,reaction))return false;
    const uintptr_t target=DecodePacked(*reinterpret_cast<uint32_t*>(out.aux));
    if(Field<BYTE>(row,31)&&!target)return false;
    if(!AdmissionActor(c.player,row)||(Field<BYTE>(row,31)&&!AdmissionActor(target,row)))return false;
    if(id==89&&!GenieReady())return false;
    out.row=row;out.entry=entry;out.command=id;return true;
}
unsigned MenuMask(const TrainerContext& c,Kind kind,unsigned choice,Offered* chosen=nullptr) {
    if(kind!=Summon&&kind!=Limit&&kind!=Reaction)return 0;
    if(kind==Summon&&(At<unsigned>(0x2A24EDC)||At<uintptr_t>(0x2A24EF8)||At<uintptr_t>(0x2AE9FA8)))return 0;
    drive_features::WeaponSpan span{};if(!CommandTable(span))return 0;
    const uintptr_t controller=g_base+0x2A10620;
    if(kind==Reaction){Offered offer{};if(!OfferedEntry(c,span,controller+2880,true,offer))return 0;if(chosen)*chosen=offer;return 1;}
    const uintptr_t menu=controller+(kind==Summon?936:1192);
    const unsigned* ids=kind==Summon?Summons:Limits;const unsigned n=kind==Summon?_countof(Summons):_countof(Limits);
    const int count=Field<int>(menu,16);
    if(Field<unsigned>(menu,0)!=(kind==Summon?7u:9u)||Field<uintptr_t>(menu,8)!=controller||count<0||count>8)return 0;
    unsigned mask=0;
    for(int i=0;i<count;++i){Offered offer{};if(!OfferedEntry(c,span,menu+20+12*SIZE_T(i),false,offer))continue;
        for(unsigned j=0;j<n;++j)if(offer.command==ids[j]){mask|=1u<<j;if(chosen&&!chosen->row&&(!choice||choice==j+1))*chosen=offer;}}
    return mask;
}
void ProcessCommand(uintptr_t controller) {
    if(!pending.kind||pending.kind>Reaction)return;
    const TrainerContext c=MakeTrainerContext();
    if(!StillPending(c)||controller!=pending.lease.controller||Field<uint16_t>(controller,8))return;
    Offered offer{};MenuMask(c,pending.kind,pending.choice,&offer);if(!offer.row)return;
    SubmitFn submit=reinterpret_cast<SubmitFn>(g_base+0x3B22D0);
#ifdef KH2_COMBAT_EXPANSION_TESTS
    submit=testSubmit;
#endif
    const Kind kind=pending.kind;
    // No user-controlled pointer or command ID enters this native submission.
    const bool accepted=submit(controller,offer.row,offer.aux);
    if(accepted&&kind==Reaction)Field<BYTE>(controller,12)|=0x10;
    Finish(accepted?Submitted:Rejected,accepted?Ready:NativeRefused,offer.command);
}
uintptr_t __fastcall CommandFrame(uintptr_t controller) {
    CommandFn original=reinterpret_cast<CommandFn>(g_base+0x3F2470);
#ifdef KH2_COMBAT_EXPANSION_TESTS
    original=testCommand;
#endif
    const uintptr_t result=shortcutFilter && Thread() && CommandOwned(reinterpret_cast<uintptr_t>(CommandFrame))
        ? shortcutFilter(original,controller) : original(controller);
    __try{if(CommandOwned(reinterpret_cast<uintptr_t>(CommandFrame)))ProcessCommand(controller);}
    __except(EXCEPTION_EXECUTE_HANDLER){Finish(Rejected,BindingChanged);}
    return result;
}

// Enemy and attack operations are defined separately to keep native action
// admission and the object-lifetime contract independently reviewable.
#include "CombatExpansionTargetSupport.inl"

bool Handle(const TrainerContext& c,unsigned slot,const double args[8],TrainerResult& result) {
    if(slot<First||slot>Last)return false;
    result={1,L"This combat observation is read-only."};if(slot>565)return true;
    result={2,L"Invalid combat action arguments."};if(!args)return true;
    if(slot==565){if(!IsInteger(args[0],0,4294967295.0)||!IsInteger(args[1],0,4294967295.0)||(!args[0]&&!args[1]))return true;
        for(unsigned i=2;i<8;++i)if(args[i]!=0)return true;
        if(!Thread()){result={3,L"Combat action cancellation requires the update thread."};return true;}
        if(pending.kind&&receipt.nonce==unsigned(args[0])&&(!args[1]||receipt.serial==unsigned(args[1]))){Finish(Cancelled);Cleanup();}
        result={0,L"Matching combat request cancelled if it was still pending."};return true;}
    const Kind kind=static_cast<Kind>(slot-559);const unsigned maxChoice=kind==Summon?4:kind==Limit?15:kind==Distract?2:0;
    if(!IsInteger(args[0],0,maxChoice)||!IsInteger(args[1],0,4294967295.0)||!IsInteger(args[2],0,30))return true;
    for(unsigned i=3;i<8;++i)if(args[i]!=0)return true;
    Lease fresh{};
    if(pending.kind){result={3,L"Another combat request is pending."};return true;}
    Cleanup();
    if(!Fresh(c,fresh)||!CodeReady()||commandHookBase||attackHookBase){result={3,L"A controllable base Sora, a fresh connection and the original combat code are required."};return true;}
    if(kind==Distract&&!DistractionMask(c)){result={3,L"Lock on to an eligible enemy with an available ally first."};return true;}
    combat::Target selected{};
    if(kind==RetireAttack&&(!combat::GetTarget(c,selected,true)||!AttackCandidates(c))){result={3,L"The locked enemy has no eligible current attack object."};return true;}
    bool installed=true;
    if(kind<=Reaction){gameplay_state::commandFrameHookOwned=CommandOwned;installed=SwapHook(CommandSlot,g_base+0x3F2470,reinterpret_cast<uintptr_t>(CommandFrame),commandHookBase,true);}
    if(kind==RetireAttack)installed=SwapHook(AttackSlot,g_base+0x40F610,reinterpret_cast<uintptr_t>(AttackFrame),attackHookBase,true);
    if(!installed){Cleanup();result={3,L"The native combat callback is owned by another component or cannot be changed."};return true;}
    unsigned serial=receipt.serial+1;if(!serial)serial=1;
    receipt={Queued,unsigned(kind),0,unsigned(args[1]),serial,Ready};
    pending={kind,unsigned(args[0]),GetTickCount(),DWORD(args[2]?args[2]*1000:5000),fresh};
    if(kind==RetireAttack){pending.target=selected.actor;pending.targetStatus=selected.status;pending.targetGeneration=Field<int>(selected.status,612);}
    if(kind==Distract)ProcessDistraction(c);
    result={0,L"Combat request accepted. Native submission and its result are reported separately."};return true;
}
void Tick(const TrainerContext& c) {if(!Thread())return;if(pending.kind)StillPending(c);if(!pending.kind)Cleanup();}
void Reset(const TrainerContext&) {if(!Thread())return;if(pending.kind)Finish(Cancelled,HostLost);Cleanup();}
void Snapshot(const TrainerContext& c) {
    SnapshotValue(566,pending.kind);SnapshotValue(567,receipt.outcome);SnapshotValue(568,receipt.command);
    SnapshotValue(569,receipt.nonce);SnapshotValue(570,receipt.serial);SnapshotValue(571,receipt.reason);
    SnapshotValue(578,receipt.kind);
    // Publication happens at the bridge's existing 100ms cadence. No idle Tick scan.
    Lease lease{};if(shortcutFilter||!Fresh(c,lease)||!CodeReady())return;
    SnapshotValue(572,MenuMask(c,Summon,0));SnapshotValue(573,MenuMask(c,Limit,0));
    Offered reaction{};const bool ready=MenuMask(c,Reaction,0,&reaction)!=0;
    SnapshotValue(574,ready?reaction.command:0);SnapshotValue(575,ready?1:0);
    SnapshotValue(576,DistractionMask(c));SnapshotValue(577,AttackCandidates(c));
}
}
bool CombatExpansionHandle(const TrainerContext& c,unsigned slot,const double args[8],TrainerResult& result){return combat_expansion::Handle(c,slot,args,result);}
void CombatExpansionTick(const TrainerContext& c){combat_expansion::Tick(c);}
void CombatExpansionReset(const TrainerContext& c){combat_expansion::Reset(c);}
void CombatExpansionSnapshot(const TrainerContext& c){combat_expansion::Snapshot(c);}
void CombatExpansionCapabilities(){for(unsigned s=combat_expansion::First;s<=combat_expansion::Last;++s)SupportCapability(s);}
