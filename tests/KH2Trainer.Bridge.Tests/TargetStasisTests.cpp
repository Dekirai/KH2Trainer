// Synthetic private memory only; no live process, inputs, saves or Twitch calls.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
namespace {DWORD clockNow=100000;DWORD WINAPI TestClock(){return clockNow;}}
#define GetTickCount TestClock
#define KH2DEV_PAYLOAD_TESTS
#define KH2_TARGET_STASIS_TESTS
#include "../../src/KH2Trainer.Bridge/TrainerBridge.cpp"
#undef GetTickCount
namespace {
#include "../../src/KH2Trainer.Bridge/TargetStasisFeatures.inl"
namespace ts=target_stasis;using ts::Field;
SharedState shared{};unsigned checks=0,failures=0,calls=0,behavior=0;BYTE originalResult=0;
constexpr uintptr_t Player=0x220000,Enemy=0x224000,Object=0x228000,PlayerObject=0x228100,Status=0x2A17290+632;
constexpr uintptr_t AppManager=0x210000,GameManager=0x211000,ActorManager=0x212000,GameTask=0x213000,ActorTask=0x214000;
constexpr uint64_t Owner=0xF123456789ABCDEFULL,Bridge=0x9ABCDEF012345678ULL;
void Check(bool okay,const char* text){++checks;if(!okay){++failures;printf("FAIL %s\n",text);}}
uint32_t Encode(uintptr_t p){if(!p)return 0;const uintptr_t region=p&~uintptr_t(0x1ffffff);for(unsigned i=1;i<64;++i){auto& cell=At<uintptr_t>(0x2B0D720+8*i);
    if(!cell||cell==region){cell=region;return 0x80000000u|(i<<25)|uint32_t(p&0x1ffffff);}}abort();}
TrainerContext Context(){return MakeTrainerContext();}
BYTE __fastcall Native(uintptr_t actor){++calls;if(behavior==1){behavior=0;Check(ts::Callback(actor)==originalResult,"recursive callback forwards original");behavior=1;}
    if(behavior==2)RaiseException(0xE1234567,0,0,nullptr);return originalResult;}
void Manager(uintptr_t manager,uintptr_t task,uintptr_t callback){At<uintptr_t>(manager+16)=At<uintptr_t>(manager+24)=g_base+task;
    At<uintptr_t>(task)=g_base+callback;At<uintptr_t>(task+88)=g_base+manager;}
void Setup(){ZeroMemory(reinterpret_cast<void*>(g_base),kImageSize);ZeroMemory(&shared,sizeof(shared));g_shared=&shared;g_gameThread=GetCurrentThreadId();g_disabled=0;
    actor_lifetime::observerStatus=actor_lifetime::Fault;clockNow=ts::testNow=100000;shared.hostHeartbeat=clockNow;
    ts::lease={};ts::endReason=0;ts::retiredOwner=0;ts::lastPoll=0;ts::depth=0;ts::testControlled=ts::testGeneration=ts::testInstall=ts::testRestore=true;ts::testHook=false;
    ts::testTargetGeneration=11;ts::testPlayerGeneration=12;ts::testPins=ts::testUnpins=ts::testDeepScans=ts::testCallbacks=0;
    ts::testOriginal=Native;ts::testCaller=g_base+target_stasis_router::ReturnRva;ts::testBeforeOverride=nullptr;calls=behavior=0;originalResult=0;
    command_challenge::bridge=Bridge;command_challenge::bridgeBase=g_base;command_challenge::randomAttempted=true;
    At<BYTE>(kSceneReadyRva)=At<BYTE>(0x9BA8D0)=1;At<uintptr_t>(kItemTableRva)=g_base+0x240000;At<int>(0x716884)=1;
    At<uintptr_t>(0x716868)=g_base+GameManager;At<uintptr_t>(0x9BA888)=g_base+AppManager;At<uintptr_t>(0x2A17180)=g_base+ActorManager;
    At<uintptr_t>(0x9BA920)=g_base+0x215000;Manager(GameManager,GameTask,0x3BF550);Manager(ActorManager,ActorTask,0x3BF5E0);
    At<uintptr_t>(0x2A105D0)=At<uintptr_t>(0x2A171C8)=g_base+Player;
    At<unsigned>(Player+4)=Encode(g_base+Player);At<unsigned>(Player+8)=Encode(g_base+PlayerObject);At<unsigned>(PlayerObject)=84;
    At<uintptr_t>(Player+1472)=g_base+0x2A17290;At<unsigned>(Player+1736)=0x1000086;
    At<int>(0x2A17290)=At<int>(0x2A17290+4)=100;At<int>(0x2A17290+608)=1;At<int>(0x2A17290+612)=11;At<unsigned>(0x2A17290+616)=Encode(g_base+Player);
    At<unsigned>(Player+2704)=Encode(g_base+Enemy);At<unsigned>(Enemy)=Encode(g_base+mechanics_combat::Descriptor);
    At<unsigned>(Enemy+4)=Encode(g_base+Enemy);At<unsigned>(Enemy+8)=Encode(g_base+Object);At<unsigned>(Enemy+1736)=0x16;
    At<unsigned>(Enemy+2488)=0x80;At<float>(Enemy+2568)=At<float>(Enemy+2732)=1;
    At<uintptr_t>(Enemy+1472)=g_base+Status;At<unsigned>(Object)=301;At<BYTE>(Object+4)=4;
    At<int>(Status)=At<int>(Status+4)=150;At<int>(Status+612)=5;At<unsigned>(Status+616)=Encode(g_base+Enemy);
    At<uintptr_t>(Player+3528)=g_base+combat::LockRva;At<uintptr_t>(combat::LockRva+56)=g_base+Player;At<int>(combat::LockRva)=2;
    At<unsigned>(combat::LockRva+4)=Encode(g_base+Enemy);
    for(const auto& p:target_stasis_pins::Pins)memcpy(reinterpret_cast<void*>(g_base+p.rva),p.bytes,p.size);
    for(double& value:shared.values)value=NAN;
    uintptr_t s=0,o=0;Check(ts::Shape(g_base+Enemy,s,o)&&ts::Controlled(Context())&&ts::Scheduler(),"full positive Actor/status/task scheduler fixture");}
TrainerResult Call(unsigned slot,const double a[8]){TrainerResult r{};Check(TargetStasisHandle(Context(),slot,a,r),"stasis command routed");return r;}
TrainerResult Start(unsigned seconds=5,uint64_t owner=0,uint64_t bridge=0){double a[8]={double(seconds),double(uint32_t(owner)),double(uint32_t(owner>>32)),double(uint32_t(bridge)),double(uint32_t(bridge>>32))};return Call(940,a);}
TrainerResult Stop(uint64_t owner=0,uint64_t bridge=0){double a[8]={double(uint32_t(owner)),double(uint32_t(owner>>32)),double(uint32_t(bridge)),double(uint32_t(bridge>>32))};return Call(941,a);}
BYTE Hit(uintptr_t actor=0){if(!actor)actor=g_base+Enemy;At<uintptr_t>(0x2A17248)=actor;BYTE result=0;
    __try{result=ts::Callback(actor);}__finally{At<uintptr_t>(0x2A17248)=0;}return result;}
bool FaultHit(){bool caught=false;__try{Hit();}__except(GetExceptionCode()==0xE1234567?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){caught=true;}return caught;}
void Advance(unsigned ms,bool heartbeat=true){clockNow+=ms;ts::testNow=clockNow;if(heartbeat)shared.hostHeartbeat=clockNow;TargetStasisTick(Context());}
void Mutate(){switch(behavior){case 3:++ts::testTargetGeneration;break;case 4:++ts::testPlayerGeneration;break;case 5:++command_challenge::bridge;break;
    case 6:++At<BYTE>(0x717008);break;case 7:At<int>(Status)=0;break;case 8:At<unsigned>(Enemy+288)|=0x10000000;break;
    case 9:At<unsigned>(Enemy+2488)|=4;break;case 10:At<float>(Enemy+2732)=0;break;
    case 11:At<float>(Enemy+2568)=0;At<unsigned>(Enemy+2488)|=0x10;break;case 12:At<BYTE>(0xABAC58)=1;break;
    case 13:At<uintptr_t>(0x2A17248)=g_base+Player;break;case 14:ts::testHook=false;break;case 15:At<int>(Status+612)++;break;}}
void Cases(){
    for(unsigned seconds:{1u,5u,30u}){Setup();Check(!Start(seconds,Owner,Bridge).code&&ts::lease.state==ts::Preparing,"owned acquire only prepares");
        TargetStasisSnapshot(Context());Check(shared.values[942]==1&&shared.values[944]==0&&shared.values[951]==0&&shared.values[949]==11,"unconfirmed snapshot cannot charge");
        Check(Hit()==1&&calls==1&&ts::lease.state==ts::Active&&ts::lease.applied==1,"first eligible native predicate is overridden exactly once");
        TargetStasisSnapshot(Context());Check(shared.values[942]==2&&shared.values[944]==seconds&&shared.values[951]==1&&shared.values[953]==301,"active typed result matches actual application");
        const DWORD begun=ts::lease.started;Check(!Start(seconds,Owner,Bridge).code&&ts::lease.started==begun,"owner retry idempotent and never extends");
        Check(Start(seconds+1,Owner,Bridge).code!=0&&Start(seconds,Owner+1,Bridge).code!=0,"parameter or foreign owner cannot replace lease");
        Check(!Stop(Owner+1,Bridge).code&&ts::lease.state==ts::Active,"foreign nonce stop is idempotent no-op");
        Check(Stop(Owner,Bridge+1).code!=0&&ts::lease.state==ts::Active,"other bridge cannot release lease");
        Advance(seconds*1000);Check(ts::lease.state==ts::Empty&&ts::endReason==ts::Deadline&&!ts::testHook&&ts::testPins==ts::testUnpins,"deadline cleanly restores and unpins");
        TargetStasisSnapshot(Context());Check(!shared.values[942]&&!shared.values[944]&&!shared.values[945]&&!shared.values[949]&&!shared.values[951]&&!shared.values[953],"idle identity/result fields zero");
        Check(Start(seconds,Owner,Bridge).code!=0,"completed owner cannot reacquire");}
    Setup();Check(!Start().code,"manual starts");originalResult=7;Check(Hit()==7&&ts::lease.state==ts::Preparing&&!ts::lease.applied,"native noncanonical nonzero result preserved without confirmation");
    Advance(3000);Check(ts::lease.state==ts::Empty&&ts::endReason==ts::PrepareTimeout,"already-native-stopped target times out unconfirmed");
    Setup();Check(!Start().code,"global-stop prepare");At<unsigned>(0x2A11400)=0x20;Check(Hit()==0&&ts::lease.state==ts::Preparing&&!ts::lease.applied,"separate native global stop is not falsely confirmed");
    At<unsigned>(0x2A11400)=0;Check(Hit()==1,"eventual ordinary update confirms");originalResult=1;Check(Hit()==1&&ts::lease.state==ts::CleanupPending&&ts::endReason==ts::NativeStop,"new native stop supersedes active owned stop");
    TargetStasisTick(Context());Check(ts::lease.state==ts::Empty,"native-stop cleanup completes postupdate");
    Setup();Check(!Start().code,"foreign actor test armed");Check(Hit(g_base+Player)==0&&calls==1&&ts::lease.applied==0,"foreign Actor not stopped");
    ts::testCaller=g_base+123;Check(Hit()==0&&ts::lease.applied==0,"noncallsite callback not adopted");ts::testCaller=g_base+target_stasis_router::ReturnRva;
    behavior=1;Check(Hit()==1&&calls==4&&ts::lease.applied==1,"nested callback calls original each time but applies once");
    Setup();Check(!Start().code,"SEH test armed");behavior=2;Check(FaultHit()&&calls==1&&ts::lease.state==ts::CleanupPending&&ts::endReason==ts::Fault&&ts::depth==0,"original SEH propagates after balanced depth and ownership cancellation");
    TargetStasisTick(Context());Check(ts::lease.state==ts::Empty&&ts::testPins==ts::testUnpins,"exception cleanup retains no pins");
    for(unsigned b=3;b<=15;++b){Setup();Check(!Start(5,Owner,Bridge).code,"mutation test acquired");behavior=b;ts::testBeforeOverride=Mutate;
        Check(Hit()==0&&calls==1&&ts::lease.state==ts::CleanupPending&&!ts::lease.applied,"immediate context/lifetime change blocks override");
        TargetStasisSnapshot(Context());Check(shared.values[942]==3&&shared.values[944]==0&&shared.values[945]==double(Owner&0xffffffffULL)&&shared.values[949]==11,"cleanup keeps request ownership and no remaining time");
        TargetStasisTick(Context());Check(ts::lease.state==ts::Empty,"mutation cleanup postupdate");}
    Setup();ts::testInstall=false;Check(Start().code!=0&&ts::lease.state==ts::Empty&&ts::testPins==ts::testUnpins,"failed install releases watches");
    Setup();Check(!Start(5,Owner,Bridge).code&&Hit()==1,"retained cleanup setup");ts::testRestore=false;Check(!Stop(Owner,Bridge).code&&ts::lease.state==ts::CleanupPending,"uncertain restore retains owner");
    Check(Hit()==0&&calls==2,"pending cleanup route still forwards native");Check(Start().code!=0,"cleanup excludes new manual ownership");ts::testRestore=true;TargetStasisTick(Context());Check(ts::lease.state==ts::Empty,"retry confirms cleanup");
    Setup();Check(!Start().code&&Hit()==1,"host expiry setup");Advance(5001,false);Check(ts::lease.state==ts::Empty&&ts::endReason==ts::HostLost,"host loss restores");
    Setup();Check(!Start().code&&Hit()==1,"null-manager scene teardown setup");At<BYTE>(kSceneReadyRva)=0;At<uintptr_t>(0x716868)=At<uintptr_t>(0x2A17180)=0;TargetStasisTick(Context());Check(ts::lease.state==ts::Empty,"scene teardown with removed schedulers can restore source");
    Setup();Check(!Start().code&&Hit()==1,"active scheduler cleanup setup");At<uintptr_t>(ActorManager+32)=g_base+ActorTask;Check(!Stop().code&&ts::lease.state==ts::CleanupPending,"cleanup cannot edit running scheduler");
    At<uintptr_t>(ActorManager+32)=0;TargetStasisTick(Context());Check(ts::lease.state==ts::Empty,"quiescent scheduler permits delayed restore");
    Setup();for(unsigned i=0;i<1000;++i){TargetStasisTick(Context());TargetStasisSnapshot(Context());}Check(ts::testDeepScans==0&&ts::testCallbacks==0,"idle diagnostics never scan Actor/task lists or invoke native predicate");
    for(unsigned field:{88u,112u,120u,128u}){Setup();At<uintptr_t>(ActorTask+field)=g_base+ActorTask;Check(Start().code!=0&&!ts::testPins,"malformed/async/cyclic task rejects before pinning");}
    Setup();At<unsigned>(Enemy+2704)=0x80000000u;Check(Start().code!=0,"nonzero packed link decoding null rejects truncated Actor list");
    Setup();At<unsigned>(Enemy+2488)=0;Check(Start().code!=0,"uninitialized enemy rejected");
    Setup();At<int>(Status)=0;Check(Start().code!=0,"dead enemy rejected");
    Setup();At<unsigned>(Enemy+288)=0x80000;Check(Start().code!=0,"native retired flag rejected");
    Setup();At<BYTE>(0x3BAAD0)^=1;Check(Start().code!=0&&!ts::testPins,"original predicate byte mismatch rejects");
    Setup();double bad[8]={2};for(double value:{0.,31.,1.5,double(NAN),double(INFINITY)}){bad[0]=value;Check(Call(940,bad).code==2,"invalid durations rejected");}
    Setup();clockNow=ts::testNow=0xfffffff0;shared.hostHeartbeat=clockNow;Check(!Start(1).code&&Hit()==1,"tick wrap begins");Advance(1000);Check(ts::lease.state==ts::Empty&&ts::endReason==ts::Deadline,"tick wrap deadline correct");
    Setup();Check(!Start().code&&Hit()==1,"reset setup");TargetStasisReset(Context());Check(ts::lease.state==ts::Empty&&ts::endReason==ts::Reset&&ts::testPins==ts::testUnpins,"reset releases only owned route");
}
}
int main(){g_base=reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr,kImageSize,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));if(!g_base)return 2;Cases();
    VirtualFree(reinterpret_cast<void*>(g_base),0,MEM_RELEASE);printf("TargetStasisTests: %u checks, %u failures\n",checks,failures);return failures?1:0;}
