#pragma once
#include "ContactWindowRouter.h"
#include "ContactWindowPins.inl"
#include "MechanicsAttackTableSupport.inl"
namespace contact_window {
using script_expansion::Field;using script_expansion::Range;using script_expansion::WRange;
enum State:unsigned{Empty,Active,CleanupPending};
enum Reason:unsigned{None,Deadline,ContextChanged,ForeignHook,Stopped,Reset,HostLost,Fault};
struct Timer{uint32_t id;float time;};
struct HitList{uint32_t owner,bits[8],group,counter;float window;Timer timer[4];uint32_t next;};
static_assert(sizeof(HitList)==84,"Native hitlist layout");
struct Lease{State state=Empty;unsigned mode=0,receiver=0;uint64_t owner=0,bridge=0,generation=0,playerGeneration=0;
    uintptr_t actor=0,status=0,object=0;int statusGeneration=0;unsigned objectId=0;
    DWORD started=0,duration=0;float groupFactor=1;unsigned repeatPercent=100;script_expansion::Scene scene{};bool pinned=false;};
Lease lease{};contact_window_router::Router router;
using OriginalFn=uintptr_t(__fastcall*)(uintptr_t,uintptr_t,BYTE*);
thread_local unsigned depth=0;__declspec(align(8))volatile LONG64 invocation=0;
uint64_t retiredOwner=0;unsigned endReason=0,changed=0,skipped=0;DWORD lastPoll=0,lastReady=0;unsigned readyMask=0;
#ifdef KH2_CONTACT_WINDOW_TESTS
bool testControlled=true,testGeneration=true,testInstall=true,testRestore=true,testHook=false;uint64_t testActorGeneration=11,testPlayerGeneration=12;
OriginalFn testOriginal=nullptr;unsigned testListScans=0,testCalls=0;DWORD testNow=100000;
void(*testBeforeChange)(uintptr_t,unsigned)=nullptr;
#endif
DWORD Now(){
#ifdef KH2_CONTACT_WINDOW_TESTS
    return testNow;
#else
    return GetTickCount();
#endif
}
bool Thread(){return g_base&&g_gameThread&&g_gameThread==GetCurrentThreadId();}
bool Fresh(){return Thread()&&!InterlockedCompareExchange(&g_disabled,0,0)&&g_shared&&g_shared->hostHeartbeat&&DWORD(Now()-g_shared->hostHeartbeat)<=5000;}
bool Controlled(const TrainerContext& c){if(!Fresh()||c.base!=g_base||!c.sceneReady||!combat::PlayerReady(c)||At<uintptr_t>(0x2A11478))return false;
#ifdef KH2_CONTACT_WINDOW_TESTS
    return testControlled;
#else
    return gameplay_state::Inspect(c).controllable;
#endif
}
bool HookOwned(){
#ifdef KH2_CONTACT_WINDOW_TESTS
    return testHook;
#else
    return router.Owned();
#endif
}
bool HookValid(){
#ifdef KH2_CONTACT_WINDOW_TESTS
    return testHook;
#else
    return router.Verify();
#endif
}
bool HookPending(){
#ifdef KH2_CONTACT_WINDOW_TESTS
    return testHook;
#else
    return router.Pending();
#endif
}
bool CodeReady(){for(const auto& p:contact_window_pins::Pins){if(!Range(g_base+p.rva,p.size))return false;
    const uintptr_t hook=contact_window_router::CallRva;
    if(p.rva<=hook&&hook-p.rva<p.size&&HookOwned()){
        const SIZE_T n=hook-p.rva;if(At<BYTE>(hook)!=0xcc||memcmp(reinterpret_cast<void*>(g_base+p.rva),p.bytes,n)||
            memcmp(reinterpret_cast<void*>(g_base+hook+1),p.bytes+n+1,p.size-n-1))return false;
    }else if(memcmp(reinterpret_cast<void*>(g_base+p.rva),p.bytes,p.size))return false;
}return true;}
bool Shape(uintptr_t actor,uintptr_t status){
    return !(actor&15)&&Range(actor,3408)&&player_role::AllocatedStatus(status)&&Field<uintptr_t>(actor,1472)==status&&
        DecodePacked(Field<uint32_t>(actor,4))==actor&&(Field<unsigned>(actor,1736)&2)&&!(Field<unsigned>(actor,288)&0x10080000)&&
        DecodePacked(Field<unsigned>(status,616))==actor&&Field<int>(status)>0&&Field<int>(status)<=Field<int>(status,4)&&
        DecodePacked(Field<uint32_t>(actor,3224))==actor&&WRange(actor+3224,sizeof(HitList));
}
bool ListMember(uintptr_t wanted){
#ifdef KH2_CONTACT_WINDOW_TESTS
    ++testListScans;
#endif
    uintptr_t node=At<uintptr_t>(0x2A24AC0),last=0,anchor=node;unsigned count=0,power=1,length=0;bool found=false;
    while(node){if(++count>2048||!Range(node,84))return false;found|=node==wanted;last=node;
        const uint32_t raw=Field<uint32_t>(node,80);node=DecodePacked(raw);if(raw&&!node)return false;
        if(node&&node==anchor)return false;if(++length==power){anchor=node;power*=2;length=0;}}
    return found&&last==At<uintptr_t>(0x2A24AC8);
}
bool Select(const TrainerContext& c,unsigned receiver,uintptr_t& actor,uintptr_t& status,uintptr_t& object){
    actor=status=object=0;if(!Controlled(c)||receiver>1)return false;
    if(receiver){if(!mechanics_combat::Target(c,actor,status,object))return false;}
    else{actor=c.player;status=c.status;object=DecodePacked(Field<uint32_t>(actor,8));}
    return Shape(actor,status)&&Range(object,96);
}
uint64_t Observe(uintptr_t actor,const TrainerContext& c){
#ifdef KH2_CONTACT_WINDOW_TESTS
    return testGeneration?(actor==c.player?testPlayerGeneration:testActorGeneration):0;
#else
    return actor==c.player?actor_lifetime::ObserveCurrent(c):script_expansion::ObserveEnemyGeneration(actor);
#endif
}
bool Pin(uint64_t token){
#ifdef KH2_CONTACT_WINDOW_TESTS
    return token&&testGeneration;
#else
    return actor_lifetime::Pin(token);
#endif
}
bool GenerationReady(){
#ifdef KH2_CONTACT_WINDOW_TESTS
    return testGeneration;
#else
    // Snapshot hint only; Observe/Pin/Resolve run full integrity checks at
    // acquisition and during the active callback. Do not rescan observer code
    // merely because the trainer publishes an idle snapshot.
    return actor_lifetime::Status()==actor_lifetime::Observing;
#endif
}
void Unpin(uint64_t token){
#ifndef KH2_CONTACT_WINDOW_TESTS
    actor_lifetime::Unpin(token);
#else
    (void)token;
#endif
}
bool Generations(const TrainerContext& c){
#ifdef KH2_CONTACT_WINDOW_TESTS
    (void)c;
    return testGeneration&&lease.playerGeneration==testPlayerGeneration&&lease.generation==(lease.receiver?testActorGeneration:testPlayerGeneration);
#else
    // Resolve validates observer integrity, pinned live generation and current
    // actor-list membership. Controlled already performs the player's role
    // inspection. Do not create/rediscover watches inside a contact callback.
    if(actor_lifetime::Resolve(lease.generation)!=lease.actor)return false;
    return lease.playerGeneration==lease.generation?lease.actor==c.player:
        actor_lifetime::Resolve(lease.playerGeneration)==c.player;
#endif
}
bool Bound(const TrainerContext& c){if(lease.state!=Active||!Controlled(c)||DWORD(Now()-lease.started)>=lease.duration||
    lease.bridge!=command_challenge::bridge||!script_expansion::Same(lease.scene,c)||!Generations(c)||
    !Shape(lease.actor,lease.status)||Field<int>(lease.status,612)!=lease.statusGeneration||
    DecodePacked(Field<uint32_t>(lease.actor,8))!=lease.object)return false;
    return !lease.receiver||(At<int>(combat::LockRva)==2&&!At<unsigned>(combat::LockRva+12)&&
        DecodePacked(At<unsigned>(combat::LockRva+4))==lease.actor&&At<uintptr_t>(combat::LockRva+56)==c.player&&
        Field<uintptr_t>(c.player,3528)==g_base+combat::LockRva);
}
void End(unsigned reason){if(lease.state==Active){lease.state=CleanupPending;endReason=reason;
    if(lease.pinned){Unpin(lease.generation);if(lease.playerGeneration!=lease.generation)Unpin(lease.playerGeneration);lease.pinned=false;}}
    readyMask=0;lastReady=0;}
void Cleanup(){if(lease.state!=CleanupPending||!Thread()||depth)return;
#ifdef KH2_CONTACT_WINDOW_TESTS
    if(testRestore){testHook=false;At<BYTE>(contact_window_router::CallRva)=0xe8;}
#else
    router.Restore();
#endif
    if(!HookPending()){if(lease.owner)retiredOwner=lease.owner;lease={};}}
bool Attack(uintptr_t attack,uint32_t id){
    if(id<1||id>255||!Range(attack,200)||(Field<unsigned>(attack,8)&0x400)||Field<uint32_t>(attack,32)!=id||
        !(At<unsigned>(0x2A24AD0+4*(id>>5))&(1u<<(id&31))))return false;
    uintptr_t node=At<uintptr_t>(0x2A24B40),last=0,anchor=node;unsigned count=0,matching=0,power=1,length=0;bool found=false;
    while(node){if(++count>512||!Range(node,200))return false;found|=node==attack;matching+=Field<uint32_t>(node,32)==id;last=node;
        const uint32_t raw=Field<uint32_t>(node,196);node=DecodePacked(raw);if(raw&&!node)return false;
        if(node&&node==anchor)return false;if(++length==power){anchor=node;power*=2;length=0;}}
    return found&&matching==1&&last==At<uintptr_t>(0x2A24B48);
}
struct Observation{bool okay=false,flag4=false;uintptr_t list=0,attack=0,baseRow=0;uint32_t id=0,group=0;int free=-1;
    uint64_t generation=0;unsigned mode=0;HitList before{};mechanics_attack_table::Span table{};};
Observation Before(uintptr_t list,uintptr_t attack,BYTE* accepted){Observation o{};const TrainerContext c=MakeTrainerContext();
    if(!Bound(c)){End(!Fresh()?HostLost:DWORD(Now()-lease.started)>=lease.duration?Deadline:ContextChanged);return o;}
    if(!HookValid()){End(ForeignHook);return o;}if(!CodeReady()){End(Fault);return o;}
    if(list!=lease.actor+3224||!Range(attack,200)||
       !WRange(reinterpret_cast<uintptr_t>(accepted),1)||!ListMember(list)||!mechanics_attack_table::ReadSpan(o.table))return o;
    o.id=Field<uint32_t>(attack,32);o.group=Field<uint32_t>(attack,36);o.baseRow=Field<uintptr_t>(attack,48);
    if(!Attack(attack,o.id)||!mechanics_attack_table::RowMember(o.table,o.baseRow)||
       Field<BYTE>(o.baseRow,4)==5||Field<BYTE>(o.baseRow,4)==6)return o;
    memcpy(&o.before,reinterpret_cast<void*>(list),sizeof(o.before));
    // CF600 allocates a fresh repeat timer even when an already-seen ID is
    // rejected. Single-hit must also suppress that fresh timer, otherwise the
    // next rejected contact would re-enable this attack when its timer expires.
    if(((o.before.bits[o.id>>5]&(1u<<(o.id&31)))&&lease.mode!=3)||!isfinite(o.before.window)||fabsf(o.before.window)>100000)return o;
    for(unsigned i=0;i<4;++i){if(o.before.timer[i].id==o.id)return o;
        if(o.before.timer[i].id>255||(o.before.timer[i].id&&(!isfinite(o.before.timer[i].time)||fabsf(o.before.timer[i].time)>65535)))return o;
        if(!o.before.timer[i].id&&o.free<0)o.free=int(i);}
    o.flag4=(Field<unsigned>(lease.actor,1736)&4)!=0;
    if(lease.mode==1&&!o.flag4)return o;if(lease.mode!=1&&o.free<0)return o;
    o.list=list;o.attack=attack;o.generation=lease.generation;o.mode=lease.mode;o.okay=true;return o;
}
bool SameTimer(const Timer& a,const Timer& b){return !memcmp(&a,&b,sizeof(a));}
void After(const Observation& o,uintptr_t selected,BYTE* accepted){if(!o.okay)return;const TrainerContext c=MakeTrainerContext();
    if(!Bound(c)){End(!Fresh()?HostLost:DWORD(Now()-lease.started)>=lease.duration?Deadline:ContextChanged);return;}
    if(!HookValid()){End(ForeignHook);return;}if(!CodeReady()){End(Fault);return;}
    const bool seen=(o.before.bits[o.id>>5]&(1u<<(o.id&31)))!=0;
    const BYTE expectedAccept=BYTE(o.mode==3&&seen?0:1);
    if(lease.generation!=o.generation||lease.mode!=o.mode||
       !Range(reinterpret_cast<uintptr_t>(accepted),1)||*accepted!=expectedAccept||!Attack(o.attack,o.id)||
       Field<uintptr_t>(o.attack,48)!=o.baseRow||Field<uint32_t>(o.attack,36)!=o.group)return;
    mechanics_attack_table::Span table;if(!mechanics_attack_table::ReadSpan(table)||!mechanics_attack_table::Same(table,o.table)||
        !mechanics_attack_table::RowMember(table,selected)||Field<BYTE>(selected,1)!=Field<BYTE>(o.baseRow,1)||
        Field<uint16_t>(selected,2)!=Field<uint16_t>(o.baseRow,2))return;
    HitList expected=o.before;expected.bits[o.id>>5]|=1u<<(o.id&31);
    if(expectedAccept){expected.group=o.group;expected.counter=o.before.group==o.group?o.before.counter+1:0;if(o.flag4)expected.window=30;}
    const unsigned timer=Field<uint16_t>(selected,38);
    if(timer&&o.free>=0)expected.timer[o.free]={o.id,float(timer)};
    HitList actual;memcpy(&actual,reinterpret_cast<void*>(o.list),sizeof(actual));
    if(memcmp(&actual,&expected,sizeof(actual)))return;
#ifdef KH2_CONTACT_WINDOW_TESTS
    if(testBeforeChange)testBeforeChange(o.list,o.mode);
#endif
    if(o.mode==1){const float value=30*lease.groupFactor;if(value==30)return;
        LONG oldBits=0,newBits=0;memcpy(&oldBits,&expected.window,4);memcpy(&newBits,&value,4);
        if(WRange(o.list+44,4)&&InterlockedCompareExchange(reinterpret_cast<volatile LONG*>(o.list+44),newBits,oldBits)==oldBits)++changed;
    }else if(timer&&o.free>=0){Timer wanted=expected.timer[o.free];
        if(o.mode==2)wanted.time=fmaxf(1,float(timer)*lease.repeatPercent*.01f);else wanted.id=0;
        if(SameTimer(wanted,expected.timer[o.free]))return;
        const uintptr_t address=o.list+48+8*o.free;if(address&7||!WRange(address,8))return;
        LONG64 oldBits=0,newBits=0;memcpy(&oldBits,&expected.timer[o.free],8);memcpy(&newBits,&wanted,8);
        if(InterlockedCompareExchange64(reinterpret_cast<volatile LONG64*>(address),newBits,oldBits)==oldBits)++changed;
    }
}
uintptr_t __fastcall Callback(uintptr_t list,uintptr_t attack,BYTE* accepted){
    const LONG64 serial=InterlockedIncrement64(&invocation);Observation o{};
    const bool relevant=Thread()&&lease.state==Active&&list==lease.actor+3224;
    __try{if(relevant&&!depth)o=Before(list,attack,accepted);}__except(EXCEPTION_EXECUTE_HANDLER){if(Thread())End(Fault);}
    OriginalFn original=reinterpret_cast<OriginalFn>(router.OriginalAddress());
#ifdef KH2_CONTACT_WINDOW_TESTS
    original=testOriginal;++testCalls;
#endif
    uintptr_t result=0;++depth;
    __try{result=original(list,attack,accepted);}
    __finally{--depth;if(AbnormalTermination()&&Thread())End(Fault);}
    __try{const unsigned count=changed;if(!depth&&serial==InterlockedCompareExchange64(&invocation,0,0))After(o,result,accepted);
        if(relevant&&changed==count)++skipped;}
    __except(EXCEPTION_EXECUTE_HANDLER){if(Thread())End(Fault);}
    return result;
}
bool Install(){
#ifdef KH2_CONTACT_WINDOW_TESTS
    if(testInstall){testHook=true;At<BYTE>(contact_window_router::CallRva)=0xcc;}return testInstall;
#else
    return router.Prepare(g_base,reinterpret_cast<uintptr_t>(Callback))&&router.Install();
#endif
}
bool Start(const TrainerContext& c,unsigned mode,unsigned receiver,float value,unsigned seconds,uint64_t owner){
    if(!Thread()||depth||mode<1||mode>3||receiver>1||seconds<1||seconds>30||!command_challenge::Identity(c))return false;
    if(lease.state==Active&&!Bound(c))End(ContextChanged);Cleanup();
    if(lease.state!=Empty){if(lease.owner!=owner||lease.state!=Active)return false;
        const float parameter=lease.mode==1?lease.groupFactor:lease.mode==2?float(lease.repeatPercent):0;
        if(lease.mode==mode&&lease.receiver==receiver&&parameter==value&&lease.duration==seconds*1000)return true;
        if(owner)return false;End(Stopped);Cleanup();if(lease.state!=Empty)return false;}
    if(owner&&owner==retiredOwner)return false;
    uintptr_t actor=0,status=0,object=0;mechanics_attack_table::Span table;
    if(!Select(c,receiver,actor,status,object)||(mode==1&&!(Field<unsigned>(actor,1736)&4))||
       !ListMember(actor+3224)||!CodeReady()||!mechanics_attack_table::ReadSpan(table)||HookPending())return false;
    const uint64_t generation=Observe(actor,c),playerGeneration=Observe(c.player,c);
    if(!generation||!playerGeneration||!Pin(generation))return false;
    if(playerGeneration!=generation&&!Pin(playerGeneration)){Unpin(generation);return false;}
    lease={};lease.state=CleanupPending;lease.mode=mode;lease.receiver=receiver;lease.owner=owner;lease.bridge=command_challenge::bridge;
    lease.actor=actor;lease.status=status;lease.object=object;lease.objectId=Field<unsigned>(object);lease.statusGeneration=Field<int>(status,612);
    lease.generation=generation;lease.playerGeneration=playerGeneration;lease.started=Now();lease.duration=seconds*1000;
    lease.scene=script_expansion::Capture(c);lease.pinned=true;
    if(mode==1)lease.groupFactor=value;if(mode==2)lease.repeatPercent=unsigned(value);
    if(!Install()){Unpin(generation);if(playerGeneration!=generation)Unpin(playerGeneration);lease.pinned=false;endReason=Fault;Cleanup();return false;}
    lease.state=Active;changed=skipped=0;endReason=0;lastPoll=lastReady=0;readyMask=0;return true;
}
void Tick(const TrainerContext& c){if(!Thread())return;
    if(lease.state==Active){if(!Fresh())End(HostLost);else if(DWORD(Now()-lease.started)>=lease.duration)End(Deadline);
        else if(!Bound(c))End(ContextChanged);else if(!HookValid())End(ForeignHook);
        else if(DWORD(Now()-lastPoll)>=100){lastPoll=Now();if(!CodeReady())End(Fault);}}
    Cleanup();
}
bool Token(const double* a,unsigned at,uint64_t& owner,uint64_t& instance){for(unsigned i=at;i<at+4;++i)if(!IsInteger(a[i],0,4294967295.))return false;
    owner=uint32_t(a[at])|(uint64_t(uint32_t(a[at+1]))<<32);instance=uint32_t(a[at+2])|(uint64_t(uint32_t(a[at+3]))<<32);return true;}
bool Handle(const TrainerContext& c,unsigned slot,const double args[8],TrainerResult& result){if(slot<820||slot>849)return false;
    result={1,L"This contact-window observation is read-only."};if(slot>823)return true;
    result={2,L"Invalid contact-window settings."};if(!args)return true;uint64_t owner=0,instance=0;
    if(!Token(args,slot==823?0:4,owner,instance))return true;
    if(!Thread()||!command_challenge::Identity(c)||(owner?instance!=command_challenge::bridge:instance!=0)){result={3,L"Contact windows belong to another trainer session."};return true;}
    if(slot==823){for(unsigned i=4;i<8;++i)if(args[i]!=0)return true;
        if(lease.state!=Empty&&lease.owner==owner){End(Stopped);Cleanup();}result={0,L"Matching contact-window cleanup requested. Native timing already accepted keeps its normal lifetime."};return true;}
    if(!IsInteger(args[1],0,1)||args[2]!=0||!IsInteger(args[3],1,30)||
       (slot==820&&!combat::FiniteRange(args[0],0,4))||(slot==821&&!IsInteger(args[0],25,100))||(slot==822&&args[0]!=0))return true;
    const bool okay=Start(c,slot-819,unsigned(args[1]),float(args[0]),unsigned(args[3]),owner);
    result={okay?0:3,okay?L"Contact-window modifier armed for eligible native hit contacts on the selected receiver.":
        L"Contact-window modifier unavailable: use a supported living receiver, original hit data and an unowned callback. Cleanup remains owned until confirmed."};return true;
}
void Snapshot(const TrainerContext& c){const bool identity=command_challenge::Identity(c);
    // Cheap upper-bound hint only. Recompute from the current scene/lock every
    // snapshot; never retain an old target for 500ms. No list/table/code scan.
    readyMask=0;
    if(lease.state==Empty&&identity&&Fresh()&&c.base==g_base&&c.sceneReady&&combat::PlayerReady(c)&&
       !At<uintptr_t>(0x2A11478)&&!HookPending()&&GenerationReady()&&At<BYTE>(contact_window_router::CallRva)==0xe8){
        if(Shape(c.player,c.status)){readyMask=6;if(Field<unsigned>(c.player,1736)&4)readyMask|=1;}
        if(Field<uintptr_t>(c.player,3528)==g_base+combat::LockRva&&At<uintptr_t>(combat::LockRva+56)==c.player&&
           At<int>(combat::LockRva)==2&&!At<unsigned>(combat::LockRva+12)){
            const uintptr_t actor=DecodePacked(At<unsigned>(combat::LockRva+4));uintptr_t status=0,object=0;
            if(actor&&actor!=c.player&&mechanics_combat::NativeActor(actor,status,object)&&Shape(actor,status)){
                readyMask|=48;if(Field<unsigned>(actor,1736)&4)readyMask|=8;}}}
    const bool live=lease.state!=Empty;SnapshotValue(824,lease.state);SnapshotValue(825,live?lease.mode:0);SnapshotValue(826,live?lease.receiver:0);
    const DWORD elapsed=DWORD(Now()-lease.started);SnapshotValue(827,lease.state==Active&&elapsed<lease.duration?(lease.duration-elapsed+999)/1000:0);
    SnapshotValue(828,uint32_t(lease.owner));SnapshotValue(829,uint32_t(lease.owner>>32));const uint64_t bridge=identity?command_challenge::bridge:0;
    SnapshotValue(830,uint32_t(bridge));SnapshotValue(831,uint32_t(bridge>>32));SnapshotValue(832,lease.groupFactor);SnapshotValue(833,lease.repeatPercent);
    SnapshotValue(834,changed);SnapshotValue(835,skipped);SnapshotValue(836,endReason);SnapshotValue(837,live?lease.objectId:0);
    SnapshotValue(838,uint32_t(lease.generation));SnapshotValue(839,uint32_t(lease.generation>>32));SnapshotValue(840,live?0:readyMask);
}
}
bool ContactWindowHandle(const TrainerContext& c,unsigned s,const double a[8],TrainerResult& r){return contact_window::Handle(c,s,a,r);}
void ContactWindowTick(const TrainerContext& c){contact_window::Tick(c);}
void ContactWindowReset(const TrainerContext&){if(contact_window::Thread()){contact_window::End(contact_window::Reset);contact_window::Cleanup();}}
void ContactWindowSnapshot(const TrainerContext& c){contact_window::Snapshot(c);}
void ContactWindowCapabilities(){for(unsigned s=820;s<=840;++s)SupportCapability(s);}
