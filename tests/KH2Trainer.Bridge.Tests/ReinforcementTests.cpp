#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define KH2_REINFORCEMENT_TESTS
#define KH2_REINFORCEMENT_LIFECYCLE_TESTS
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <initializer_list>
#include <math.h>
#include <string.h>
namespace {
uintptr_t g_base=0;DWORD g_gameThread=0;
struct TrainerContext{uintptr_t base,player,status;bool sceneReady;};
struct TrainerResult{LONG code;const wchar_t* text;};
template<class T>T& At(uintptr_t rva){return *reinterpret_cast<T*>(g_base+rva);}
bool Readable(const void* pointer,SIZE_T bytes){
    uintptr_t p=reinterpret_cast<uintptr_t>(pointer);if(!p||bytes>UINTPTR_MAX-p)return false;
    const uintptr_t end=p+bytes;
    while(p<end){MEMORY_BASIC_INFORMATION m{};if(!VirtualQuery(reinterpret_cast<void*>(p),&m,sizeof(m))||m.State!=MEM_COMMIT||
        (m.Protect&(PAGE_GUARD|PAGE_NOACCESS)))return false;
        const DWORD mode=m.Protect&0xff;if(mode!=PAGE_READONLY&&mode!=PAGE_READWRITE&&mode!=PAGE_WRITECOPY&&
            mode!=PAGE_EXECUTE_READ&&mode!=PAGE_EXECUTE_READWRITE&&mode!=PAGE_EXECUTE_WRITECOPY)return false;
        const uintptr_t next=reinterpret_cast<uintptr_t>(m.BaseAddress)+m.RegionSize;if(next<=p)return false;p=next;}return true;
}
bool Writable(const void* pointer,SIZE_T bytes){if(!Readable(pointer,bytes))return false;
    uintptr_t p=reinterpret_cast<uintptr_t>(pointer),end=p+bytes;while(p<end){MEMORY_BASIC_INFORMATION m{};
        if(!VirtualQuery(reinterpret_cast<void*>(p),&m,sizeof(m)))return false;const DWORD mode=m.Protect&0xff;
        if(mode!=PAGE_READWRITE&&mode!=PAGE_WRITECOPY&&mode!=PAGE_EXECUTE_READWRITE&&mode!=PAGE_EXECUTE_WRITECOPY)return false;
        p=reinterpret_cast<uintptr_t>(m.BaseAddress)+m.RegionSize;}return true;}
uintptr_t DecodePacked(uint32_t p){return p?(At<uintptr_t>(0x2B0D720+8*((p&0x7fffffffU)>>25))|(p&0x1ffffffU)):0;}
bool IsInteger(double x,double lo,double hi){return isfinite(x)&&floor(x)==x&&x>=lo&&x<=hi;}
double values[1024]{};bool valid[1024]{},supported[1024]{};
void SnapshotValue(unsigned s,double x){values[s]=x;valid[s]=true;}
void SupportCapability(unsigned s){supported[s]=true;}
namespace combat{struct Target{uintptr_t actor=0,status=0;int mode=0;bool revenge=false;};}
namespace command_challenge{uint64_t bridge=0x1234567887654321ULL;bool available=true;bool Identity(const TrainerContext&){return available;}}
namespace script_expansion{
constexpr uintptr_t EnemyDescriptor=0x7528E8;
struct Vector{float x=0,y=0,z=0,w=0;};
enum Outcome:unsigned{Never,Accepted,Completed,Changed,SceneEnded,TimedOut,Rejected};
struct Receipt{uint32_t serial=0;Outcome outcome=Never;uint32_t nonce=0;};
DWORD testNow=100000;bool testHost=true,testControl=true;
template<class T>T& Field(uintptr_t p,SIZE_T n=0){return *reinterpret_cast<T*>(p+n);}
bool Range(uintptr_t p,SIZE_T n){return p&&n<=UINTPTR_MAX-p&&Readable(reinterpret_cast<void*>(p),n);}
bool WRange(uintptr_t p,SIZE_T n){return Range(p,n)&&Writable(reinterpret_cast<void*>(p),n);}
bool OnThread(){return g_base&&g_gameThread==GetCurrentThreadId();}
DWORD Now(){return testNow;}
bool HostFresh(){return OnThread()&&testHost;}
bool Controlled(const TrainerContext& c){return HostFresh()&&testControl&&c.base==g_base&&c.sceneReady;}
void Next(Receipt& r,uint32_t nonce=0){if(++r.serial==0)++r.serial;r.outcome=Accepted;r.nonce=nonce;}
}
#include "../../src/KH2Trainer.Bridge/ReinforcementFeatures.inl"
using namespace reinforcement;
constexpr uintptr_t Player=0x10000,Source=0x20000,Object=0x30000,Param=0x40000,Script=0x50000,Clone=0x60000;
unsigned checks=0,failures=0,factoryCalls=0,initCalls=0,retireCalls=0,nextClone=0;
bool admission=true,admittedInit=true,retirement=true,retireThrows=false;
unsigned factoryMode=0,initMode=0;uintptr_t lastActor=0;
unsigned selectedModel=301;bool defaultsOkay=true,appearanceOkay=false;
void Check(bool x,const char* label){++checks;if(!x){++failures;printf("FAIL: %s\n",label);}}
TrainerContext GameContext(){return {g_base,g_base+Player,g_base+0x18000,true};}
bool AdmitFixture(const TrainerContext&,Proposal& p,bool){
    p={{g_base+Source,g_base+0x28000,2,false},g_base+Object,g_base+Param,g_base+Script,selectedModel,{10,20,30,1},0.5f};return admission;}
bool InitProbe(uintptr_t actor,const Proposal& p){return admittedInit&&Field<unsigned>(actor,2488)==0x81&&
    Field<uintptr_t>(actor,1472)==actor+4096&&Field<uintptr_t>(actor,1456)==actor+8192&&
    Field<uintptr_t>(actor+4096,624)==p.param;}
bool RetireProbe(uintptr_t,uintptr_t,uintptr_t){return retirement;}
bool DefaultProbe(uintptr_t){return defaultsOkay;}
bool AppearanceProbe(uintptr_t,const Proposal&){return appearanceOkay;}
uintptr_t __fastcall Factory(unsigned objectId,const Vector* position,float yaw){
    ++factoryCalls;Check(objectId==selectedModel&&position->x==10&&position->y==20&&position->z==30&&position->w==1&&yaw==0.5f,
        "factory receives admitted target type and finite source position");
    if(factoryMode==1)return 0;if(factoryMode==2)return g_base+Source;
    if(factoryMode==3)RaiseException(0xE0425152,0,0,nullptr);
    const uintptr_t actor=g_base+Clone+0x10000*nextClone++;lastActor=actor;
    Field<uint32_t>(actor)=static_cast<uint32_t>(script_expansion::EnemyDescriptor);
    Field<uint32_t>(actor,4)=static_cast<uint32_t>(actor-g_base);Field<uint32_t>(actor,8)=Object;
    Field<unsigned>(actor,2488)=1;Field<uint32_t>(actor,2704)=static_cast<uint32_t>(At<uintptr_t>(0x2A171C8)-g_base);
    At<uintptr_t>(0x2A171C8)=actor;
    if(factoryMode==4)testObserver=false;
    if(factoryMode==5)At<uintptr_t>(0x9BA920)+=16;
    if(factoryMode==6)Field<uint32_t>(actor,8)=Object+96;
    return actor;
}
intptr_t __fastcall Init(uintptr_t descriptor,uintptr_t actor){
    ++initCalls;Check(descriptor==g_base+script_expansion::EnemyDescriptor,"init receives exact enemy descriptor");
    if(initMode==1)RaiseException(0xE0425153,0,0,nullptr);
    if(initMode==2)return 0;
    Field<unsigned>(actor,2488)=0x81;Field<uintptr_t>(actor,1472)=actor+4096;Field<uintptr_t>(actor,1456)=actor+8192;
    Field<uintptr_t>(actor+4096,624)=g_base+Param;
    if(initMode==3)At<uintptr_t>(0x9BA920)+=16;
    if(initMode==4)testWatches[0].alive=false;
    if(initMode==5)testObserver=false;
    if(initMode==6)Field<uint32_t>(actor,8)=Object+96;
    return 0;
}
intptr_t __fastcall Retire(uintptr_t descriptor,uintptr_t actor){++retireCalls;
    Check(descriptor==g_base+script_expansion::EnemyDescriptor,"retire uses normal enemy descriptor slot56");
    if(retireThrows)RaiseException(0xE0425154,0,0,nullptr);
    Field<unsigned>(actor,288)|=0x10000000u;return 0;}
void ReadyFixture(){
    memset(reinterpret_cast<void*>(g_base),0,0x2C00000);memset(values,0,sizeof(values));memset(valid,0,sizeof(valid));memset(supported,0,sizeof(supported));
    // Use the production segmented decoder. A32MiB-aligned image lets its
    // region0 encode every synthetic Actor with the true bitwise-OR rule.
    At<uintptr_t>(0x2B0D720)=g_base;
    g_gameThread=GetCurrentThreadId();command_challenge::available=true;
    script_expansion::testNow=100000;script_expansion::testHost=script_expansion::testControl=true;
    for(auto& l:leases)l={};receipt={};lastPoll=0;testNextGeneration=0;for(auto& w:testWatches)w={};
    testCode=testTables=testMutex=testObserver=true;testScans=testLocks=testUnlocks=0;
    testCandidate=AdmitFixture;testInitialized=InitProbe;testRetirementReady=RetireProbe;testFactory=Factory;testInit=Init;testRetire=Retire;
    admission=admittedInit=retirement=true;retireThrows=false;factoryMode=initMode=0;factoryCalls=initCalls=retireCalls=nextClone=0;lastActor=0;
    selectedModel=301;defaultsOkay=true;appearanceOkay=false;testDefaults=DefaultProbe;testAppearance=AppearanceProbe;
    At<uintptr_t>(0x9BA920)=g_base+0x100000;At<uintptr_t>(0x716868)=g_base+0x110000;At<BYTE>(0x717008)=2;
    At<uintptr_t>(0x2A171C8)=g_base+Player;At<uint32_t>(Player+2704)=Source;
}
TrainerResult Command(unsigned slot,uint64_t owner=0,unsigned seconds=30,uint64_t bridge=0){
    double args[8]{};unsigned p=slot==680?1:0;if(p)args[0]=seconds;
    args[p]=uint32_t(owner);args[p+1]=uint32_t(owner>>32);args[p+2]=uint32_t(bridge);args[p+3]=uint32_t(bridge>>32);
    TrainerResult r{};Check(ReinforcementHandle(GameContext(),slot,args,r),"command belongs to module");return r;
}
bool CaughtStart(){bool caught=false;__try{Start(GameContext(),30,17);}__except(EXCEPTION_EXECUTE_HANDLER){caught=true;}return caught;}
bool CaughtReset(){bool caught=false;__try{Reset(GameContext());}__except(EXCEPTION_EXECUTE_HANDLER){caught=true;}return caught;}
void Remove(uintptr_t actor){uintptr_t node=At<uintptr_t>(0x2A171C8),previous=0;
    while(node){const uintptr_t next=DecodePacked(Field<uint32_t>(node,2704));if(node==actor){
        if(previous)Field<uint32_t>(previous,2704)=next?static_cast<uint32_t>(next-g_base):0;else At<uintptr_t>(0x2A171C8)=next;return;}
        previous=node;node=next;}}
void Advance(unsigned ms=101){script_expansion::testNow+=ms;ReinforcementTick(GameContext());}
void ExpandedLifecycle(){
    for(unsigned id:{302u,1u}){
        ReadyFixture();selectedModel=id;
        Check(Command(680,17,1,command_challenge::bridge).code==0,"new-model request is accepted while appearance is pending");
        Check(leases[0].state==Initializing&&leases[0].awaitingAppearance&&receipt.outcome==script_expansion::Accepted,
            "Event0 success retains initializing ownership without completed receipt");
        Snapshot(GameContext());Check(values[690]==1&&values[693]==0&&values[694]==id&&values[687]==1,
            "pending snapshot has model and generation but no active duration");
        Advance(2500);Check(leases[0].state==Initializing&&!retireCalls,"appearance may wait inside three-second window");
        appearanceOkay=true;Advance(101);Check(leases[0].state==Active&&!leases[0].awaitingAppearance&&receipt.outcome==script_expansion::Completed,
            "matching child and motion observations are required to complete new reinforcement");
        Advance(999);Check(leases[0].state==Active,"active TTL starts at appearance confirmation rather than factory call");
        Advance(101);Check(leases[0].state==Retiring&&retireCalls==1,"new type keeps normal TTL retirement");
        Remove(lastActor);Advance();Check(!Count()&&receipt.outcome==script_expansion::TimedOut,"new type cleanup completes only after native absence");
    }
    ReadyFixture();selectedModel=302;Check(Start(GameContext(),30,2),"pending timeout fixture");Advance(2999);
    Check(leases[0].state==Initializing,"deadline has not elapsed at2999ms");appearanceOkay=true;Advance(101);
    Check(leases[0].state==Retiring&&receipt.outcome!=script_expansion::Completed&&retireCalls==1,
        "late appearance cannot convert timed-out allocation into fulfilled reward");
    Remove(lastActor);Advance();Check(!Count()&&receipt.outcome==script_expansion::TimedOut,"unconfirmed appearance timeout preserves its terminal cause");
    ReadyFixture();selectedModel=1;Check(Start(GameContext(),30,9),"pending cancellation fixture");
    Check(Stop(GameContext(),10)&&leases[0].state==Initializing&&!retireCalls,"foreign owner does not cancel pending appearance");
    Check(!Stop(GameContext(),9)&&leases[0].state==Retiring&&retireCalls==1,"matching owner cancels pending appearance through native retirement");
    appearanceOkay=true;Advance();Check(leases[0].state==Retiring&&receipt.outcome!=script_expansion::Completed,"canceled pending appearance cannot later complete");
    ReadyFixture();selectedModel=302;defaultsOkay=false;
    Check(!Start(GameContext(),30,9)&&leases[0].state==Retiring&&!initCalls&&retireCalls==1,"unexpected factory scene parameters retire owned actor before init");
    ReadyFixture();selectedModel=1;initMode=3;
    Check(!Start(GameContext(),30,9)&&!Count()&&!retireCalls&&receipt.outcome==script_expansion::SceneEnded,"scene changed during Event0 cannot publish initialized actor or write stale cleanup");
    ReadyFixture();selectedModel=302;initMode=4;
    Check(!Start(GameContext(),30,9)&&!Count()&&!retireCalls&&receipt.outcome==script_expansion::Changed,"generation invalidated during Event0 prevents stale success");
    ReadyFixture();selectedModel=1;initMode=5;
    Check(!Start(GameContext(),30,9)&&Count()==1&&leases[0].state==Retiring&&!retireCalls,"unknown generation after Event0 retains ownership without write");
    ReadyFixture();selectedModel=302;initMode=6;
    Check(!Start(GameContext(),30,9)&&Count()==1&&leases[0].state==Retiring&&!retireCalls,"changed actor type during Event0 is never initialized or retired as the old type");
    ReadyFixture();selectedModel=302;Check(Start(GameContext(),30,9),"pending context-loss fixture");At<uintptr_t>(0x9BA920)+=16;Advance();
    Check(!Count()&&!retireCalls&&receipt.outcome==script_expansion::SceneEnded,"pending scene loss never touches obsolete actor");
    ReadyFixture();selectedModel=1;Check(Start(GameContext(),30,9),"pending heartbeat fixture");script_expansion::testHost=false;Advance();
    Check(leases[0].state==Retiring&&retireCalls==1,"pending heartbeat loss retains cleanup ownership");
    ReadyFixture();selectedModel=302;Check(Start(GameContext(),30,9),"pending reused actor fixture");testWatches[0].alive=false;appearanceOkay=true;Advance();
    Check(!Count()&&!retireCalls&&receipt.outcome!=script_expansion::Completed,"reused generation cannot confirm pending appearance");
    ReadyFixture();selectedModel=1;Check(Start(GameContext(),30,0)&&Start(GameContext(),30,3)&&Start(GameContext(),30,4),"all three slots can be pending appearances");
    Check(!Start(GameContext(),30,5)&&factoryCalls==3,"pending appearances count toward bounded owned capacity");Reset(GameContext());
    Check(retireCalls==3&&leases[0].state==Retiring&&leases[1].state==Retiring&&leases[2].state==Retiring,"reset cancels every pending owner without raw deletes");
    ReadyFixture();selectedModel=302;script_expansion::testNow=UINT32_MAX-1500;Check(Start(GameContext(),30,9),"pending clock wrap fixture");Advance(2500);
    Check(leases[0].state==Initializing,"unsigned clock wrap preserves predeadline pending state");Advance(601);
    Check(leases[0].state==Retiring&&retireCalls==1,"unsigned clock wrap respects three-second appearance deadline");
}
}
int main(){
    void* arena=VirtualAlloc(nullptr,0x4C00000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);if(!arena)return 2;
    g_base=(reinterpret_cast<uintptr_t>(arena)+0x1FFFFFF)&~uintptr_t(0x1FFFFFF);
    for(unsigned bad=0;bad<10;++bad){ReadyFixture();switch(bad){case 0:g_gameThread=0;break;case 1:script_expansion::testHost=false;break;
        case 2:script_expansion::testControl=false;break;case 3:testCode=false;break;case 4:testTables=false;break;case 5:testMutex=false;break;
        case 6:testObserver=false;break;case 7:admission=false;break;case 8:At<uintptr_t>(0x2A171C8)=g_base+Source;break;
        case 9:At<uint32_t>(Source+2704)=Player;break;}
        Check(!Start(GameContext(),30,1),"admission/thread/code/list failure rejects start");Check(!factoryCalls&&!Count(),"rejected admission does not allocate or publish ownership");
        Check(!testMutex||testLocks==testUnlocks,"every acquired mutex balances on failure");}
    ReadyFixture();for(unsigned seconds:{0u,121u})Check(Command(680,0,seconds).code==2,"duration bounds reject");
    Check(Command(680,1,30,0).code==3,"owner without bridge rejected");Check(Command(680,0,30,command_challenge::bridge).code==3,"bridge without owner rejected");
    Check(Command(680,1,30,1).code==3,"foreign bridge rejected");Check(!factoryCalls,"invalid owners never call native factory");
    ReadyFixture();Check(Command(680,17,30,command_challenge::bridge).code==0,"owned start initialized");
    Check(Count()==1&&leases[0].state==Active&&receipt.outcome==script_expansion::Completed&&initCalls==1,"delivery requires real init observations");
    const uintptr_t actor=lastActor;Snapshot(GameContext());Check(values[690]==2&&values[691]==17&&values[693]==30&&values[694]==301&&values[695]!=0,
        "active snapshot identifies exact owner, object, generation and native lifetime");
    Check(Command(680,17,30,command_challenge::bridge).code==3&&factoryCalls==1,"duplicate owner cannot allocate again");
    Check(Command(681,18,30,command_challenge::bridge).code==0&&!retireCalls&&Count()==1,"foreign owner cancellation is no-op");
    Check(Command(681,17,30,command_challenge::bridge).code==3&&retireCalls==1&&leases[0].state==Retiring,"stop retains lease after native request");
    Check(Command(681,17,30,command_challenge::bridge).code==3&&retireCalls==1,"repeated stop neither duplicates native request nor claims absence");
    Snapshot(GameContext());Check(values[693]==0&&values[688]==1,"retiring has no misleading countdown");
    Remove(actor);Check(Command(681,17,30,command_challenge::bridge).code==0&&Count()==0,"complete list absence confirms stop");
    Snapshot(GameContext());bool empty=true;for(unsigned s=690;s<714;++s)empty&=values[s]==0;Check(empty,"empty lease rows clear every retained field");
    ReadyFixture();Check(Start(GameContext(),1,1),"short TTL start");Advance(999);Check(leases[0].state==Active&&!retireCalls,"TTL starts on confirmed initialization");
    Advance(101);Check(leases[0].state==Retiring&&retireCalls==1,"TTL requests normal retirement");Advance(60000);Check(Count()==1&&retireCalls==1,"retirement can remain pending beyond duration without forced deletion");
    Remove(lastActor);Advance();Check(!Count()&&receipt.outcome==script_expansion::TimedOut,"confirmed TTL retirement preserves its timeout cause");
    ReadyFixture();Check(Start(GameContext(),30,0)&&Start(GameContext(),30,0)&&Start(GameContext(),30,9),"three concurrent manual and owned clones");
    Check(!Start(GameContext(),30,10)&&factoryCalls==3,"maximum three includes every owner");
    Check(Command(681).code==3&&retireCalls==2&&leases[2].state==Active,"manual stop only requests manual clones");
    ReinforcementReset(GameContext());Check(retireCalls==3&&leases[2].state==Retiring,"reset requests every owner");
    ReadyFixture();Check(Command(680,1,30,command_challenge::bridge).code==0&&
        Command(680,0x100000001ULL,30,command_challenge::bridge).code==0,"distinct owner high words admit separate leases");
    Check(Command(681,0x100000001ULL,30,command_challenge::bridge).code==3&&leases[0].state==Active&&leases[1].state==Retiring,
        "stop matches all64ownerbits");Snapshot(GameContext());Check(values[700]==1&&values[699]==1,"snapshot preserves owner high and low words");
    ReadyFixture();Check(Start(GameContext(),30,2),"scene test start");At<uintptr_t>(0x9BA920)+=16;Advance();
    Check(!Count()&&!retireCalls&&receipt.outcome==script_expansion::SceneEnded,"new heap clears metadata without old Actor writes");
    ReadyFixture();Check(Start(GameContext(),30,2),"birth reuse test start");testWatches[0].alive=false;Advance();
    Check(!Count()&&!retireCalls,"positive birth generation invalidation drops lease without retirement of replacement");
    ReadyFixture();Check(Start(GameContext(),30,2),"unknown observer test start");testObserver=false;ReinforcementReset(GameContext());
    Check(Count()==1&&leases[0].state==Retiring&&!retireCalls,"observer fault retains uncertainty and prevents Actor write");
    testObserver=true;Advance();Check(retireCalls==1,"observer restoration permits verified normal cleanup");
    ReadyFixture();Check(Start(GameContext(),30,2),"heartbeat test start");script_expansion::testHost=false;Advance();
    Check(leases[0].state==Retiring&&retireCalls==1,"heartbeat loss initiates native cleanup");
    ReadyFixture();Check(Start(GameContext(),30,2),"death test start");Field<unsigned>(lastActor,2488)|=4;ReinforcementReset(GameContext());
    Check(!retireCalls&&Count()==1,"natural death does not invoke reward-bearing retirement slot twice");Remove(lastActor);Advance();Check(!Count(),"natural death removal releases owner");
    ReadyFixture();Check(Start(GameContext(),30,2),"foreign shape test start");Field<uint32_t>(lastActor,8)=Object+96;ReinforcementReset(GameContext());
    Check(!retireCalls&&Count()==1,"foreign Actor shape is preserved and remains uncertain");
    ReadyFixture();factoryMode=1;Check(!Start(GameContext(),30,2)&&!Count()&&receipt.outcome==script_expansion::Rejected,"native null result is rejected and metadata released");
    ReadyFixture();factoryMode=2;Check(!Start(GameContext(),30,2)&&!Count()&&!retireCalls,"factory returning an existing Actor never adopts or retires it");
    ReadyFixture();factoryMode=3;Check(CaughtStart()&&Count()==1&&testLocks==testUnlocks,"factory exception preserves uncertain owner and releases mutex");
    Check(!Stop(GameContext(),17)&&leases[0].state==Retiring&&!retireCalls,"unknown factory return cannot produce a false stop ACK");
    ReadyFixture();initMode=1;Check(CaughtStart()&&Count()==1&&leases[0].bound&&testLocks==testUnlocks,"init exception retains observed owned Actor");
    ReinforcementReset(GameContext());Check(retireCalls==1&&leases[0].state==Retiring,"partial initialized owned Actor receives normal cleanup when guarded");
    ReadyFixture();initMode=2;Check(!Start(GameContext(),30,2)&&Count()==1&&leases[0].state==Retiring&&receipt.outcome==script_expansion::Rejected,
        "unconfirmed init cannot deliver reward and remains owned for cleanup");
    ReadyFixture();factoryMode=4;Check(!Start(GameContext(),30,2)&&Count()==1&&!leases[0].bound,"metadata bind failure retains unknown ownership");
    Check(!Stop(GameContext(),2)&&!retireCalls,"unbound generation never authorizes retirement");
    ReadyFixture();factoryMode=5;Check(!Start(GameContext(),30,2)&&!Count()&&!initCalls&&!retireCalls,"scene change during factory blocks init without stale writes");
    ReadyFixture();factoryMode=6;Check(!Start(GameContext(),30,2)&&Count()==1&&!initCalls&&!retireCalls,"unexpected factory shape stays uncertain");
    ReadyFixture();Check(Start(GameContext(),30,2),"mutex contention cleanup start");testMutex=false;ReinforcementReset(GameContext());
    Check(Count()==1&&!retireCalls,"contended engine mutex does not block or fake cleanup");testMutex=true;Advance();Check(retireCalls==1,"later nonblocking mutex acquisition retries owned cleanup");
    ReadyFixture();Check(Start(GameContext(),30,2),"retirement guard test start");retirement=false;Reset(GameContext());
    Check(Count()==1&&leases[0].state==Retiring&&!retireCalls,"unavailable retirement structure keeps owner pending");retirement=true;Advance();Check(retireCalls==1,"validated retirement structure permits later cleanup");
    ReadyFixture();Check(Start(GameContext(),30,2),"retirement exception test start");retireThrows=true;
    Check(CaughtReset()&&Count()==1&&leases[0].state==Retiring&&testLocks==testUnlocks,"retirement exception retains owner and releases engine mutex");
    retireThrows=false;Advance();Check(retireCalls==2&&Count()==1,"native retirement retry does not claim immediate removal");
    ReadyFixture();Check(Start(GameContext(),30,2),"loading stop start");TrainerContext loading=GameContext();loading.sceneReady=false;Reset(loading);
    Check(Count()==1&&!retireCalls,"uncertain loading state retains owner without Actor access");Advance();Check(retireCalls==1,"same-scene cleanup resumes when scene readable");
    ReadyFixture();Check(Start(GameContext(),30,2),"invalid packed link cleanup start");
    At<uintptr_t>(0x2A171C8)=g_base+Player;At<uint32_t>(Player+2704)=0x82000000u;At<uintptr_t>(0x2B0D728)=0;
    Check(DecodePacked(0x82000000u)==0&&!ReadList().complete,"nonzero packed link decoding to null is an invalid list");
    Check(!Stop(GameContext(),2)&&Count()==1&&!retireCalls,"malformed packed link cannot forge absence or stop acknowledgement");
    ReadyFixture();for(unsigned i=0;i<20;++i){Advance();Snapshot(GameContext());}Check(testScans==0&&!factoryCalls&&!retireCalls,"idle ticks and readiness snapshots do not scan live Actors");
    ReadyFixture();Check(Start(GameContext(),30,2),"throttle test start");const unsigned scans=testScans;lastPoll=Now();Advance(1);Check(testScans==scans,"active scans throttled below100ms");
    Advance(100);Check(testScans==scans+1,"one bounded active list traversal per poll");
    ReadyFixture();receipt.serial=UINT32_MAX;Check(Start(GameContext(),30,2)&&receipt.serial==1,"receipt serial skips zero on wrap");
    ReadyFixture();ReinforcementCapabilities();Check(supported[680]&&supported[715]&&!supported[686]&&!supported[679]&&!supported[716],"only implemented contract capabilities published");
    TrainerResult unknown{};double args[8]{};Check(!ReinforcementHandle(GameContext(),679,args,unknown),"foreign slot declined");
    ExpandedLifecycle();
    printf("Reinforcement lifecycle: %u checks, %u failures\n",checks,failures);VirtualFree(arena,0,MEM_RELEASE);return failures?1:0;
}
