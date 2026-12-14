// Private synthetic image only. Copied original leaves/formation code execute
// in this process; no KH2 process, asset, save or Twitch connection is touched.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <new>
namespace { DWORD clockNow=100000;DWORD WINAPI TestClock(){return clockNow;} }
#define GetTickCount TestClock
#define KH2DEV_PAYLOAD_TESTS
#define KH2_COMMAND_CHALLENGE_TESTS
#define KH2_RUNTIME_RULES_TESTS
#define KH2_GUMMI_INPUT_TESTS
#define KH2_GUMMI_INPUT_ROUTER_TESTS
#include "../../src/KH2Trainer.Bridge/TrainerBridge.cpp"
#include "../../src/KH2Trainer.Bridge/GummiInputFeatures.inl"
#undef GetTickCount
namespace {
namespace gi=gummi_input;namespace rr=runtime_rules;namespace sr=runtime_rules::ship_rules;namespace mr=runtime_rules::mission_rules;
SharedState shared{};unsigned checks=0,failures=0;
constexpr uintptr_t Player=0x50000,State=Player+1392,Form=Player+1688,Pet0=0x60000,Pet1=0x62000;
constexpr uintptr_t Part0=0x64000,Part1=0x66000,Gun0=0x68000,Gun1=0x69000,Params=0xB0000;
constexpr uintptr_t Actor=0x100000,Status=0x102000,Descriptor=0x110000,Bar=0x112000;
constexpr uint64_t Bridge=0x9345678912345678ULL;
void Check(bool ok,const char* why){++checks;if(!ok){++failures;printf("FAIL %s\n",why);}}
uint32_t Encode(uintptr_t p){if(!p)return 0;const uintptr_t region=p&~uintptr_t(0x1ffffff);
    for(unsigned i=1;i<64;++i){auto& v=At<uintptr_t>(0x2B0D720+8*i);if(!v||v==region){v=region;return 0x80000000u|(i<<25)|uint32_t(p&0x1ffffff);}}abort();}
TrainerContext Context(){return MakeTrainerContext();}
void Matrix(uintptr_t rva){for(unsigned r=0;r<4;++r)for(unsigned c=0;c<4;++c)At<float>(rva+16*r+4*c)=r==c?1.f:0.f;}
template<class P,SIZE_T N>void CopyPins(const P(&pins)[N]){for(const auto& p:pins)memcpy(reinterpret_cast<void*>(g_base+p.rva),p.bytes,p.size);}
void Exec(uintptr_t rva,SIZE_T n){DWORD old=0;Check(VirtualProtect(reinterpret_cast<void*>(g_base+rva),n,PAGE_EXECUTE_READ,&old)!=FALSE,"private original instructions executable");}
void Setup(bool mission=false){
    DWORD old=0;Check(VirtualProtect(reinterpret_cast<void*>(g_base),kImageSize,PAGE_READWRITE,&old)!=FALSE,"private image writable for fresh setup");
    ZeroMemory(reinterpret_cast<void*>(g_base),kImageSize);ZeroMemory(&shared,sizeof(shared));g_shared=&shared;
    g_gameThread=GetCurrentThreadId();g_disabled=0;g_initialized=false;g_hostExpired=false;g_snapshotSchedule={};
    actor_lifetime::observerStatus=actor_lifetime::Fault;clockNow=100000;shared.hostHeartbeat=clockNow;
    rr::receipt={};sr::cache={};mr::cache={};sr::testRepair=nullptr;sr::testFormation=nullptr;
    sr::testContextReads=sr::testRepairCalls=sr::testFormationCalls=sr::testPartVisits=0;
    mr::testMemoryType=MEM_IMAGE;mr::testForeignAllocation=false;mr::testBeforeCas=nullptr;mr::testReads=mr::testWrites=0;
    command_challenge::bridge=Bridge;command_challenge::bridgeBase=g_base;command_challenge::randomAttempted=true;
    CopyPins(sr::repairPins);CopyPins(sr::formationPins);CopyPins(mr::kPins);
    if(mission){
        At<BYTE>(kSceneReadyRva)=1;At<uintptr_t>(kItemTableRva)=g_base+0x140000;
        At<BYTE>(0x9BA8D0)=1;At<int>(0x716884)=1;
        At<uintptr_t>(0x9BA920)=g_base+0x130000;At<uintptr_t>(0x716868)=g_base+0x131000;At<uintptr_t>(0x9BA888)=g_base+0x132000;
        At<uintptr_t>(0x2A105D0)=g_base+Actor;At<uintptr_t>(Actor+1472)=g_base+Status;At<unsigned>(Actor+1736)=0x1000080;
        At<int>(Status)=100;At<int>(Status+4)=120;At<int>(Status+608)=1;At<unsigned>(Status+616)=Encode(g_base+Actor);
        At<uintptr_t>(mission_features::kMission)=g_base+mission_features::kStorage;At<uintptr_t>(mission_features::kDescriptor)=g_base+Descriptor;
        At<unsigned>(mission_features::kStorage)=42;At<unsigned>(mission_features::kStorage+4)=1;
        At<uintptr_t>(mission_features::kStorage+8)=g_base+Descriptor;At<uintptr_t>(mission_features::kStorage+96)=g_base+Bar;
        At<int>(mission_features::kStorage+1072)=1;At<float>(mission_features::kStorage+1704)=1;
        mr::View v{};Check(Context().sceneReady&&Context().player==g_base+Actor&&mr::Read(Context(),v)&&mr::CodeReady(),"real field/mission admission fixture");
    }else{
        At<uintptr_t>(gummi::ModuleRva)=g_base+gummi::ModuleVtableRva;At<uintptr_t>(gummi::ModuleRva+8)=g_base+0x90000;
        At<int>(gummi::ModuleRva+36)=1;At<uintptr_t>(gummi::ModeListRva)=g_base+gummi::ModuleRva;
        At<uintptr_t>(gummi::HeapRva)=At<uintptr_t>(gummi::ModuleHeapRva)=g_base+0xA0000;
        At<uintptr_t>(gummi::SchedulerRva)=g_base+0x90000;At<int>(gummi::MissionPhaseRva)=8;
        At<uintptr_t>(gummi::PlayerRva)=g_base+Player;At<uintptr_t>(gummi::DescriptorRva)=g_base+gummi::DescriptorVtableRva;
        At<unsigned>(Player)=Encode(g_base+gummi::DescriptorRva);At<uintptr_t>(Player+1360)=g_base+State;
        At<uintptr_t>(State)=g_base+gummi::StateVtableRva;At<float>(State+8)=50;At<int>(State+12)=100;
        At<int>(Player+1496)=2;At<unsigned>(0x9A8788)=3;At<unsigned>(0x716C04)=1;
        At<uintptr_t>(0xAEF508)=g_base+Params;At<int>(Params+4)=1;At<float>(Params+8+88)=60;
        At<uintptr_t>(Player+1376)=g_base+Params+8;At<float>(Player+1524)=20;At<int>(State+76)=2;At<unsigned>(State+84)=2;
        At<uintptr_t>(Form)=g_base+sr::FormationVtable;At<uintptr_t>(Form+144)=g_base+Player;
        At<uintptr_t>(Player+1672)=At<uintptr_t>(Form+152)=g_base+Pet0;At<uintptr_t>(Player+1680)=At<uintptr_t>(Form+160)=g_base+Pet1;
        Matrix(Player+104);Matrix(0x729740+28);At<uintptr_t>(0x7303D0)=g_base+sr::FriendVtable;
        for(unsigned i=0;i<2;++i){const uintptr_t pet=i?Pet1:Pet0,part=i?Part1:Part0,gun=i?Gun1:Gun0;
            At<unsigned>(pet)=Encode(g_base+0x7303D0);At<unsigned>(pet+1080)=i;At<uintptr_t>(pet+1088)=g_base+gummi_mechanics::ShipVtable;
            At<uintptr_t>(pet+1288)=g_base+State;At<uintptr_t>(pet+1240)=g_base+part;At<int>(part+1224)=i?3:1;
            At<uintptr_t>(part+(i?1440:1448))=g_base+gun;At<uintptr_t>(gun+56)=g_base+part;At<BYTE>(gun+146)=64;At<unsigned>(gun+156)=0x12;}
        Exec(0x225DA0,sizeof(sr::pin_225DA0));
        for(const auto& p:sr::formationPins)if(p.rva<0x500000)Exec(p.rva,p.size);
        FlushInstructionCache(GetCurrentProcess(),reinterpret_cast<void*>(g_base),kImageSize);
        sr::RepairView r{};sr::FormationView f{};
        Check(!Context().sceneReady&&sr::ReadRepair(Context(),r)&&sr::ReadFormation(Context(),f)&&sr::Match(sr::repairPins)&&sr::Match(sr::formationPins),"real Gummi admission, parts and pins with no field player");
    }
}
unsigned inputCalls=0,followCalls=0,factoryCalls=0;bool noTransition=false,faultInput=false,foreignMasks=false,nested=false,factoryDuringInput=false;
uint64_t observedCurrent=0,observedRising=0;
void Patch(uintptr_t rva,const void* data,SIZE_T n){DWORD old=0,unused=0;VirtualProtect(reinterpret_cast<void*>(g_base+rva),n,PAGE_EXECUTE_READWRITE,&old);
    memcpy(reinterpret_cast<void*>(g_base+rva),data,n);VirtualProtect(reinterpret_cast<void*>(g_base+rva),n,old,&unused);FlushInstructionCache(GetCurrentProcess(),reinterpret_cast<void*>(g_base+rva),n);}
void __fastcall Follow(uintptr_t){++followCalls;}
uintptr_t __fastcall Factory(){++factoryCalls;return 0xFEED1234;}
uintptr_t __fastcall NativeInput(uintptr_t p){++inputCalls;observedCurrent=At<uint64_t>(gi::InputRva);observedRising=At<uint64_t>(gi::InputRva+8);
    if(nested&&gi::depth==1){gi::InputCallback(p);gi::FollowCallback(0);}
    if(!noTransition){
        if((observedRising&0x400)&&!(gi::Field<unsigned>(p,5132)&0x80)){
            gi::Field<unsigned>(p,5132)|=0xC0|0x4000;gi::Field<float>(p,1512)=gi::Field<float>(p,1508)=At<float>(Params+8+64);gi::FollowCallback(0);}
        const bool held=bool(observedCurrent&0x100)!=bool(At<unsigned>(0x9BA860)&1);auto& phase=gi::Field<int>(p,4944+16);
        if(held&&phase==1)phase=2;else if(!held&&phase==4)phase=5;
    }
    if(factoryDuringInput){gi::FactoryCallback();At<unsigned>(Player+5132)=0;At<float>(Player+1512)=0;At<float>(Player+1508)=0;}
    if(foreignMasks)At<uint64_t>(gi::InputRva)^=0x800000;
    if(faultInput)RaiseException(0xE1234567,0,0,nullptr);
    return 0x123456789ABCDEF0ULL;
}
float __fastcall Delta(){return 1.f;}
uintptr_t __fastcall NoBullets(uintptr_t){return 0;}
void Jump(uintptr_t rva,uintptr_t fn){BYTE b[]={0x48,0xB8,0,0,0,0,0,0,0,0,0xFF,0xE0};memcpy(b+2,&fn,8);Patch(rva,b,sizeof(b));Exec(rva,sizeof(b));}
void ResetRoutes(){
    Check(!gi::inFlight&&!gi::depth,"no callback or nested input escapes prior test");
    Check(gi::inputRouter.TestRemoveAfterJoin(),"joined input route cleanup");
    Check(gi::followRouter.TestRemoveAfterJoin(),"joined follow route cleanup");
    Check(gi::factoryRouter.TestRemoveAfterJoin(),"joined factory route cleanup");
    gi::inputRouter.~CallRouter();new(&gi::inputRouter)gummi_input_router::Router;
    gi::followRouter.~CallRouter();new(&gi::followRouter)gummi_input_router::FollowRouter;
    gi::factoryRouter.~CallRouter();new(&gi::factoryRouter)gummi_input_router::FactoryRouter;
}
void Fresh(){ResetRoutes();Setup();DWORD writableOld=0;
    Check(VirtualProtect(reinterpret_cast<void*>(g_base),kImageSize,PAGE_READWRITE,&writableOld)!=FALSE,"private image writable while copying additional original pins");
    CopyPins(gi::pins);for(const auto& pin:gi::pins)if(pin.rva<0x500000)Exec(pin.rva,pin.size);
    gi::lease={};gi::roll={};gi::cache={};gi::factoryEpoch=1;gi::endReason=gi::nullEffects=0;gi::cleanupScheduled=false;gi::cleanupAt=0;
    gi::testInput=NativeInput;gi::testFollow=Follow;gi::testFactory=Factory;gi::testBeforeBorrow=gi::testBeforeRestore=nullptr;
    gi::testReads=gi::testPinChecks=gi::testBorrowCalls=gi::testRestoreCalls=0;gi::testMemoryType=MEM_IMAGE;gi::testForeignAllocation=false;gi::testCpu=true;
    inputCalls=followCalls=factoryCalls=0;noTransition=faultInput=foreignMasks=nested=factoryDuringInput=false;
    At<uintptr_t>(Player+1384)=g_base+gi::InputRva;At<unsigned>(gi::InputRva+80)=0;At<uint64_t>(gi::InputRva)=0;At<uint64_t>(gi::InputRva+8)=0;
    At<float>(Params+8+64)=30;At<float>(Params+8+68)=45;At<float>(Params+8+72)=90;At<float>(Player+1512)=0;
    At<uintptr_t>(Player+1160)=g_base+gummi_mechanics::ShipVtable;At<uintptr_t>(Player+1360)=g_base+State;
    At<uintptr_t>(Player+4944)=g_base+gummi_mechanics::DrainVtable;At<uintptr_t>(Player+4952)=g_base+Player+1160;
    At<int>(Player+4960)=1;At<int>(Player+4968)=-1;At<int>(0x5B60C8)=10;At<int>(0x5B60CC)=30;At<int>(0x5B60D0)=100;
    Jump(0x154430,reinterpret_cast<uintptr_t>(Delta));Jump(0x21E880,reinterpret_cast<uintptr_t>(NoBullets));
    gi::View v{};Check(gi::Read(Context(),v)&&gi::DrainReady(v)&&gi::RollReady(v)&&gi::CodeReady(),"shipping input admission with exact static record and original pins");
}
TrainerResult Call(unsigned slot,const double a[8]){TrainerResult r{};Check(GummiInputHandle(Context(),slot,a,r),"input command handled");return r;}
TrainerResult Drain(double duration=3,uint64_t owner=0){double a[8]={duration,double(uint32_t(owner)),double(uint32_t(owner>>32)),owner?double(uint32_t(Bridge&0xffffffffULL)):0,owner?double(uint32_t(Bridge>>32)):0};return Call(960,a);}
TrainerResult Stop(uint64_t owner=0){double a[8]={double(uint32_t(owner)),double(uint32_t(owner>>32)),owner?double(uint32_t(Bridge&0xffffffffULL)):0,owner?double(uint32_t(Bridge>>32)):0};return Call(961,a);}
TrainerResult Roll(unsigned nonce=0){double a[8]={double(nonce)};return Call(962,a);}
void Wire(unsigned command,const double a[8]){shared.commandId=command;shared.commandIssuedAt=clockNow;memcpy(shared.arguments,a,sizeof(shared.arguments));++shared.requestSequence;
    TrainerFrame();Check(shared.responseSequence==shared.requestSequence,"TrainerFrame acknowledges exact input request");}
bool Valid(unsigned slot){return(shared.validValues[slot/64]&(uint64_t(1)<<(slot%64)))!=0;}
void Snap(){ZeroMemory(shared.validValues,sizeof(shared.validValues));GummiInputSnapshot(Context());}
void NativeDrainUpdate(){reinterpret_cast<void(__fastcall*)(uintptr_t)>(g_base+0x2313E0)(g_base+Player+4944);}
void Frame(){Check(gi::InputCallback(g_base+Player)==0x123456789ABCDEF0ULL,"native input return preserved exactly");NativeDrainUpdate();clockNow+=17;shared.hostHeartbeat=clockNow;GummiInputTick(Context());}
void StartAndHold(){Check(Drain().code==0&&gi::lease.state==1,"manual Drain accepted as preparing");
    for(unsigned i=0;i<40&&gi::lease.state==1;++i)Frame();
    Check(gi::lease.state==2&&At<int>(Player+4960)==4&&gi::lease.held>0,"real original30-tick Drain update reaches absorption before lease confirmation");}
void MainContracts(){Fresh();Snap();Check(shared.values[964]==3&&shared.values[965]==0&&shared.values[972]==0&&shared.values[980]==1,"idle input snapshot valid and held-count zero");
    double args[8]={2};Wire(1960,args);Check(shared.resultCode==0&&gi::lease.state==1&&gi::lease.held==0,"1960 arms preparing without fabricated absorption");
    const auto requested=gi::lease.requested;Wire(1960,args);Check(gi::lease.requested==requested,"same manual Drain request does not restart preparation");
    for(unsigned i=0;i<40&&gi::lease.state==1;++i)Frame();Check(gi::lease.state==2&&gi::lease.held>0,"natural absorption confirms armed manual request");
    Check(At<uint64_t>(gi::InputRva)==0&&At<uint64_t>(gi::InputRva+8)==0,"every normal callback restores borrowed mapped input");
    Snap();Check(shared.values[965]==2&&shared.values[966]>0&&shared.values[966]<=2&&shared.values[972]>0,"confirmed snapshot exposes positive held count and duration");
    clockNow=gi::lease.expires;shared.hostHeartbeat=clockNow;GummiInputTick(Context());Snap();
    Check(!gi::lease.state&&!gi::PendingHooks()&&gi::endReason==gi::Deadline&&shared.values[972]==0,"deadline removes owner and all routers; idle held count clears");
    At<int>(Player+4960)=4;gi::InputCallback(g_base+Player);Check(At<int>(Player+4960)==5,"normal physical release governs native discharge after expiry");
    Fresh();At<unsigned>(0x9BA860)=1;At<uint64_t>(gi::InputRva)=0x100;StartAndHold();
    Check(!(observedCurrent&0x100)&&At<uint64_t>(gi::InputRva)==0x100,"native inverted setting respected without changing the option");
    Check(Stop().code==0&&!gi::lease.state,"matching manual stop releases owned hold");
    Fresh();const uint64_t owner=0xFEDCBA9876543210ULL;Check(Drain(3,owner).code==0,"unsigned64 owner accepted with exact bridge");
    Check(Stop().code==0&&gi::lease.owner==owner,"manual stop cannot terminate Twitch owner");Check(Stop(owner+1).code==0&&gi::lease.owner==owner,"foreign owner stop has no effect");
    Check(Stop(owner).code==0&&!gi::lease.state,"matching64-bit owner stops preparing lease");
    Fresh();double rollArgs[8]={123};Wire(1962,rollArgs);Check(shared.resultCode==0&&gi::roll.pending&&gi::roll.outcome==1,"1962 queues typed accepted roll receipt");
    gi::InputCallback(g_base+Player);Check(gi::roll.outcome==2&&!gi::roll.pending&&gi::roll.before==0&&gi::roll.after==30,"Completed requires observed fresh native roll transition");
    Check(gi::nullEffects==1&&!followCalls&&inputCalls==1,"only owned roll skips null optional follow while original input runs once");
    Check(!At<uint64_t>(gi::InputRva+8),"roll rising edge restored immediately");
    const auto serial=gi::roll.serial;Check(Roll(123).code==0&&gi::roll.serial==serial&&!gi::roll.pending,"same completed nonce never replays a roll");GummiInputTick(Context());
    Snap();Check(shared.values[973]==serial&&shared.values[974]==2&&shared.values[975]==123&&shared.values[978]==1&&shared.values[979]==0,"typed roll receipt snapshot");
    Fresh();rollArgs[0]=456;Wire(1962,rollArgs);double cancel[8]={456,0};Wire(1963,cancel);
    Check(shared.resultCode==0&&!gi::roll.pending&&gi::roll.outcome==3&&!gi::PendingHooks(),"nonce cancellation can precede unknown serial acknowledgement");
    Fresh();Roll(9);double foreign[8]={8,0};Call(963,foreign);Check(gi::roll.pending,"foreign cancel preserves pending roll");
    clockNow+=2000;shared.hostHeartbeat=clockNow;GummiInputTick(Context());Check(gi::roll.outcome==5&&!gi::roll.pending,"unconsumed roll expires at2seconds");
    Fresh();Drain();clockNow+=5000;shared.hostHeartbeat=clockNow;GummiInputTick(Context());Check(!gi::lease.state&&gi::endReason==gi::PrepareTimeout,"unconfirmed Drain preparation expires at5seconds");
}
void SceneBeforeBorrow(){gi::FactoryCallback();}
void ForeignRollBeforeBorrow(){At<unsigned>(Player+5132)|=0x80;At<float>(Player+1512)=At<float>(Player+1508)=30;noTransition=true;}
void BridgeBeforeBorrow(){++command_challenge::bridge;}
void RestoreForeign(){At<uint64_t>(gi::InputRva+8)^=0x200000;}
void FaultAtBorrow(){RaiseException(0xE1234567,0,0,nullptr);}
bool FaultCallback(){__try{gi::InputCallback(g_base+Player);}__except(GetExceptionCode()==0xE1234567?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){return true;}return false;}
void LifecycleAndFaults(){Fresh();Drain(3,71);const auto epoch=gi::Epoch();Check(gi::FactoryCallback()==0xFEED1234&&factoryCalls==1&&gi::Epoch()==epoch+1,"factory observer calls original once and advances generation before return");
    Check(gi::lease.state==3&&gi::endReason==gi::ContextChanged,"preparing lease ends before any same-address new player can bind");
    gi::InputCallback(g_base+Player);Check(At<int>(Player+4960)==1&&!At<uint64_t>(gi::InputRva),"same pointer/metadata after factory never reactivates old Drain");GummiInputTick(Context());Check(!gi::lease.state,"factory termination cleans routes");
    Fresh();Roll(10);Drain();gi::testBeforeBorrow=SceneBeforeBorrow;gi::InputCallback(g_base+Player);
    Check(factoryCalls==1&&gi::roll.outcome==4&&!gi::roll.pending&&gi::lease.state==3&&!At<uint64_t>(gi::InputRva+8),"factory between snapshot and CAS prevents both publications");
    Fresh();Roll(1001);factoryDuringInput=true;gi::InputCallback(g_base+Player);
    Check(factoryCalls==1&&gi::roll.outcome==4&&At<uint64_t>(gi::InputRva+8)==0x400,"known factory handoff cannot restore old input even when new publication equals ours");
    Fresh();Roll(1002);gi::testBeforeBorrow=ForeignRollBeforeBorrow;gi::InputCallback(g_base+Player);
    Check(gi::roll.outcome==3&&!(observedRising&0x400),"intervening already-active roll is rejected immediately before CAS and cannot falsely complete");
    Fresh();Roll(1003);Drain();++command_challenge::bridge;gi::InputCallback(g_base+Player);
    Check(gi::roll.outcome==4&&gi::lease.state==3&&!(observedRising&0x400)&&!(observedCurrent&0x100),"bridge switch before Tick cannot publish either old owner's input");
    Fresh();Roll(1004);gi::testBeforeBorrow=BridgeBeforeBorrow;gi::InputCallback(g_base+Player);
    Check(gi::roll.outcome==4&&!(observedRising&0x400),"bridge replacement in pre-CAS interval prevents publication");
    Fresh();Roll(11);foreignMasks=true;gi::InputCallback(g_base+Player);
    Check(gi::roll.outcome==3&&(At<uint64_t>(gi::InputRva)&0x800000)&&At<uint64_t>(gi::InputRva+8)==0x400,"foreign intervening masks are not rolled back; receipt stays uncertain");
    Fresh();Roll(12);faultInput=true;Check(FaultCallback()&&gi::roll.outcome==3&&!At<uint64_t>(gi::InputRva+8)&&!gi::ownRollScope&&!gi::depth,"original SEH propagates after immediate input restore and terminal receipt");
    Fresh();Roll(13);gi::testBeforeBorrow=FaultAtBorrow;Check(gi::InputCallback(g_base+Player)==0x123456789ABCDEF0ULL&&inputCalls==1&&!At<uint64_t>(gi::InputRva+8)&&gi::roll.outcome==3,"trainer preflight fault still calls native once without input mutation");
    Fresh();Roll(14);noTransition=true;gi::InputCallback(g_base+Player);Check(gi::roll.outcome==3&&!gi::roll.pending,"no native transition cannot fulfill roll");
    Fresh();Roll(15);nested=true;gi::InputCallback(g_base+Player);
    Check(inputCalls==2&&gi::testBorrowCalls==1&&!gi::ownRollScope&&!gi::depth,"nested callback does not double-borrow or leak owned follow scope");
    Fresh();gi::FollowCallback(0);Check(followCalls==1&&!gi::nullEffects,"natural null follow is never silently replaced outside own roll scope");
    gi::testFollow=nullptr;const uintptr_t effect=g_base+0x120000;gi::FollowCallback(effect);
    Check(gi::Field<unsigned>(effect,12)==0x80000&&gi::Field<uintptr_t>(effect,72)==g_base+0xAEA120&&gi::Field<int>(effect,80)==2,"nonnull original follow instructions execute normally");
    Fresh();Drain();gi::inputRouter.testProtectFail=gi::inputRouter.testProtectCalls;Check(Stop().code==3&&gi::lease.state==3,"temporary restoration failure preserves cleanup ownership");
    const auto calls=gi::inputRouter.testProtectCalls;GummiInputTick(Context());Check(gi::inputRouter.testProtectCalls==calls,"cleanup pending has bounded retry delay");
    gi::inputRouter.testProtectFail=-1;clockNow+=1000;shared.hostHeartbeat=clockNow;GummiInputTick(Context());Check(!gi::lease.state&&!gi::PendingHooks(),"cleanup retries after1second and releases exact owner");
    Fresh();Drain();At<unsigned>(gi::InputRva+80)=1;gi::InputCallback(g_base+Player);At<unsigned>(gi::InputRva+80)=0;
    Check(gi::lease.state==3&&!gi::lease.held,"observed input disable ends lease even if restored before next Tick");
    Fresh();Drain();At<unsigned>(0x9BA860)=1;gi::InputCallback(g_base+Player);Check(gi::lease.state==3,"input-option handoff terminates policy instead of adapting silently");
    Fresh();Drain();At<int>(gummi::MissionPhaseRva)=14;GummiInputTick(Context());At<int>(gummi::MissionPhaseRva)=8;gi::InputCallback(g_base+Player);
    Check(!gi::lease.state&&!At<uint64_t>(gi::InputRva),"scene end does not reacquire when normal phase returns");
    Fresh();Drain();shared.hostHeartbeat=clockNow-5001;GummiInputTick(Context());Check(!gi::lease.state,"host expiry removes pending native input policy");
}
void ForeignFirst(uintptr_t p){*reinterpret_cast<BYTE*>(p)=0xcc;}
void GuardsAndPins(){Fresh();
    for(double duration:{0.,31.,-1.,double(NAN),double(INFINITY)})Check(Drain(duration).code!=0&&!gi::lease.state,"invalid Drain duration rejected");
    double a[8]={2,1,0,0,0};Check(Call(960,a).code!=0&&!gi::lease.state,"nonzero owner requires exact bridge");
    a[1]=0;a[3]=1;Check(Call(960,a).code!=0,"manual request cannot supply arbitrary bridge");
    a[3]=0;a[7]=1;Check(Call(960,a).code!=0,"trailing arguments rejected");
    for(double n:{-1.,.5,4294967296.,double(NAN)}){double x[8]={n};Check(Call(962,x).code!=0&&!gi::roll.pending,"roll nonce must be uint32");}
    At<uintptr_t>(Player+1384)=g_base+gi::InputRva+104;Check(Drain().code!=0&&Roll().code!=0,"record1 cannot impersonate bound input0");At<uintptr_t>(Player+1384)=g_base+gi::InputRva;
    for(unsigned flags:{1u,2u,3u}){At<unsigned>(gi::InputRva+80)=flags;Check(Drain().code!=0&&Roll().code!=0,"disabled or resynchronizing input rejected");}At<unsigned>(gi::InputRva+80)=0;
    At<int>(Player+4960)=0;Check(Drain().code!=0,"uninstalled Drain rejected");At<int>(Player+4960)=4;Check(Drain().code!=0,"already absorbing manual Drain is not attributed to a new reward");At<int>(Player+4960)=1;
    At<uint64_t>(gi::InputRva)=0x100;Check(Drain().code!=0,"already held physical Drain start is not a new request");At<uint64_t>(gi::InputRva)=0;
    At<uint64_t>(gi::InputRva+8)=0x400;Check(Roll().code!=0,"existing physical roll edge not attributed to trainer");At<uint64_t>(gi::InputRva+8)=0;
    At<unsigned>(Player+5132)=0x80;Check(Roll().code!=0,"active roll cannot restart");At<unsigned>(Player+5132)=0;
    for(float x:{0.f,-1.f,36001.f,float(NAN),float(INFINITY)}){At<float>(Params+72)=x;Check(Roll().code!=0,"invalid loaded roll duration rejected");}At<float>(Params+72)=30;
    gi::testCpu=false;Check(Drain().code!=0&&Roll().code!=0,"CAS128 availability required");gi::testCpu=true;
    gi::testMemoryType=MEM_PRIVATE;Check(Drain().code!=0,"production input record requires image allocation");gi::testMemoryType=MEM_IMAGE;
    gi::testForeignAllocation=true;Check(Roll().code!=0,"foreign image allocation denied");gi::testForeignAllocation=false;
    for(const auto& pin:gi::pins){const uintptr_t rva=pin.rva+pin.size-1;BYTE original=At<BYTE>(rva),badByte=original^1;Patch(rva,&badByte,1);
        Check(Drain().code!=0&&Roll().code!=0&&!gi::lease.state&&!gi::roll.pending,"every original code/data pin is enforced before mutation");Patch(rva,&original,1);}
    gi::inputRouter.testBeforeCas=ForeignFirst;Check(Roll(501).code!=0&&!gi::roll.pending&&!gi::factoryRouter.Pending()&&!gi::followRouter.Pending()&&At<BYTE>(0x1FD26C)==0xcc,"partial install rolls back factory/follow and preserves foreign first INT3");
    gi::inputRouter.testBeforeCas=nullptr;const BYTE call=0xe8;Patch(0x1FD26C,&call,1);
    Check(Roll(502).code==0,"new request works after foreign byte independently restored");
}
void Cached(){Fresh();Snap();const auto reads=gi::testReads,pins=gi::testPinChecks;
    for(unsigned i=0;i<1000;++i){GummiInputTick(Context());Snap();}
    Check(gi::testReads==reads&&gi::testPinChecks==pins&&!inputCalls&&!gi::PendingHooks(),"1000 idle ticks/snapshots do not repeat full validation or install hooks");
    clockNow+=499;Snap();Check(gi::testReads==reads,"cache valid for499ms");clockNow++;Snap();Check(gi::testReads==reads+1,"full readiness refresh at500ms");
    At<unsigned>(gi::InputRva+80)=1;Snap();Check(shared.values[964]==0&&shared.values[980]==0,"input disable invalidates readiness immediately");
    At<unsigned>(gi::InputRva+80)=0;Snap();At<uintptr_t>(Player+1384)=0;Snap();Check(shared.values[964]==0,"input owner handoff invalidates cache");
    Fresh();Roll(601);gi::InputCallback(g_base+Player);GummiInputTick(Context());++command_challenge::bridge;Snap();
    Check(gi::roll.serial==0&&!gi::nullEffects&&shared.values[973]==0&&shared.values[981]==0,"new bridge clears former receipt and optional-effect counter");
    for(unsigned s=960;s<=981;++s){GummiInputCapabilities();Check(shared.supportedCapabilities[s/64]&(uint64_t(1)<<(s%64)),"each shipping input slot advertised");}
}
LONG FixtureFault(EXCEPTION_POINTERS* info){printf("Fixture exception0x%08lX at+0x%llX\n",info->ExceptionRecord->ExceptionCode,
    static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(info->ExceptionRecord->ExceptionAddress)-g_base));return EXCEPTION_EXECUTE_HANDLER;}
}
int main(){setvbuf(stdout,nullptr,_IONBF,0);g_base=reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr,kImageSize,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));if(!g_base)return 2;
    __try{printf("Contracts\n");MainContracts();printf("Lifecycle\n");LifecycleAndFaults();printf("Guards\n");GuardsAndPins();printf("Cached\n");Cached();ResetRoutes();}
    __except(FixtureFault(GetExceptionInformation())){++failures;}
    VirtualFree(reinterpret_cast<void*>(g_base),0,MEM_RELEASE);printf("GummiInputTests: %u checks, %u failures\n",checks,failures);return failures?1:0;}
