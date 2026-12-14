#pragma once
#include "TargetStasisRouter.h"
#include "TargetStasisPins.inl"
namespace target_stasis {
using script_expansion::Field;using script_expansion::Range;
constexpr unsigned First=940,Last=953;constexpr DWORD PrepareMilliseconds=3000;
enum State:unsigned{Empty,Preparing,Active,CleanupPending};
enum Reason:unsigned{None,Deadline,ContextChanged,ForeignHook,Stopped,Reset,HostLost,Fault,PrepareTimeout,NativeStop,Retired};
struct Lease{State state=Empty;uint64_t owner=0,bridge=0,generation=0,playerGeneration=0;
    uintptr_t actor=0,status=0,object=0;int statusGeneration=0;unsigned objectId=0,applied=0;
    DWORD prepared=0,started=0,duration=0;script_expansion::Scene scene{};bool pinned=false;} lease;
target_stasis_router::Router router;unsigned endReason=0;uint64_t retiredOwner=0;
DWORD lastPoll=0;thread_local unsigned depth=0;
using OriginalFn=BYTE(__fastcall*)(uintptr_t);
#ifdef KH2_TARGET_STASIS_TESTS
DWORD testNow=100000;bool testControlled=true,testGeneration=true,testInstall=true,testRestore=true,testHook=false;
uint64_t testTargetGeneration=11,testPlayerGeneration=12;unsigned testPins=0,testUnpins=0,testDeepScans=0,testCallbacks=0;
OriginalFn testOriginal=nullptr;uintptr_t testCaller=0;void(*testBeforeOverride)()=nullptr;
#endif
DWORD Now(){
#ifdef KH2_TARGET_STASIS_TESTS
    return testNow;
#else
    return GetTickCount();
#endif
}
bool Thread(){return g_base&&g_gameThread&&g_gameThread==GetCurrentThreadId();}
bool Fresh(){return Thread()&&!InterlockedCompareExchange(&g_disabled,0,0)&&g_shared&&g_shared->hostHeartbeat&&DWORD(Now()-g_shared->hostHeartbeat)<=5000;}
bool Controlled(const TrainerContext& c){if(!Fresh()||c.base!=g_base||!c.sceneReady||!combat::PlayerReady(c)||At<uintptr_t>(0x2A11478))return false;
#ifdef KH2_TARGET_STASIS_TESTS
    return testControlled;
#else
    return gameplay_state::Inspect(c).controllable;
#endif
}
bool HookOwned(){
#ifdef KH2_TARGET_STASIS_TESTS
    return testHook;
#else
    return router.Owned();
#endif
}
bool HookValid(){
#ifdef KH2_TARGET_STASIS_TESTS
    return testHook;
#else
    return router.Verify();
#endif
}
bool HookPending(){
#ifdef KH2_TARGET_STASIS_TESTS
    return testHook;
#else
    return router.Pending();
#endif
}
bool CodeReady(){for(const auto& p:target_stasis_pins::Pins){if(!Range(g_base+p.rva,p.size))return false;
    const uintptr_t w=target_stasis_router::WindowRva;
    if(HookOwned()&&p.rva<=w&&w+16<=p.rva+p.size){const SIZE_T n=w-p.rva;
        if(memcmp(reinterpret_cast<void*>(g_base+p.rva),p.bytes,n)||memcmp(reinterpret_cast<void*>(g_base+w+16),p.bytes+n+16,p.size-n-16))return false;
    }else if(memcmp(reinterpret_cast<void*>(g_base+p.rva),p.bytes,p.size))return false;
}return true;}
bool Manager(uintptr_t manager,uintptr_t wanted){
    if(!Range(manager,72)||Field<uintptr_t>(manager,32))return false;
    uintptr_t node=Field<uintptr_t>(manager,16),previous=0;unsigned count=0,found=0;
    while(node){if(++count>512||!Range(node,152)||Field<uintptr_t>(node,88)!=manager||Field<uintptr_t>(node,128)!=previous)return false;
        if(Field<uintptr_t>(node)==g_base+wanted){if(Field<uintptr_t>(node,112))return false;++found;}
        previous=node;node=Field<uintptr_t>(node,120);}
    return previous==Field<uintptr_t>(manager,24)&&found==1;
}
bool ManagerIdle(uintptr_t manager){return !manager||(Range(manager,72)&&!Field<uintptr_t>(manager,32));}
bool Quiescent(){return Thread()&&!depth&&!At<uintptr_t>(0x2A17248)&&
    ManagerIdle(At<uintptr_t>(0x9BA888))&&ManagerIdle(At<uintptr_t>(0x716868))&&ManagerIdle(At<uintptr_t>(0x2A17180));}
bool Scheduler(){return Quiescent()&&Manager(At<uintptr_t>(0x2A17180),0x3BF5E0)&&Manager(At<uintptr_t>(0x716868),0x3BF550);}
bool Retirement(uintptr_t actor,uintptr_t status){return !Range(actor,2736)||!Range(status,8)||Field<int>(status)<=0||
    (Field<unsigned>(actor,288)&0x10080000)||(Field<unsigned>(actor,2488)&4)||
    Field<float>(actor,2732)==0||(Field<float>(actor,2568)==0&&(Field<unsigned>(actor,2488)&0x10));}
bool Shape(uintptr_t actor,uintptr_t& status,uintptr_t& object){return mechanics_combat::NativeActor(actor,status,object)&&
    (Field<unsigned>(actor,2488)&0x80)&&!Retirement(actor,status)&&
    isfinite(Field<float>(actor,2732))&&isfinite(Field<float>(actor,2568));}
bool Select(const TrainerContext& c,uintptr_t& actor,uintptr_t& status,uintptr_t& object,bool deep){
    actor=status=object=0;if(!Controlled(c)||Field<uintptr_t>(c.player,3528)!=g_base+combat::LockRva||
       At<uintptr_t>(combat::LockRva+56)!=c.player||At<int>(combat::LockRva)!=2||At<unsigned>(combat::LockRva+12))return false;
    actor=DecodePacked(At<unsigned>(combat::LockRva+4));if(!actor||actor==c.player||!Shape(actor,status,object))return false;
    if(!deep)return true;
#ifdef KH2_TARGET_STASIS_TESTS
    ++testDeepScans;
#endif
    return mechanics_combat::Listed(actor);
}
uint64_t Observe(uintptr_t actor,const TrainerContext& c){
#ifdef KH2_TARGET_STASIS_TESTS
    return testGeneration?(actor==c.player?testPlayerGeneration:testTargetGeneration):0;
#else
    return actor==c.player?actor_lifetime::ObserveCurrent(c):script_expansion::ObserveEnemyGeneration(actor);
#endif
}
bool Pin(uint64_t token){
#ifdef KH2_TARGET_STASIS_TESTS
    if(token&&testGeneration){++testPins;return true;}return false;
#else
    return actor_lifetime::Pin(token);
#endif
}
bool ObserverReady(){
#ifdef KH2_TARGET_STASIS_TESTS
    return testGeneration;
#else
    return actor_lifetime::Status()==actor_lifetime::Observing;
#endif
}
void Unpin(uint64_t token){
#ifdef KH2_TARGET_STASIS_TESTS
    if(token)++testUnpins;
#else
    actor_lifetime::Unpin(token);
#endif
}
bool Generations(const TrainerContext& c,bool callback){
#ifdef KH2_TARGET_STASIS_TESTS
    (void)c;(void)callback;return testGeneration&&lease.generation==testTargetGeneration&&lease.playerGeneration==testPlayerGeneration;
#else
    if(!callback)return actor_lifetime::Resolve(lease.generation)==lease.actor&&actor_lifetime::Resolve(lease.playerGeneration)==c.player;
    // The native serial scheduler itself supplies the currently executing Actor.
    // Constructor observation closes address reuse. No Actor-list scan for each
    // ordinary foreign callback, nor for the one selected live scheduler Actor.
    bool okay=false;AcquireSRWLockExclusive(&actor_lifetime::lock);
    __try{if(actor_lifetime::IntegrityLocked()){
        const auto* a=actor_lifetime::FindLocked(lease.generation);const auto* p=actor_lifetime::FindLocked(lease.playerGeneration);
        okay=a&&p&&a->alive&&p->alive&&a->pins&&p->pins&&a->actor==lease.actor&&p->actor==c.player;}}
    __finally{ReleaseSRWLockExclusive(&actor_lifetime::lock);}return okay;
#endif
}
bool Bound(const TrainerContext& c,bool callback){
    if(!Fresh()||!c.sceneReady||c.base!=g_base||!combat::PlayerReady(c)||At<uintptr_t>(0x2A11478)||
       At<BYTE>(0xABAC58)||At<BYTE>(0xABAC59)||At<BYTE>(0xABADE0)||At<uintptr_t>(0x2AE9FA8)||
       lease.bridge!=command_challenge::bridge||!script_expansion::Same(lease.scene,c)||
       (callback&&At<uintptr_t>(0x2A17248)!=lease.actor)||!Generations(c,callback))return false;
    uintptr_t status=0,object=0;return Shape(lease.actor,status,object)&&status==lease.status&&object==lease.object&&Field<int>(status,612)==lease.statusGeneration;
}
void End(unsigned reason){if(lease.state==Preparing||lease.state==Active){lease.state=CleanupPending;endReason=reason;
    if(lease.pinned){Unpin(lease.generation);Unpin(lease.playerGeneration);lease.pinned=false;}}}
void Cleanup(){if(lease.state!=CleanupPending||!Quiescent())return;
#ifdef KH2_TARGET_STASIS_TESTS
    if(testRestore)testHook=false;
#else
    router.Restore(true);
#endif
    if(!HookPending()){if(lease.owner)retiredOwner=lease.owner;lease={};}}
unsigned InvalidReason(){if(!Fresh())return HostLost;
    if(Retirement(lease.actor,lease.status))return Retired;
    if(lease.state==Preparing&&DWORD(Now()-lease.prepared)>=PrepareMilliseconds)return PrepareTimeout;
    if(lease.state==Active&&DWORD(Now()-lease.started)>=lease.duration)return Deadline;
    return ContextChanged;}
bool TimeValid(){return lease.state==Preparing?DWORD(Now()-lease.prepared)<PrepareMilliseconds:
    lease.state==Active&&DWORD(Now()-lease.started)<lease.duration;}
__declspec(noinline) BYTE __fastcall Callback(uintptr_t actor){
    const uintptr_t caller=reinterpret_cast<uintptr_t>(_ReturnAddress());
    OriginalFn original=reinterpret_cast<OriginalFn>(router.OriginalAddress());
#ifdef KH2_TARGET_STASIS_TESTS
    original=testOriginal;++testCallbacks;
#endif
    // This is the normal hot path for all other Actors: direct forwarding only.
    if(!Thread()||actor!=lease.actor||(lease.state!=Preparing&&lease.state!=Active)||depth)return original(actor);
    const uint64_t generation=lease.generation,owner=lease.owner;BYTE result=0;++depth;
    __try{result=original(actor);}__finally{--depth;if(AbnormalTermination())End(Fault);}
    __try{
        uintptr_t actualCaller=caller;
#ifdef KH2_TARGET_STASIS_TESTS
        if(testCaller)actualCaller=testCaller;
        if(testBeforeOverride)testBeforeOverride();
#endif
        if(actualCaller!=g_base+target_stasis_router::ReturnRva||generation!=lease.generation||owner!=lease.owner)return result;
        const TrainerContext c=MakeTrainerContext();
        if(!TimeValid()||!Bound(c,true)){End(InvalidReason());return result;}
        if(!HookValid()){End(ForeignHook);return result;}
        // Do not count a pre-existing native/global stop as our effect. The
        // game's own timer tick has already run before this exact CALL.
        if(result||(At<unsigned>(0x2A11400)&0x20)){if(lease.state==Active)End(NativeStop);return result;}
        if(lease.state==Preparing){lease.state=Active;lease.started=Now();}
        if(lease.applied<UINT_MAX)++lease.applied;return 1;
    }__except(EXCEPTION_EXECUTE_HANDLER){End(Fault);return result;}
}
bool Install(){
#ifdef KH2_TARGET_STASIS_TESTS
    if(testInstall)testHook=true;return testInstall;
#else
    return router.Prepare(g_base,reinterpret_cast<uintptr_t>(Callback),target_stasis_pins::Window)&&router.Install(Scheduler());
#endif
}
bool Start(const TrainerContext& c,unsigned seconds,uint64_t owner){
    if(seconds<1||seconds>30||!Thread()||depth||!command_challenge::Identity(c))return false;
    if(lease.state==Preparing||lease.state==Active){if(!TimeValid()||!Bound(c,false))End(InvalidReason());}
    Cleanup();
    if(lease.state!=Empty){return lease.state!=CleanupPending&&lease.owner==owner&&lease.bridge==command_challenge::bridge&&lease.duration==seconds*1000;}
    if(owner&&owner==retiredOwner)return false;
    uintptr_t actor=0,status=0,object=0;
    if(!Select(c,actor,status,object,true)||!CodeReady()||!Scheduler()||HookPending())return false;
    const uint64_t generation=Observe(actor,c),playerGeneration=Observe(c.player,c);
    if(!generation||!playerGeneration||!Pin(generation))return false;
    if(!Pin(playerGeneration)){Unpin(generation);return false;}
    lease={};lease.state=CleanupPending;lease.owner=owner;lease.bridge=command_challenge::bridge;lease.generation=generation;lease.playerGeneration=playerGeneration;
    lease.actor=actor;lease.status=status;lease.object=object;lease.objectId=Field<unsigned>(object);lease.statusGeneration=Field<int>(status,612);
    lease.prepared=Now();lease.duration=seconds*1000;lease.scene=script_expansion::Capture(c);lease.pinned=true;endReason=0;
    bool installed=false;
    __try{installed=Install();if(!installed)return false;lease.state=Preparing;lastPoll=Now();return true;}
    __finally{if(!installed){lease.state=CleanupPending;if(lease.pinned){Unpin(generation);Unpin(playerGeneration);lease.pinned=false;}
        endReason=Fault;Cleanup();}}
}
void Tick(const TrainerContext& c){if(!Thread())return;
    if(lease.state==Preparing||lease.state==Active){
        if(!TimeValid()||!Fresh()||lease.bridge!=command_challenge::bridge||!script_expansion::Same(lease.scene,c))End(InvalidReason());
        else if(DWORD(Now()-lastPoll)>=100){lastPoll=Now();
            if(!Bound(c,false)||!Controlled(c))End(InvalidReason());else if(!HookValid())End(ForeignHook);else if(!CodeReady())End(Fault);}}
    Cleanup();
}
bool Token(const double* a,unsigned at,uint64_t& owner,uint64_t& bridge){for(unsigned i=at;i<at+4;++i)if(!IsInteger(a[i],0,4294967295.))return false;
    owner=uint32_t(a[at])|(uint64_t(uint32_t(a[at+1]))<<32);bridge=uint32_t(a[at+2])|(uint64_t(uint32_t(a[at+3]))<<32);return true;}
bool Handle(const TrainerContext& c,unsigned slot,const double args[8],TrainerResult& r){if(slot<First||slot>Last)return false;
    r={1,L"This target-stasis observation is read-only."};if(slot>941)return true;
    r={2,L"Choose 1 to 30 seconds and a valid target-stasis ownership token."};if(!args)return true;
    uint64_t owner=0,bridge=0;const unsigned at=slot==940?1:0;if(!Token(args,at,owner,bridge))return true;
    for(unsigned i=at+4;i<8;++i)if(args[i]!=0)return true;
    if(!Thread()||!command_challenge::Identity(c)||(owner?bridge!=command_challenge::bridge:bridge!=0)){
        r={3,L"Target stasis belongs to another trainer session."};return true;}
    if(slot==941){if(lease.state!=Empty&&lease.owner==owner){End(Stopped);Cleanup();}
        r={0,L"Matching target-stasis cleanup requested."};return true;}
    if(!IsInteger(args[0],1,30))return true;
    const bool okay=Start(c,unsigned(args[0]),owner);r={okay?0:3,okay?L"Target stasis armed. Confirmation waits for the selected enemy's own native update.":
        L"Target stasis unavailable: lock a living initialized enemy during controlled play. Native stops and retirement take priority."};return true;
}
void Snapshot(const TrainerContext& c){const bool identity=command_challenge::Identity(c);bool ready=false;
    // Hint only: no whole Actor/task/code scan in an idle snapshot.
    if(lease.state==Empty&&!HookPending()&&identity&&Fresh()&&ObserverReady()&&c.sceneReady&&combat::PlayerReady(c)&&!At<uintptr_t>(0x2A11478)){
        uintptr_t actor=0,status=0,object=0;
        if(Field<uintptr_t>(c.player,3528)==g_base+combat::LockRva&&At<uintptr_t>(combat::LockRva+56)==c.player&&
           At<int>(combat::LockRva)==2&&!At<unsigned>(combat::LockRva+12)){
            actor=DecodePacked(At<unsigned>(combat::LockRva+4));ready=actor&&actor!=c.player&&Shape(actor,status,object);}}
    SnapshotValue(942,lease.state);SnapshotValue(943,ready?1:0);const DWORD elapsed=DWORD(Now()-lease.started);
    SnapshotValue(944,lease.state==Active&&elapsed<lease.duration?(lease.duration-elapsed+999)/1000:0);
    SnapshotValue(945,uint32_t(lease.owner));SnapshotValue(946,uint32_t(lease.owner>>32));
    const uint64_t bridge=identity?command_challenge::bridge:0;SnapshotValue(947,uint32_t(bridge));SnapshotValue(948,uint32_t(bridge>>32));
    SnapshotValue(949,uint32_t(lease.generation));SnapshotValue(950,uint32_t(lease.generation>>32));
    SnapshotValue(951,lease.applied);SnapshotValue(952,endReason);SnapshotValue(953,lease.objectId);
}
}
bool TargetStasisHandle(const TrainerContext& c,unsigned s,const double a[8],TrainerResult& r){return target_stasis::Handle(c,s,a,r);}
void TargetStasisTick(const TrainerContext& c){target_stasis::Tick(c);}
void TargetStasisSnapshot(const TrainerContext& c){target_stasis::Snapshot(c);}
void TargetStasisReset(const TrainerContext&){if(target_stasis::Thread()){target_stasis::End(target_stasis::Reset);target_stasis::Cleanup();}}
void TargetStasisCapabilities(){for(unsigned s=target_stasis::First;s<=target_stasis::Last;++s)SupportCapability(s);}
