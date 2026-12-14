// Temporary, owned ordinary-enemy reinforcements. Include after ScriptExpansion.
// A retained lease is not permission to dereference an Actor: every mutation
// needs the current complete live list, birth generation and scene identity.
#pragma once
namespace reinforcement {
using script_expansion::Field;
using script_expansion::Range;
using script_expansion::WRange;
using Vector=script_expansion::Vector;
struct Proposal {
    combat::Target source{};uintptr_t object=0,param=0,script=0;
    unsigned objectId=0;Vector position{};float yaw=0;uintptr_t mset=0;
};
#ifndef KH2_REINFORCEMENT_LIFECYCLE_TESTS
#include "ReinforcementAdmission.inl"
#else
// Lifecycle fixtures exercise native admission separately from resource/heap
// fixtures; these fallbacks are unreachable when fixture callbacks are set.
bool Candidate(const TrainerContext&,Proposal&,bool){return false;}
bool Initialized(uintptr_t,const Proposal&){return false;}
bool RetirementReady(uintptr_t,uintptr_t,uintptr_t){return false;}
bool ExpandedDefaults(uintptr_t){return false;}
bool ExpandedAppearance(uintptr_t,const Proposal&){return false;}
#endif
bool Expanded(unsigned id){return id==302||id==1;}
constexpr unsigned StartSlot=680,StopSlot=681,LastSlot=715;
enum State : unsigned { Empty=0,Initializing=1,Active=2,Retiring=3 };
struct Context {uintptr_t base=0,heap=0,scheduler=0;BYTE room[10]{};};
struct Lease {
    State state=Empty;uint64_t owner=0,generation=0;uintptr_t actor=0;
    Context context{};Proposal proposal{};DWORD started=0,duration=0;
    uint32_t serial=0;bool bound=false;script_expansion::Outcome endReason=script_expansion::Changed;
    bool awaitingAppearance=false;
};
Lease leases[3]{};
script_expansion::Receipt receipt{};
DWORD lastPoll=0;
using FactoryFn=uintptr_t(__fastcall*)(unsigned,const Vector*,float);
using ActorFn=intptr_t(__fastcall*)(uintptr_t,uintptr_t);
#ifdef KH2_REINFORCEMENT_TESTS
FactoryFn testFactory=nullptr;ActorFn testInit=nullptr,testRetire=nullptr;
bool (*testCandidate)(const TrainerContext&,Proposal&,bool)=nullptr;
bool (*testInitialized)(uintptr_t,const Proposal&)=nullptr;
bool (*testRetirementReady)(uintptr_t,uintptr_t,uintptr_t)=nullptr;
bool (*testDefaults)(uintptr_t)=nullptr;
bool (*testAppearance)(uintptr_t,const Proposal&)=nullptr;
bool testCode=true,testTables=true,testMutex=true,testObserver=true;
unsigned testScans=0,testLocks=0,testUnlocks=0;
struct TestWatch {uint64_t generation=0;uintptr_t actor=0;bool alive=false;};
TestWatch testWatches[16]{};uint64_t testNextGeneration=0;
#endif
bool Thread(){return script_expansion::OnThread();}
DWORD Now(){return script_expansion::Now();}
bool Identity(const TrainerContext& c){return command_challenge::Identity(c);}
Context Capture(){Context x{g_base,At<uintptr_t>(0x9BA920),At<uintptr_t>(0x716868),{}};
    memcpy(x.room,reinterpret_cast<void*>(g_base+0x717008),10);return x;}
bool Same(const Context& a){return a.base==g_base&&a.heap==At<uintptr_t>(0x9BA920)&&
    a.scheduler==At<uintptr_t>(0x716868)&&!memcmp(a.room,reinterpret_cast<void*>(g_base+0x717008),10);}
struct List {
    uintptr_t actors[2048]{};unsigned count=0;bool complete=false;
    bool Contains(uintptr_t actor)const{for(unsigned i=0;i<count;++i)if(actors[i]==actor)return true;return false;}
};
// A repeated node in a singly-linked list cannot terminate. A strict node cap
// rejects every cycle in linear time, without the old quadratic duplicate scan.
List ReadList(){List list{};
#ifdef KH2_REINFORCEMENT_TESTS
    ++testScans;
#endif
    if(!Range(g_base+0x2A171C8,8))return list;
    uintptr_t node=At<uintptr_t>(0x2A171C8);
    while(node){if(list.count==_countof(list.actors)||!Range(node,2708))return list;
        list.actors[list.count++]=node;
        const uint32_t packed=Field<uint32_t>(node,2704);node=DecodePacked(packed);
        if(packed&&!node)return list;}
    list.complete=true;return list;}
unsigned Count(){unsigned n=0;for(const auto& l:leases)if(l.state)++n;return n;}
bool Codes(bool retirement=false){
#ifdef KH2_REINFORCEMENT_TESTS
    (void)retirement;return testCode;
#else
    return CodeReady(retirement);
#endif
}
bool Tables(){
#ifdef KH2_REINFORCEMENT_TESTS
    return testTables;
#else
    return TablesReady();
#endif
}
bool Admit(const TrainerContext& c,Proposal& p,bool thorough){
#ifdef KH2_REINFORCEMENT_TESTS
    if(testCandidate)return testCandidate(c,p,thorough);
#endif
    return Candidate(c,p,thorough);
}
bool IsInitialized(uintptr_t actor,const Proposal& p){
#ifdef KH2_REINFORCEMENT_TESTS
    if(testInitialized)return testInitialized(actor,p);
#endif
    return Initialized(actor,p);
}
bool HasFactoryDefaults(uintptr_t actor){
#ifdef KH2_REINFORCEMENT_TESTS
    if(testDefaults)return testDefaults(actor);
#endif
    return ExpandedDefaults(actor);
}
bool HasAppearance(uintptr_t actor,const Proposal& p){
#ifdef KH2_REINFORCEMENT_TESTS
    if(testAppearance)return testAppearance(actor,p);
#endif
    return ExpandedAppearance(actor,p);
}
bool HasLiveBinding(uintptr_t actor,const Proposal& p){
#ifdef KH2_REINFORCEMENT_TESTS
    if(testInitialized)return testInitialized(actor,p);
#endif
#ifndef KH2_REINFORCEMENT_LIFECYCLE_TESTS
    return AliveBinding(actor,p);
#else
    return false;
#endif
}
bool CanRetire(const Lease& l){
#ifdef KH2_REINFORCEMENT_TESTS
    if(testRetirementReady)return testRetirementReady(l.actor,l.proposal.object,l.proposal.param);
#endif
    return RetirementReady(l.actor,l.proposal.object,l.proposal.param);
}
HANDLE Lock(){
#ifdef KH2_REINFORCEMENT_TESTS
    ++testLocks;return testMutex?reinterpret_cast<HANDLE>(1):nullptr;
#else
    return MutexLock();
#endif
}
void Unlock(HANDLE mutex){
#ifdef KH2_REINFORCEMENT_TESTS
    (void)mutex;++testUnlocks;
#else
    MutexUnlock(mutex);
#endif
}
// Reserve metadata before allocating. The common constructor observer remains
// the generation boundary; a watch token never pins native Actor memory.
uint64_t ReserveGeneration(){
#ifdef KH2_REINFORCEMENT_TESTS
    if(!testObserver)return 0;
    for(auto& w:testWatches)if(!w.generation){w={++testNextGeneration,0,false};return w.generation;}return 0;
#else
    uint64_t result=0;AcquireSRWLockExclusive(&actor_lifetime::lock);
    __try{if(!actor_lifetime::IntegrityLocked()||actor_lifetime::nextSerial==UINT64_MAX)__leave;
        actor_lifetime::Watch* free=nullptr;
        for(auto& w:actor_lifetime::watches)if(!w.generation){free=&w;break;}
        if(!free)for(auto& w:actor_lifetime::watches)if(!w.pins){free=&w;break;}
        if(!free)__leave;result=++actor_lifetime::nextSerial;*free={0,result,1,false};
    }__finally{ReleaseSRWLockExclusive(&actor_lifetime::lock);}return result;
#endif
}
bool BindGeneration(uint64_t generation,uintptr_t actor){
#ifdef KH2_REINFORCEMENT_TESTS
    if(!testObserver)return false;for(auto& w:testWatches)if(w.generation==generation){w.actor=actor;w.alive=true;return true;}return false;
#else
    bool okay=false;AcquireSRWLockExclusive(&actor_lifetime::lock);
    __try{if(!actor_lifetime::IntegrityLocked())__leave;
        auto* w=actor_lifetime::FindLocked(generation);
        if(w&&w->pins==1&&!w->alive&&!w->actor){w->actor=actor;w->alive=true;okay=true;}
    }__finally{ReleaseSRWLockExclusive(&actor_lifetime::lock);}return okay;
#endif
}
// 0 means observation unavailable; -1 means a positively observed new birth or
// death. Only -1 authorizes forgetting without reading the old address.
int Generation(const Lease& l){
#ifdef KH2_REINFORCEMENT_TESTS
    if(!testObserver)return 0;for(const auto& w:testWatches)if(w.generation==l.generation)
        return w.alive&&w.actor==l.actor?1:-1;return 0;
#else
    int result=0;AcquireSRWLockExclusive(&actor_lifetime::lock);
    __try{if(!actor_lifetime::IntegrityLocked())__leave;
        const auto* w=actor_lifetime::FindLocked(l.generation);
        if(w&&w->pins)result=w->alive&&w->actor==l.actor?1:-1;
    }__finally{ReleaseSRWLockExclusive(&actor_lifetime::lock);}return result;
#endif
}
void ReleaseGeneration(uint64_t generation){
#ifdef KH2_REINFORCEMENT_TESTS
    for(auto& w:testWatches)if(w.generation==generation)w={};
#else
    actor_lifetime::Unpin(generation);
#endif
}
void Outcome(const Lease& l,script_expansion::Outcome outcome){if(l.serial==receipt.serial)receipt.outcome=outcome;}
void Forget(Lease& l,script_expansion::Outcome outcome){Outcome(l,outcome);ReleaseGeneration(l.generation);l={};}
void BeginRetirement(Lease& l,script_expansion::Outcome reason=script_expansion::Changed){
    if(l.state!=Retiring)l.endReason=reason;l.state=Retiring;
}
bool Shape(uintptr_t actor,const Proposal& p){return WRange(actor,3408)&&
    DecodePacked(Field<uint32_t>(actor))==g_base+script_expansion::EnemyDescriptor&&
    DecodePacked(Field<uint32_t>(actor,4))==actor&&DecodePacked(Field<uint32_t>(actor,8))==p.object;}
bool RequestRetirement(Lease& l){
    if(!l.actor||!l.bound||!Shape(l.actor,l.proposal))return false;
    const unsigned flags=Field<unsigned>(l.actor,288);
    if(flags&0x10080000u)return true; // A native retirement is already in progress.
    // The death path's slot56 has additional reward side effects. Let the
    // normal engine own that path instead of invoking it a second time.
    if(Field<unsigned>(l.actor,2488)&4u)return false;
    if(!Codes(true)||!Tables()||!CanRetire(l))return false;
    ActorFn retire=reinterpret_cast<ActorFn>(g_base+0x419B40);
#ifdef KH2_REINFORCEMENT_TESTS
    retire=testRetire;
#endif
    if(!retire)return false;
    retire(g_base+script_expansion::EnemyDescriptor,l.actor);
    return Range(l.actor+288,4)&&(Field<unsigned>(l.actor,288)&0x10080000u)!=0;
}
void Poll(const TrainerContext& c,bool force=false){
    if(!Thread()||!Count())return;
    if(!force&&DWORD(Now()-lastPoll)<100)return;lastPoll=Now();
    bool needList=false;
    for(auto& l:leases)if(l.state){
        if(!Same(l.context)){Forget(l,script_expansion::SceneEnded);continue;}
        if(l.bound&&Generation(l)<0){Forget(l,script_expansion::Changed);continue;}
        if(!script_expansion::HostFresh()||(l.state==Initializing&&!l.awaitingAppearance))BeginRetirement(l);
        else if(l.state==Initializing&&DWORD(Now()-l.started)>=3000)BeginRetirement(l,script_expansion::TimedOut);
        else if(l.state==Active&&DWORD(Now()-l.started)>=l.duration)BeginRetirement(l,script_expansion::TimedOut);
        needList=true;
    }
    if(!needList||c.base!=g_base||!c.sceneReady)return;
    HANDLE mutex=Lock();if(!mutex)return;
    __try{
    const List list=ReadList();if(!list.complete)__leave;
    for(auto& l:leases)if(l.state){
        // Unknown factory return/failed binding is retained as uncertain until
        // a scene boundary. It must never acknowledge removal of an unknown Actor.
        if(!l.actor||!l.bound)continue;
        const int generation=Generation(l);
        if(generation<0){Forget(l,script_expansion::Changed);continue;}
        if(!generation)continue;
        if(!list.Contains(l.actor)){Forget(l,l.endReason);continue;}
        if(!Shape(l.actor,l.proposal)){BeginRetirement(l);continue;}
        if(Field<unsigned>(l.actor,288)&0x10080000u)BeginRetirement(l);
        if(l.state==Initializing&&l.awaitingAppearance){
            if(!HasLiveBinding(l.actor,l.proposal))BeginRetirement(l);
            else if(HasAppearance(l.actor,l.proposal)){
                l.awaitingAppearance=false;l.state=Active;l.started=Now();Outcome(l,script_expansion::Completed);
            }
        }
        if(l.state==Active&&!HasLiveBinding(l.actor,l.proposal))BeginRetirement(l);
        if(l.state==Retiring){
            RequestRetirement(l);
            // The request bit is not a removal receipt. Keep state3 until a
            // later complete list or generation boundary proves absence.
        }
    }
    }__finally{Unlock(mutex);}
}
bool Start(const TrainerContext& c,unsigned seconds,uint64_t owner){
    if(seconds<1||seconds>120||!Thread()||!script_expansion::Controlled(c)||!Codes()||!Tables())return false;
    Poll(c,true);Lease* free=nullptr;
    for(auto& l:leases){if(owner&&l.state&&l.owner==owner)return false;if(!l.state&&!free)free=&l;}
    if(!free)return false;
    HANDLE mutex=Lock();if(!mutex)return false;bool success=false;
    __try{
        Proposal p{};if(!Admit(c,p,true)||(p.objectId!=301&&p.objectId!=303&&!Expanded(p.objectId)))__leave;
        const List before=ReadList();if(!before.complete||!before.Contains(c.player)||!before.Contains(p.source.actor))__leave;
        const uint64_t generation=ReserveGeneration();if(!generation)__leave;
        script_expansion::Next(receipt);
        *free={Initializing,owner,generation,0,Capture(),p,0,seconds*1000,receipt.serial,false};
        FactoryFn factory=reinterpret_cast<FactoryFn>(g_base+0x3DF930);
        ActorFn init=reinterpret_cast<ActorFn>(g_base+0x419AE0);
#ifdef KH2_REINFORCEMENT_TESTS
        factory=testFactory;init=testInit;
#endif
        if(!factory||!init){Forget(*free,script_expansion::Rejected);__leave;}
        const uintptr_t actor=factory(p.objectId,&p.position,p.yaw);
        if(!actor){Forget(*free,script_expansion::Rejected);__leave;}
        if(!Same(free->context)){Forget(*free,script_expansion::SceneEnded);__leave;}
        if(before.Contains(actor)){Forget(*free,script_expansion::Rejected);__leave;}
        free->actor=actor;
        const List after=ReadList();
        if(!after.complete||!after.Contains(actor)||!Shape(actor,p)||!BindGeneration(generation,actor)){
            BeginRetirement(*free,script_expansion::Rejected);Outcome(*free,script_expansion::Rejected);__leave;}
        free->bound=true;
        // New model contracts deliberately select the native unbound/default
        // appearance. A borrowed room/encounter record is never copied.
        if(Expanded(p.objectId)&&!HasFactoryDefaults(actor)){
            BeginRetirement(*free,script_expansion::Rejected);Outcome(*free,script_expansion::Rejected);RequestRetirement(*free);__leave;}
        // The actual descriptor init performs Event0/STATUS binding and sets
        // its own init bit. It runs before releasing the checked pool/mutex.
        if(!(Field<unsigned>(actor,2488)&0x80u))init(g_base+script_expansion::EnemyDescriptor,actor);
        if(!Same(free->context)){Forget(*free,script_expansion::SceneEnded);__leave;}
        const int afterInit=Generation(*free);
        if(afterInit<0){Forget(*free,script_expansion::Changed);__leave;}
        if(!afterInit||!Shape(actor,p)){
            BeginRetirement(*free,script_expansion::Changed);Outcome(*free,script_expansion::Changed);__leave;}
        if(!IsInitialized(actor,p)){BeginRetirement(*free,script_expansion::Rejected);Outcome(*free,script_expansion::Rejected);RequestRetirement(*free);__leave;}
        free->started=Now();
        if(Expanded(p.objectId))free->awaitingAppearance=true;
        else{free->state=Active;Outcome(*free,script_expansion::Completed);}
        success=true;
    }__finally{Unlock(mutex);}
    return success;
}
bool Stop(const TrainerContext& c,uint64_t owner){
    for(auto& l:leases)if(l.state&&l.owner==owner)BeginRetirement(l);
    Poll(c,true);for(const auto& l:leases)if(l.state&&l.owner==owner)return false;return true;
}
bool Ready(const TrainerContext& c){Proposal p{};return Count()<3&&Thread()&&Admit(c,p,false);}
bool Token(double lo,double hi,uint64_t& token){if(!IsInteger(lo,0,4294967295.0)||!IsInteger(hi,0,4294967295.0))return false;
    token=uint32_t(lo)|(uint64_t(uint32_t(hi))<<32);return true;}
bool Handle(const TrainerContext& c,unsigned slot,const double args[8],TrainerResult& result){
    if(slot<StartSlot||slot>LastSlot)return false;
    result={1,L"This reinforcement observation is read-only."};if(slot>StopSlot)return true;
    result={2,L"Invalid reinforcement arguments."};if(!args)return true;
    const unsigned prefix=slot==StartSlot?1:0;uint64_t owner=0,instance=0;
    for(unsigned i=prefix+4;i<8;++i)if(args[i]!=0)return true;
    if(!Token(args[prefix],args[prefix+1],owner)||!Token(args[prefix+2],args[prefix+3],instance))return true;
    if(!Thread()||!Identity(c)){result={3,L"Reinforcements need the game update thread and an identified bridge."};return true;}
    if((owner||instance)&&(!owner||instance!=command_challenge::bridge)){
        result={3,L"This reinforcement request belongs to another bridge instance."};return true;}
    if(slot==StopSlot){const bool stopped=Stop(c,owner);result={stopped?0:3,stopped?
        L"The matching reinforcement has left the active scene.":L"The matching reinforcement is waiting for normal native retirement."};return true;}
    if(!IsInteger(args[0],1,120))return true;
    const bool started=Start(c,static_cast<unsigned>(args[0]),owner);
    result={started?0:3,started?L"Temporary reinforcement accepted. Its initialization is confirmed separately; the game owns normal combat and retirement.":
        L"Lock a supported ordinary enemy during gameplay, with its original resources already loaded and capacity available."};return true;
}
void Reset(const TrainerContext& c){if(!Thread())return;for(auto& l:leases)if(l.state)BeginRetirement(l);Poll(c,true);}
void Snapshot(const TrainerContext& c){
    unsigned count=0,initializing=0,retiring=0,manual=0;
    for(unsigned i=0;i<3;++i){const auto& l=leases[i];const unsigned slot=690+8*i;
        if(l.state){++count;initializing+=l.state==Initializing;retiring+=l.state==Retiring;manual+=l.owner==0;}
        const DWORD elapsed=l.state==Active?DWORD(Now()-l.started):0;
        const double remaining=l.state==Active&&elapsed<l.duration?double(l.duration-elapsed)/1000:0;
        SnapshotValue(slot,l.state);SnapshotValue(slot+1,uint32_t(l.owner));SnapshotValue(slot+2,uint32_t(l.owner>>32));
        SnapshotValue(slot+3,remaining);SnapshotValue(slot+4,l.proposal.objectId);
        SnapshotValue(slot+5,uint32_t(l.generation));SnapshotValue(slot+6,uint32_t(l.generation>>32));SnapshotValue(slot+7,0);
    }
    SnapshotValue(682,count);SnapshotValue(683,Ready(c)?1:0);SnapshotValue(684,receipt.serial);SnapshotValue(685,receipt.outcome);
    SnapshotValue(687,initializing);SnapshotValue(688,retiring);SnapshotValue(689,manual);
    const uint64_t bridge=Identity(c)?command_challenge::bridge:0;
    SnapshotValue(714,uint32_t(bridge));SnapshotValue(715,uint32_t(bridge>>32));
}
} // namespace reinforcement
bool ReinforcementHandle(const TrainerContext& c,unsigned slot,const double args[8],TrainerResult& r){return reinforcement::Handle(c,slot,args,r);}
void ReinforcementTick(const TrainerContext& c){reinforcement::Poll(c);}
void ReinforcementReset(const TrainerContext& c){reinforcement::Reset(c);}
void ReinforcementSnapshot(const TrainerContext& c){reinforcement::Snapshot(c);}
void ReinforcementCapabilities(){for(unsigned s=680;s<=715;++s)if(s!=686)SupportCapability(s);}
