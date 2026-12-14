// Natural Gummi input requests. Input bits are borrowed only inside the native
// consumer; no stored input pointer, synthetic simulation update or phase reset.
#pragma once
#include "GummiInputRouter.h"
namespace gummi_input {
constexpr uintptr_t InputRva=0xBF31A0;
enum End:unsigned {None,Deadline,ContextChanged,InputChanged,Stopped,Fault,PrepareTimeout,NativeEnd,HookLost};
enum Outcome:unsigned {Never,Accepted,Completed,Changed,SceneEnded,TimedOut,Rejected};
#include "GummiInputPins.inl"
using InputFn=uintptr_t(__fastcall*)(uintptr_t);
using FollowFn=void(__fastcall*)(uintptr_t);
using FactoryFn=uintptr_t(__fastcall*)();
gummi_input_router::Router inputRouter;
gummi_input_router::FollowRouter followRouter;
gummi_input_router::FactoryRouter factoryRouter;
struct Lease {unsigned state=0;double duration=0;DWORD requested=0,expires=0;uint64_t owner=0,bridge=0,epoch=0;
    gummi::Context context{};unsigned option=0,held=0;}lease;
struct Roll {unsigned serial=0,outcome=0,nonce=0;bool pending=false;DWORD requested=0;uint64_t bridge=0,epoch=0;
    gummi::Context context{};unsigned option=0;float before=0,after=0;}roll;
unsigned endReason=0,nullEffects=0;volatile LONG inFlight=0;volatile LONG64 factoryEpoch=1;
DWORD cleanupAt=0;bool cleanupScheduled=false;
thread_local unsigned depth=0;thread_local bool ownRollScope=false;
#ifdef KH2_GUMMI_INPUT_TESTS
InputFn testInput=nullptr;FollowFn testFollow=nullptr;FactoryFn testFactory=nullptr;
DWORD testMemoryType=MEM_IMAGE;bool testForeignAllocation=false,testCpu=true;
void(*testBeforeBorrow)()=nullptr;void(*testBeforeRestore)()=nullptr;
unsigned testReads=0,testPinChecks=0,testBorrowCalls=0,testRestoreCalls=0;
#endif
template<class T>T& Field(uintptr_t p,SIZE_T n=0){return *reinterpret_cast<T*>(p+n);}
bool Range(uintptr_t p,SIZE_T n){return p&&n<=UINTPTR_MAX-p&&Readable(reinterpret_cast<void*>(p),n);}
bool Thread(){return g_gameThread&&GetCurrentThreadId()==g_gameThread;}
bool Identity(const TrainerContext& c){return c.base==g_base&&gummi::HostAndThreadReady()&&command_challenge::Identity(c);}
uint64_t Epoch(){return uint64_t(InterlockedCompareExchange64(&factoryEpoch,0,0));}
bool Cpu(){
#ifdef KH2_GUMMI_INPUT_TESTS
    if(!testCpu)return false;
#endif
    return IsProcessorFeaturePresent(PF_COMPARE_EXCHANGE128)!=FALSE;
}
bool InputMemory(){const uintptr_t p=g_base+InputRva;MEMORY_BASIC_INFORMATION m{};
    if(!g_base||(p&15)||VirtualQuery(reinterpret_cast<void*>(p),&m,sizeof(m))!=sizeof(m))return false;
#ifdef KH2_GUMMI_INPUT_TESTS
    m.Type=testMemoryType;if(testForeignAllocation)m.AllocationBase=reinterpret_cast<void*>(g_base+4096);
#endif
    return m.State==MEM_COMMIT&&m.Type==MEM_IMAGE&&m.AllocationBase==reinterpret_cast<void*>(g_base)&&
        Range(p,104)&&Writable(reinterpret_cast<void*>(p),16);
}
bool PatchedByte(uintptr_t rva){
    return rva==0x1FD26C?inputRouter.Verify():rva==0x1FEB30?followRouter.Verify():rva==0x1E1CA3?factoryRouter.Verify():false;
}
bool CodeReady(){
#ifdef KH2_GUMMI_INPUT_TESTS
    ++testPinChecks;
#endif
    if(!g_base)return false;for(const auto& p:pins){if(!Range(g_base+p.rva,p.size))return false;
        const BYTE* live=reinterpret_cast<BYTE*>(g_base+p.rva);
        for(SIZE_T i=0;i<p.size;++i)if(live[i]!=p.bytes[i]&&!(p.bytes[i]==0xe8&&live[i]==0xcc&&PatchedByte(p.rva+i)))return false;
    }return true;
}
struct View {gummi::Context context{};gummi_mechanics::Drain drain{};bool drainValid=false;uintptr_t input=0,row=0;
    unsigned option=0,flags=0;uint64_t current=0,rising=0;float timer=0,period=0;};
bool Read(const TrainerContext& host,View& v){
#ifdef KH2_GUMMI_INPUT_TESTS
    ++testReads;
#endif
    v={};if(!Identity(host)||!gummi::BuildContext(v.context)||!gummi::ActionReady(v.context)||!InputMemory())return false;
    const uintptr_t p=v.context.player;v.input=Field<uintptr_t>(p,1384);
    if(v.input!=g_base+InputRva||(Field<unsigned>(v.input,80)&3))return false;
    v.option=At<unsigned>(0x9BA860)&1;v.flags=Field<unsigned>(p,5132);
    v.current=Field<uint64_t>(v.input);v.rising=Field<uint64_t>(v.input,8);v.timer=Field<float>(p,1512);
    runtime_rules::ship_rules::RepairView params{};
    if(!runtime_rules::ship_rules::ReadRepair(host,params,&v.context))return false;
    v.row=params.row;v.period=Field<float>(v.row,64);
    const float protection=Field<float>(v.row,68),angle=Field<float>(v.row,72);
    if(!isfinite(v.timer)||v.timer< -36000||v.timer>36000||!isfinite(v.period)||v.period<=0||v.period>36000||
       !isfinite(protection)||protection<=0||protection>36000||!isfinite(angle)||fabsf(angle)>3600||
       !isfinite(Field<float>(p,1108))||fabsf(Field<float>(p,1108))>1000000)return false;
    v.drainValid=gummi_mechanics::ReadDrain(v.context,v.drain);return true;
}
bool Held(const View& v){return bool(v.current&0x100)!=bool(v.option);}
bool RollReady(const View& v){return !(v.flags&0x80)&&v.timer<=0&&!(v.rising&0x400);}
bool DrainReady(const View& v){return v.drainValid&&v.drain.phase==1&&!Held(v);}
bool Same(const View& v,const gummi::Context& c,unsigned option,uint64_t epoch){
    return gummi::SameLifetime(v.context,c)&&v.option==option&&Epoch()==epoch;
}
bool Running(){return lease.state==1||lease.state==2;}
void EndLease(unsigned reason){if(Running()){lease.state=3;lease.expires=0;endReason=reason;cleanupScheduled=false;}}
void EndRoll(unsigned outcome){if(roll.pending){roll.pending=false;roll.outcome=outcome;cleanupScheduled=false;}}
bool PendingHooks(){return inputRouter.Pending()||followRouter.Pending()||factoryRouter.Pending();}
void Cleanup(bool force=false){if(InterlockedCompareExchange(&inFlight,0,0))return;
    const DWORD now=GetTickCount();if(!force&&cleanupScheduled&&DWORD(now-cleanupAt)<1000)return;
    bool needed=false;
    if(!roll.pending&&followRouter.Pending()){followRouter.Restore();needed|=followRouter.Pending();}
    if(!Running()&&!roll.pending){
        if(inputRouter.Pending())inputRouter.Restore();
        // The factory lifetime observer stays until no input callback can make
        // another owned mutation. Already-raised traps retain their route.
        if(!inputRouter.Pending()&&!followRouter.Pending()&&factoryRouter.Pending())factoryRouter.Restore();
        needed|=PendingHooks();
        if(!needed&&lease.state==3)lease={};
    }
    cleanupScheduled=needed;cleanupAt=now;
}
uintptr_t __fastcall InputCallback(uintptr_t);
void __fastcall FollowCallback(uintptr_t);
uintptr_t __fastcall FactoryCallback();
template<class R>bool Ensure(R& r,uintptr_t callback){return r.Verify()||
    (r.Prepare(g_base,callback)&&r.Install());}
bool Install(bool forRoll){
    if(InterlockedCompareExchange(&inFlight,0,0))return false;
    if(!Ensure(factoryRouter,reinterpret_cast<uintptr_t>(FactoryCallback)))return false;
    if(forRoll&&!Ensure(followRouter,reinterpret_cast<uintptr_t>(FollowCallback)))return false;
    return Ensure(inputRouter,reinterpret_cast<uintptr_t>(InputCallback));
}
bool RoutesReady(){
    if(inputRouter.Pending()&&!inputRouter.Verify())return false;
    if(factoryRouter.Pending()&&!factoryRouter.Verify())return false;
    if(followRouter.Pending()&&!followRouter.Verify())return false;
    return !IsDebuggerPresent();
}
struct alignas(16) Masks {LONG64 value[2]{};};
bool Cas(const Masks& expected,const Masks& desired){alignas(16)LONG64 compare[2]={expected.value[0],expected.value[1]};
    return _InterlockedCompareExchange128(reinterpret_cast<volatile LONG64*>(g_base+InputRva),desired.value[1],desired.value[0],compare)!=0;
}
struct Publication {Masks before{},written{};bool borrowed=false,drain=false,roll=false;unsigned serial=0;float period=0;
    gummi::Context context{};uint64_t epoch=0,bridge=0;};
void ObserveLease(const View& v){if(!Running())return;
    if(!Same(v,lease.context,lease.option,lease.epoch)){EndLease(ContextChanged);return;}
    if(!v.drainValid){EndLease(ContextChanged);return;}
    if(v.drain.phase>=5){EndLease(NativeEnd);return;}
    const DWORD now=GetTickCount();
    if(lease.state==1){
        if(v.drain.phase==4&&lease.held){lease.state=2;lease.expires=now+DWORD(lease.duration*1000+.5);}
        else if(DWORD(now-lease.requested)>=5000)EndLease(PrepareTimeout);
    }else if(v.drain.phase!=4)EndLease(NativeEnd);
    else if(static_cast<LONG>(now-lease.expires)>=0)EndLease(Deadline);
}
Publication Before(uintptr_t player){Publication p{};if(!Thread()||(!Running()&&!roll.pending))return p;
    if(Running()&&lease.bridge!=command_challenge::bridge)EndLease(ContextChanged);
    if(roll.pending&&roll.bridge!=command_challenge::bridge)EndRoll(SceneEnded);
    if(!Running()&&!roll.pending)return p;
    View v{};const TrainerContext host=MakeTrainerContext();
    if(!Read(host,v)||v.context.player!=player){EndLease(ContextChanged);EndRoll(SceneEnded);return p;}
    if(!inputRouter.Verify()||!factoryRouter.Verify()){EndLease(HookLost);EndRoll(Changed);return p;}
    ObserveLease(v);
    if(roll.pending&&(!Same(v,roll.context,roll.option,roll.epoch)||!followRouter.Verify()))EndRoll(SceneEnded);
    if(roll.pending&&(DWORD(GetTickCount()-roll.requested)>=2000))EndRoll(TimedOut);
    if(roll.pending&&!RollReady(v))EndRoll(Changed);
    if(Running()&&lease.state==1&&!lease.held&&Held(v))EndLease(InputChanged);
    p.drain=Running();p.roll=roll.pending;if(!p.drain&&!p.roll)return p;
    memcpy(&p.before,reinterpret_cast<void*>(v.input),16);p.written=p.before;
    if(p.drain){if(v.option)p.written.value[0]&=~LONG64(0x100);else p.written.value[0]|=0x100;}
    if(p.roll)p.written.value[1]|=0x400;
    p.serial=roll.serial;p.context=v.context;p.period=v.period;p.epoch=Epoch();p.bridge=command_challenge::bridge;
    if(!memcmp(&p.before,&p.written,16))return p;
#ifdef KH2_GUMMI_INPUT_TESTS
    ++testBorrowCalls;if(testBeforeBorrow)testBeforeBorrow();
#endif
    View fresh{};if(!Read(host,fresh)||!Same(fresh,v.context,v.option,p.epoch)||command_challenge::bridge!=p.bridge){
        EndLease(ContextChanged);EndRoll(SceneEnded);return {};
    }
    if(p.roll&&(!roll.pending||roll.serial!=p.serial||!RollReady(fresh)||fresh.row!=v.row||
       fresh.period!=v.period||fresh.timer!=v.timer)){
        EndRoll(Changed);if(p.drain)EndLease(InputChanged);return {};
    }
    if(p.drain&&(!Running()||!fresh.drainValid||!gummi_mechanics::SameDrain(v.drain,fresh.drain)||
       (!lease.held&&(fresh.drain.phase!=1||Held(fresh))))){
        EndLease(InputChanged);if(p.roll)EndRoll(Changed);return {};
    }
    if(!Cas(p.before,p.written)){EndLease(InputChanged);EndRoll(Changed);return {};}
    p.borrowed=true;return p;
}
bool Restore(const Publication& p){if(!p.borrowed)return true;
#ifdef KH2_GUMMI_INPUT_TESTS
    ++testRestoreCalls;if(testBeforeRestore)testBeforeRestore();
#endif
    // A known factory handoff ends this publication's lifetime even if the new
    // context happens to publish identical masks. Never replay its predecessor.
    if(Epoch()!=p.epoch)return false;
    // Only our exact publication is taken back; a foreign intervening mask is
    // never replaced with an old snapshot, and no input restore is deferred.
    return Cas(p.written,p.before);
}
void After(const Publication& p){if(!Thread()||!p.borrowed)return;
    View v{};if(!Read(MakeTrainerContext(),v)||!gummi::SameLifetime(v.context,p.context)||Epoch()!=p.epoch||command_challenge::bridge!=p.bridge){
        if(p.drain)EndLease(ContextChanged);if(p.roll)EndRoll(SceneEnded);return;}
    if(p.drain&&Running()&&lease.epoch==p.epoch&&lease.held<UINT_MAX)++lease.held;
    if(p.roll&&roll.pending&&roll.serial==p.serial){
        if((v.flags&0x80)&&v.timer==p.period&&Field<float>(v.context.player,1508)==p.period){
            roll.after=v.timer;EndRoll(Completed);
        }else EndRoll(Changed);
    }
}
uintptr_t __fastcall InputCallback(uintptr_t player){InterlockedIncrement(&inFlight);const bool outer=++depth==1;
    const bool previousScope=ownRollScope;Publication p{};bool restored=true;uintptr_t result=0;
    InputFn original=reinterpret_cast<InputFn>(g_base+0x1FE860);
#ifdef KH2_GUMMI_INPUT_TESTS
    if(testInput)original=testInput;
#endif
    __try{
        if(outer){__try{p=Before(player);}__except(EXCEPTION_EXECUTE_HANDLER){EndLease(Fault);EndRoll(Changed);}}
        ownRollScope=outer&&p.borrowed&&p.roll;
        __try{result=original(player);}__finally{
            ownRollScope=false;
            __try{restored=Restore(p);}__except(EXCEPTION_EXECUTE_HANDLER){restored=false;}
            if(!restored||AbnormalTermination()){if(p.drain)EndLease(Fault);if(p.roll)EndRoll(Changed);}
        }
        if(outer&&restored){__try{After(p);}__except(EXCEPTION_EXECUTE_HANDLER){EndLease(Fault);EndRoll(Changed);}}
    }__finally{ownRollScope=previousScope;--depth;InterlockedDecrement(&inFlight);}
    return result;
}
void __fastcall FollowCallback(uintptr_t effect){
    if(!effect&&Thread()&&depth==1&&ownRollScope){if(nullEffects<UINT_MAX)++nullEffects;return;}
    FollowFn original=reinterpret_cast<FollowFn>(g_base+0x1F0160);
#ifdef KH2_GUMMI_INPUT_TESTS
    if(testFollow)original=testFollow;
#endif
    original(effect);
}
uintptr_t __fastcall FactoryCallback(){InterlockedIncrement(&inFlight);InterlockedIncrement64(&factoryEpoch);
    if(Thread()){EndLease(ContextChanged);EndRoll(SceneEnded);}
    FactoryFn original=reinterpret_cast<FactoryFn>(g_base+0x1FCF00);
#ifdef KH2_GUMMI_INPUT_TESTS
    if(testFactory)original=testFactory;
#endif
    uintptr_t result=0;__try{result=original();}__finally{InterlockedDecrement(&inFlight);}return result;
}
bool Tokens(const double* a,unsigned offset,uint64_t& owner,uint64_t& bridge){
    for(unsigned i=offset;i<offset+4;++i)if(!IsInteger(a[i],0,4294967295.))return false;
    owner=uint64_t(uint32_t(a[offset]))|(uint64_t(uint32_t(a[offset+1]))<<32);
    bridge=uint64_t(uint32_t(a[offset+2]))|(uint64_t(uint32_t(a[offset+3]))<<32);
    return owner?bridge&&bridge==command_challenge::bridge:bridge==0;
}
bool Tail(const double* a,unsigned first){for(unsigned i=first;i<8;++i)if(a[i]!=0)return false;return true;}
void ClearOldReceipt(){if(roll.bridge&&roll.bridge!=command_challenge::bridge&&!roll.pending){roll={};nullEffects=0;}}
bool Handle(const TrainerContext& host,unsigned slot,const double a[8],TrainerResult& r){
    if(slot<960||slot>981)return false;r={1,L"Gummi input observations are read-only."};if(slot>963)return true;
    r={2,L"Invalid Gummi input request."};if(!a||!Identity(host))return true;ClearOldReceipt();
    if(slot==961){uint64_t owner=0,bridge=0;if(!Tokens(a,0,owner,bridge)||!Tail(a,4))return true;
        if(lease.state&&lease.owner==owner&&(!owner||lease.bridge==bridge)){EndLease(Stopped);Cleanup(true);
            r={lease.state?3:0,lease.state?L"Releasing this Drain owner.":L"Drain hold released; normal input controls discharge."};}
        else r={0,L"This Drain owner is no longer active."};return true;}
    if(slot==963){if(!IsInteger(a[0],0,4294967295.)||!IsInteger(a[1],0,4294967295.)||!Tail(a,2)||(!a[0]&&!a[1]))return true;
        if(roll.pending&&roll.nonce==unsigned(a[0])&&(roll.serial==unsigned(a[1])||(a[0]&&a[1]==0))){EndRoll(Changed);Cleanup(true);}
        r={0,L"Matching pending roll request cancelled; other requests are unchanged."};return true;}
    r={3,L"Use an active unpaused Gummi mission with native input available."};
    if(slot==960){uint64_t owner=0,bridge=0;
        if(!isfinite(a[0])||a[0]<1||a[0]>30||!Tokens(a,1,owner,bridge)||!Tail(a,5))return true;
        if(lease.state){if(Running()&&lease.owner==owner&&lease.bridge==command_challenge::bridge&&lease.duration==a[0])
            r={0,L"This Drain hold is already accepted; its duration was not restarted."};return true;}
        const uint64_t epoch=Epoch();View v{};if(!Cpu()||!Read(host,v)||!DrainReady(v)||!RoutesReady()||!CodeReady())return true;
        if(!Install(false)){Cleanup(true);return true;}
        View fresh{};if(!Read(host,fresh)||!Same(fresh,v.context,v.option,epoch)||!DrainReady(fresh)){Cleanup(true);return true;}
        lease={1,a[0],GetTickCount(),0,owner,command_challenge::bridge,epoch,fresh.context,fresh.option,0};endReason=None;
        r={0,L"Drain hold accepted. The duration begins after native absorption starts."};return true;
    }
    if(!IsInteger(a[0],0,4294967295.)||!Tail(a,1))return true;const unsigned nonce=unsigned(a[0]);
    if(nonce&&roll.nonce==nonce&&roll.bridge==command_challenge::bridge){r={roll.outcome==Completed?0:3,
        L"This exact roll request was already recorded and was not repeated."};return true;}
    const uint64_t epoch=Epoch();View v{};if(roll.pending||!Cpu()||!Read(host,v)||!RollReady(v)||!RoutesReady()||!CodeReady())return true;
    if(!Install(true)){Cleanup(true);return true;}
    View fresh{};if(!Read(host,fresh)||!Same(fresh,v.context,v.option,epoch)||!RollReady(fresh)){Cleanup(true);return true;}
    unsigned serial=roll.serial+1;if(!serial)serial=1;
    roll={serial,Accepted,nonce,true,GetTickCount(),command_challenge::bridge,epoch,fresh.context,fresh.option,fresh.timer,fresh.timer};
    r={0,L"One normal barrel roll was queued for the next native input update."};return true;
}
struct Cache {bool known=false,input=false;DWORD at=0;uint64_t key[28]{};unsigned ready=0;}cache;
unsigned Observe(const TrainerContext& host){uint64_t key[28]{};gummi_mechanics::ContextKey c{};
    const bool identity=Identity(host),valid=identity&&gummi_mechanics::CheapKey(host,c);memcpy(key,c.value,sizeof(c.value));
    if(valid){const uintptr_t p=uintptr_t(c.value[1]);key[22]=Field<uintptr_t>(p,1384);key[23]=Field<unsigned>(g_base+InputRva,80);
        key[24]=(Field<uint64_t>(g_base+InputRva)&0x100)|(Field<uint64_t>(g_base+InputRva,8)&0x400);
        key[25]=At<unsigned>(0x9BA860)&1;key[26]=Field<unsigned>(p,5132)&0x80;key[27]=Epoch();}
    const DWORD now=GetTickCount();if(!cache.known||!identity||memcmp(cache.key,key,sizeof(key))||DWORD(now-cache.at)>=500){
        cache={};cache.known=true;cache.at=now;memcpy(cache.key,key,sizeof(key));View v{};
        if(valid&&Cpu()&&Read(host,v)&&RoutesReady()&&CodeReady()){cache.input=true;cache.ready=(DrainReady(v)?1u:0u)|(RollReady(v)?2u:0u);}}
    return identity&&RoutesReady()?cache.ready:0;
}
void Tick(const TrainerContext& host){
    if(Running()||roll.pending){View v{};
        if(!Read(host,v)){EndLease(ContextChanged);EndRoll(SceneEnded);}
        else{
            if(lease.bridge!=command_challenge::bridge&&Running())EndLease(ContextChanged);
            ObserveLease(v);
            if(roll.pending&&(!Same(v,roll.context,roll.option,roll.epoch)||roll.bridge!=command_challenge::bridge))EndRoll(SceneEnded);
            if(roll.pending&&DWORD(GetTickCount()-roll.requested)>=2000)EndRoll(TimedOut);
            if(!inputRouter.Verify()||!factoryRouter.Verify()){EndLease(HookLost);EndRoll(Changed);}
        }
    }
    Cleanup();ClearOldReceipt();
}
void Reset(const TrainerContext&){EndLease(Stopped);EndRoll(Changed);cache={};Cleanup(true);}
void Snapshot(const TrainerContext& host){ClearOldReceipt();const bool identity=Identity(host);const unsigned ready=Observe(host);
    SnapshotValue(964,ready&~(lease.state?1u:0u)&~(roll.pending?2u:0u));SnapshotValue(965,lease.state);
    double remaining=0;if(lease.state==2){const LONG delta=static_cast<LONG>(lease.expires-GetTickCount());if(delta>0)remaining=double(delta)/1000;}
    SnapshotValue(966,remaining);SnapshotValue(967,uint32_t(lease.owner));SnapshotValue(968,uint32_t(lease.owner>>32));
    const uint64_t bridge=identity?command_challenge::bridge:0;SnapshotValue(969,uint32_t(bridge));SnapshotValue(970,uint32_t(bridge>>32));
    SnapshotValue(971,endReason);SnapshotValue(972,lease.held);SnapshotValue(973,roll.serial);SnapshotValue(974,roll.outcome);
    SnapshotValue(975,roll.nonce);SnapshotValue(976,roll.before);SnapshotValue(977,roll.after);SnapshotValue(978,roll.serial?1:0);
    SnapshotValue(979,roll.pending?1:0);SnapshotValue(980,identity&&cache.input?1:0);SnapshotValue(981,nullEffects);
}
}
bool GummiInputHandle(const TrainerContext& c,unsigned slot,const double a[8],TrainerResult& r){return gummi_input::Handle(c,slot,a,r);}
void GummiInputTick(const TrainerContext& c){gummi_input::Tick(c);}
void GummiInputReset(const TrainerContext& c){gummi_input::Reset(c);}
void GummiInputSnapshot(const TrainerContext& c){gummi_input::Snapshot(c);}
void GummiInputCapabilities(){for(unsigned i=960;i<=981;++i)SupportCapability(i);}
