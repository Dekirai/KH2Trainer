// Private synthetic image and copied original cadence function; no game process.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
namespace {DWORD clockNow=100000;DWORD WINAPI Clock(){return clockNow;}}
#define GetTickCount Clock
#define KH2DEV_PAYLOAD_TESTS
#define KH2_COMMAND_CHALLENGE_TESTS
#define KH2_LASER_BARRAGE_TESTS
#define KH2_GUMMI_INPUT_ROUTER_TESTS
#define KH2_ACTOR_LIFETIME_TESTS
#include "../../src/KH2Trainer.Bridge/TrainerBridge.cpp"
#undef GetTickCount
namespace {
namespace lb=laser_barrage;SharedState shared{};unsigned checks=0,failures=0,paceCalls=0,freeCalls=0,aimCalls=0;
constexpr uintptr_t Player=0x100000,Boss=0x104000,Partner=0x108000,Heap=0x120000,Manager=0x130000,Task=0x138000;
constexpr uintptr_t Controller=0x180000,Matrix=0x190000,Records=0x1B0000,Objects=0x300000;
constexpr uintptr_t Status=0x2A17290,Bar=mechanics_attack_table::Arena+0x100,Table=Bar+0x100;
constexpr uint64_t Owner=0x9876543212345678ULL,Bridge=0xABCDEF0123456789ULL;
void Check(bool okay,const char* why){++checks;if(!okay){++failures;printf("FAIL %s\n",why);}}
uint32_t Encode(uintptr_t p){if(!p)return 0;const uintptr_t region=p&~uintptr_t(0x1ffffff);for(unsigned i=1;i<64;++i){auto& r=At<uintptr_t>(0x2B0D720+8*i);if(!r||r==region){r=region;return 0x80000000u|(i<<25)|uint32_t(p&0x1ffffff);}}abort();}
TrainerContext Context(){return MakeTrainerContext();}
uint16_t& Power(){return At<uint16_t>(Table+8+1650*48+6);}
void HeapBlock(uintptr_t p,SIZE_T bytes){const unsigned extent=unsigned((bytes+48+15)&~SIZE_T(15));At<unsigned>(p-16)=extent;At<uintptr_t>(p-8)=g_base+Heap;}
uintptr_t __fastcall Pace(uintptr_t p){++paceCalls;At<float>(Controller+3592)=fmaxf(0,At<float>(Controller+3592)-.1f);return p+123;}
uintptr_t __fastcall Free(uintptr_t p){++freeCalls;return p+456;}
void Setup(){DWORD old=0;Check(VirtualProtect(reinterpret_cast<void*>(g_base),kImageSize,PAGE_READWRITE,&old)!=FALSE,"private image writable");
    ZeroMemory(reinterpret_cast<void*>(g_base),kImageSize);ZeroMemory(&shared,sizeof(shared));g_shared=&shared;g_gameThread=GetCurrentThreadId();g_disabled=0;
    g_initialized=false;g_hostExpired=false;g_snapshotSchedule={};clockNow=100000;shared.hostHeartbeat=clockNow;
    command_challenge::bridge=Bridge;command_challenge::bridgeBase=g_base;command_challenge::randomAttempted=true;
    actor_lifetime::observerStatus=actor_lifetime::Fault;lb::leases[0]={};lb::leases[1]={};lb::lastReason[0]=lb::lastReason[1]=lb::None;
    lb::nextGeneration=lb::controllerEpoch=lb::callbackSerial=0;lb::retiredOwner[0]=lb::retiredOwner[1]=lb::retiredBridge[0]=lb::retiredBridge[1]=0;
    lb::lastAudit=0;lb::callbackDepth=0;lb::testIdentity=lb::testScene=lb::testGenerations=lb::testInstall=lb::testRestore=true;
    lb::testRealResolver=false;
    lb::testHooks[0]=lb::testHooks[1]=false;lb::testGeneration[0]=11;lb::testGeneration[1]=12;lb::testGeneration[2]=13;
    lb::testTaskScans=lb::testArrayScans=lb::testTableScans=lb::testPinChecks=lb::testCasCalls=lb::testUnpins=0;
    lb::testBeforeCas=lb::testAfterWrite=nullptr;lb::testPace=Pace;lb::testFree=Free;paceCalls=freeCalls=aimCalls=0;
    At<BYTE>(kSceneReadyRva)=1;At<uintptr_t>(kItemTableRva)=g_base+0x320000;At<BYTE>(0x9BA8D0)=1;At<int>(0x716884)=1;
    At<uintptr_t>(0x9BA920)=g_base+Heap;At<uintptr_t>(0x716868)=g_base+Manager;At<uintptr_t>(0x9BA888)=g_base+0x132000;
    At<uintptr_t>(Heap)=g_base+0x5B2BB0;At<uintptr_t>(Heap+64)=g_base+Heap+128;At<uintptr_t>(Heap+72)=g_base+0x2F0000;
    At<uintptr_t>(Manager+16)=At<uintptr_t>(Manager+24)=g_base+Task;At<uintptr_t>(Task)=g_base+0x5383F0;At<uintptr_t>(Task+88)=g_base+Manager;
    At<unsigned>(Task+96)=1;At<int>(Task+100)=20500;At<uintptr_t>(Task+104)=g_base+0x538620;
    At<uintptr_t>(0x2A105D0)=g_base+Player;At<uintptr_t>(0x2A239B0)=g_base+Partner;At<uintptr_t>(0x2A171C8)=g_base+Player;
    const uintptr_t actors[]={Player,Boss,Partner};for(unsigned i=0;i<3;++i){const uintptr_t a=actors[i],s=Status+632*i;
        At<unsigned>(a+4)=Encode(g_base+a);At<uintptr_t>(a+1472)=g_base+s;At<unsigned>(a+1736)=i?0x12:0x1000080;
        At<unsigned>(a+2488)=0x81;At<unsigned>(a+2704)=i<2?Encode(g_base+actors[i+1]):0;
        At<int>(s)=100;At<int>(s+4)=120;At<int>(s+608)=1;At<int>(s+612)=int(i)+10;At<unsigned>(s+616)=Encode(g_base+a);}
    At<int>(0x2A23950)=77;for(unsigned i=0;i<77;++i)At<int>(0x2A23810+4*i)=int(i)+3;
    At<uintptr_t>(0x2A25030)=g_base+Objects;At<unsigned>(Objects)=3;At<unsigned>(Objects+4)=2;
    memcpy(reinterpret_cast<void*>(g_base+Objects+8),laser_barrage_pins::Object0,96);memcpy(reinterpret_cast<void*>(g_base+Objects+104),laser_barrage_pins::Object1,96);
    At<unsigned>(Boss+8)=Encode(g_base+Objects+8);
    At<uintptr_t>(lb::Global)=g_base+Controller;At<int>(Controller+3520)=4;At<uintptr_t>(Controller+3528)=g_base+Matrix;
    At<uintptr_t>(Controller+3536)=g_base+Records;At<int>(Controller+3544)=405;At<uintptr_t>(Controller+3552)=g_base+Boss;
    At<float>(Controller+3592)=1;At<float>(Controller+3596)=10;At<float>(Controller+3608)=10;At<float>(Controller+3612)=10;At<int>(Controller+3620)=1;
    At<float>(0x717480)=1;At<float>(0x623C84)=.04f;At<float>(0x623C88)=.15f;At<float>(0x623A08)=.5f; // Original constants are copied below from pins only when needed.
    HeapBlock(Controller,3624);HeapBlock(Matrix,405*64);HeapBlock(Records,405*44);
    for(unsigned i=0;i<405;++i){At<int>(Records+44*i+32)=int(i);At<int>(Records+44*i+36)=2;At<float>(Matrix+64*i+60)=1;}
    At<uintptr_t>(mechanics_attack_table::BarGlobal)=g_base+Bar;At<uintptr_t>(mechanics_attack_table::TableGlobal)=g_base+Table;
    At<unsigned>(Bar-16)=0x20000;At<unsigned>(Bar-12)=0x23234141;At<unsigned>(Bar-8)=1;At<unsigned>(Bar)=0x01524142;
    At<int>(Bar+4)=1;At<unsigned>(Bar+8)=Encode(g_base+Bar);At<uint16_t>(Bar+16)=2;At<unsigned>(Bar+20)=mechanics_attack_table::Tag;
    At<unsigned>(Bar+24)=Encode(g_base+Table);At<unsigned>(Bar+28)=8+2713*48;At<unsigned>(Table)=6;At<unsigned>(Table+4)=2713;
    for(unsigned i=0;i<2713;++i)At<unsigned>(Table+8+48*i)=i<1650?i*256:0x4770000+(i-1650)*256;
    memcpy(reinterpret_cast<void*>(g_base+Table+8+1650*48),laser_barrage_pins::AttackRow,48);
    for(const auto& p:laser_barrage_pins::Pins)memcpy(reinterpret_cast<void*>(g_base+p.rva),p.bytes,p.size);
    for(const auto& p:mechanics_attack_pins::Pins)memcpy(reinterpret_cast<void*>(g_base+p.rva),p.bytes,p.size);
    bool rx=true;for(const auto& p:laser_barrage_pins::Pins)rx&=VirtualProtect(reinterpret_cast<void*>(g_base+p.rva),p.size,PAGE_EXECUTE_READ,&old)!=FALSE;
    for(const auto& p:mechanics_attack_pins::Pins)rx&=VirtualProtect(reinterpret_cast<void*>(g_base+p.rva),p.size,PAGE_EXECUTE_READ,&old)!=FALSE;
    Check(rx,"copied original pins are executable readonly");FlushInstructionCache(GetCurrentProcess(),reinterpret_cast<void*>(g_base),kImageSize);
    lb::View v{};mechanics_attack_table::Span t{};Check(lb::ReadView(Context(),v,true)&&lb::Table(t,true)&&lb::CodeReady(),"real list, heap, array, object, table admission with original pins");
}
// Fake installation still changes only the two opcode bytes on their RX pages.
void HookPages(bool writable){DWORD old=0;VirtualProtect(reinterpret_cast<void*>(g_base+lb::PaceSite),1,writable?PAGE_EXECUTE_READWRITE:PAGE_EXECUTE_READ,&old);}
void OwnerWords(double* a,uint64_t owner,uint64_t bridge){a[0]=uint32_t(owner);a[1]=uint32_t(owner>>32);a[2]=uint32_t(bridge);a[3]=uint32_t(bridge>>32);}
TrainerResult Start(unsigned k,double value,double duration=20,uint64_t owner=0,uint64_t bridge=0){double a[8]={value,duration};OwnerWords(a+2,owner,bridge);TrainerResult r{};
    HookPages(true);Check(LaserBarrageHandle(Context(),k?993:982,a,r),"start production handler owns slot");HookPages(false);return r;}
TrainerResult Stop(unsigned k,uint64_t owner=0,uint64_t bridge=0){double a[8]{};OwnerWords(a,owner,bridge);TrainerResult r{};
    HookPages(true);Check(LaserBarrageHandle(Context(),k?994:983,a,r),"stop production handler owns slot");HookPages(false);return r;}
void Tick(){HookPages(true);LaserBarrageTick(Context());HookPages(false);}
void Reset(){HookPages(true);LaserBarrageReset(Context());HookPages(false);}
void Snap(){ZeroMemory(shared.validValues,sizeof(shared.validValues));LaserBarrageSnapshot(Context());}
uintptr_t Call(){return lb::PaceCallback(g_base+Controller);}
void Mutate(unsigned k){if(k)Power()=17;else At<float>(Controller+3592)=3;}
void BridgeChange(unsigned){++command_challenge::bridge;}
void RoomChange(unsigned){++At<BYTE>(0x717008);}
void ChangePlayerStatus(unsigned){++At<int>(Status+612);}
void OverlapControllerAndMatrix(unsigned){At<unsigned>(Controller-16)=unsigned(Matrix-Controller+16);}
void Throw(unsigned){RaiseException(0xE1234567,0,0,nullptr);}
bool CatchStart(unsigned k){__try{Start(k,k?10:200,20,Owner,Bridge);}__except(GetExceptionCode()==0xE1234567?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){return true;}return false;}
uintptr_t __fastcall ThrowPace(uintptr_t){++paceCalls;RaiseException(0xE1234567,0,0,nullptr);return 0;}
bool CatchCall(){__try{Call();}__except(GetExceptionCode()==0xE1234567?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){return true;}return false;}
void Wire(unsigned id,const double a[8]){shared.commandId=id;shared.commandIssuedAt=clockNow;memcpy(shared.arguments,a,sizeof(shared.arguments));++shared.requestSequence;
    HookPages(true);TrainerFrame();HookPages(false);Check(shared.responseSequence==shared.requestSequence,"actual TrainerFrame response sequence");}
void Lifecycle(){
    Setup();Snap();Check(shared.values[984]==0&&shared.values[985]==1&&shared.values[996]==1&&shared.values[1006]==4,"idle readiness and genuine primary phase");
    double a[8]={200,20};OwnerWords(a+2,Owner,Bridge);Wire(1982,a);Check(shared.resultCode==0&&lb::leases[0].state==lb::Pending,"wire pacing starts pending, never falsely delivered");
    Snap();Check(shared.values[986]==0&&shared.values[987]==uint32_t(Owner&0xffffffffULL)&&shared.values[989]!=0,"pending owner and generation retained without active countdown");
    Check(Call()==g_base+Controller+123&&paceCalls==1&&lb::leases[0].state==lb::Active&&fabsf(At<float>(Controller+3592)-.4f)<.0001,"one original callback after actual .5 credit reduction confirms active");
    Snap();Check(shared.values[984]==2&&shared.values[986]==20&&shared.values[992]==200,"confirmed pacing snapshot reports coefficient and lifetime");
    const auto generation=lb::leases[0].generation;clockNow+=100;Check(Start(0,200,20,Owner,Bridge).code==0&&lb::leases[0].generation==generation&&lb::leases[0].started==100000,"idempotent retry does not renew duration");
    Check(Stop(0).code==0&&Stop(0,Owner+1,Bridge).code==0&&Stop(0,Owner,Bridge+1).code==0&&lb::leases[0].state==lb::Active,"foreign and manual stops preserve Twitch owner");
    Check(Start(1,10,20,Owner+1,Bridge).code==0&&Power()==10&&lb::leases[1].state==lb::Active,"independent damage lease coexists and changes exact power row");
    Snap();Check(shared.values[995]==2&&shared.values[1003]==10&&shared.values[1004]==uint32_t(Bridge&0xffffffffULL)&&shared.values[1005]==uint32_t(Bridge>>32),"two complete independent snapshots share bridge identity");
    Stop(0,Owner,Bridge);Check(lb::leases[0].state==lb::Idle&&lb::testHooks[1]&&Power()==10,"pace release keeps shared lifetime observer for damage owner");
    Stop(1,Owner+1,Bridge);Check(lb::leases[1].state==lb::Idle&&!lb::testHooks[1]&&Power()==25,"final owner restores original coefficient and lifetime hook");
    Snap();Check(shared.values[987]==0&&shared.values[989]==0&&shared.values[992]==0&&shared.values[1003]==0&&shared.values[991]==lb::Stopped,"idle clears metadata but retains final reason");
    Check(Start(0,200,20,Owner,Bridge).code!=0,"retired token is not resurrected");
    Setup();Start(0,200,1);Call();clockNow+=1000;Tick();Check(lb::leases[0].state==lb::Idle&&lb::lastReason[0]==lb::Expired,"active pacing TTL ends and releases hook");
    Setup();Start(1,0,0);clockNow+=500000;shared.hostHeartbeat=clockNow;Tick();Check(lb::leases[1].state==lb::Active&&Power()==0,"manual zero duration is unlimited, zero power is a real change");Reset();Check(Power()==25&&lb::leases[1].state==lb::Idle,"ResetAll restores original power");
    Setup();Start(0,200);At<float>(Controller+3592)=0;Call();Check(lb::leases[0].state==lb::Pending&&paceCalls==1,"zero credit forwards original but never confirms effect");clockNow+=1500;Tick();Check(lb::leases[0].state==lb::Idle&&lb::lastReason[0]==lb::NoEligibleCallback,"pending request times out without an active claim");
    Setup();lb::nextGeneration=UINT64_MAX;Start(1,12);Check(lb::leases[1].generation==1,"lease generation neverzero");Reset();
}
void Admission(){
    Setup();for(double v:{-1.,0.,100.,100.5,401.,double(NAN),double(INFINITY)})Check(Start(0,v).code!=0,"pace no-op, boost and invalid inputs rejected");
    for(double v:{-1.,25.,100.1,101.,double(NAN),double(INFINITY)})Check(Start(1,v).code!=0,"power original/no-op and invalid inputs rejected");
    for(double v:{-1.,.5,121.,double(NAN),double(INFINITY)})Check(Start(1,10,v).code!=0,"invalid durations rejected");
    Check(Start(1,10,0,Owner,Bridge).code!=0&&Start(1,10,20,Owner,Bridge+1).code!=0&&Start(1,10,20,0,Bridge).code!=0,"owner duration and bridge contracts enforced");
    for(unsigned k=0;k<2;++k)for(unsigned i=2;i<8;++i){double a[8]={k?10.:200.,20};a[i]=.5;TrainerResult r{};LaserBarrageHandle(Context(),k?993:982,a,r);Check(r.code!=0,"fractional ownership and reserved arguments rejected");}
    for(unsigned phase=0;phase<8;++phase){At<unsigned>(Controller+3520)=phase;if(phase!=4)Check(Start(0,200).code!=0,"not primary firing phase cannot acquire pacing");}At<unsigned>(Controller+3520)=4;
    for(unsigned i=0;i<405;++i)At<int>(Records+44*i+36)=3;Check(Start(0,200).code!=0&&Start(1,10).code!=0,"no ready primary record denies admission");At<int>(Records+44*404+36)=2;
    Check(Start(0,101).code==0,"one ready record suffices at minimum useful spacing");Stop(0);
    At<int>(Records+44*404+32)=0;Check(Start(0,200).code!=0,"foreign recordindex rejected");At<int>(Records+44*404+32)=404;
    At<float>(Matrix+64*400)=NAN;Check(Start(0,200).code!=0,"nonfinite native matrix rejected");At<float>(Matrix+64*400)=0;
    At<uintptr_t>(Matrix-8)=g_base+Heap+16;Check(Start(0,200).code!=0,"foreign array heapowner rejected");At<uintptr_t>(Matrix-8)=g_base+Heap;
    At<unsigned>(Records-16)=48;Check(Start(0,200).code!=0,"too-small record allocation rejected");HeapBlock(Records,405*44);
    At<unsigned>(Controller-16)=unsigned(Matrix-Controller);
    Check(Start(0,200).code==0,"touching but disjoint allocation boundaries remain valid");Stop(0);
    OverlapControllerAndMatrix(0);
    Check(Start(0,200).code!=0&&Start(1,10).code!=0&&Power()==25,"overlapping valid-looking allocation extents reject both effects before mutation");
    HeapBlock(Controller,3624);
    At<uintptr_t>(Task+120)=g_base+Task;Check(Start(0,200).code!=0,"task cycle bounded and rejected");At<uintptr_t>(Task+120)=0;
    At<uintptr_t>(Task+104)=g_base+0x538621;Check(Start(0,200).code!=0,"foreign native task cleanup rejected");At<uintptr_t>(Task+104)=g_base+0x538620;
    At<unsigned>(Partner+2704)=0x80000000u;Check(Start(0,200).code!=0,"raw nonzero decoded null actor link cannot be false list end");At<unsigned>(Partner+2704)=0;
    At<unsigned>(Objects+8)=2078;Check(Start(0,200).code!=0,"unwitnessed boss object denied");At<unsigned>(Objects+8)=2079;
    At<unsigned>(Boss+8)=Encode(g_base+Objects+104);Check(Start(1,12).code==0,"retail witnessed LV99 variant admitted");Stop(1);
    Power()=24;Check(Start(1,12).code!=0&&Power()==24,"preexisting foreign power not adopted");Power()=25;
    At<unsigned>(Table+8+1651*48)=0x4770000;Check(Start(1,12).code!=0,"duplicate key forbidden even if sorted");At<unsigned>(Table+8+1651*48)=0x4770100;
    At<BYTE>(Table+8+1650*48+12)^=1;Check(Start(1,12).code!=0,"foreign non-power row shape rejected");At<BYTE>(Table+8+1650*48+12)^=1;
    lb::testGenerations=false;Check(Start(1,12).code!=0&&Power()==25,"unavailable lifetime observation denies mutation");lb::testGenerations=true;
    lb::testInstall=false;Check(Start(1,12).code!=0&&Power()==25,"hook installation failure never mutates coefficient");lb::testInstall=true;
    for(unsigned i=0;i<_countof(laser_barrage_pins::Pins);++i){const auto& p=laser_barrage_pins::Pins[i];DWORD old=0;VirtualProtect(reinterpret_cast<void*>(g_base+p.rva),1,PAGE_EXECUTE_READWRITE,&old);At<BYTE>(p.rva)^=1;
        Check(Start(0,200).code!=0,"every original pin range matters to admission");DWORD writable=0;VirtualProtect(reinterpret_cast<void*>(g_base+p.rva),1,PAGE_EXECUTE_READWRITE,&writable);At<BYTE>(p.rva)^=1;VirtualProtect(reinterpret_cast<void*>(g_base+p.rva),1,old,&old);}
    Setup();DWORD old=0;VirtualProtect(reinterpret_cast<void*>(g_base+Table+8+1650*48),48,PAGE_READONLY,&old);Check(Start(1,10).code!=0,"readonly attack row rejects acquisition");VirtualProtect(reinterpret_cast<void*>(g_base+Table+8+1650*48),48,old,&old);
}
void ContextAndFaults(){
    for(unsigned change=0;change<8;++change){Setup();Start(0,200);Start(1,10);switch(change){case 0:++command_challenge::bridge;break;case 1:At<BYTE>(0x717008)=1;break;
        case 2:++lb::testGeneration[0];break;case 3:++lb::testGeneration[1];break;case 4:++lb::testGeneration[2];break;case 5:At<int>(Controller+3520)=5;break;
        case 6:At<BYTE>(0xABAC58)=1;break;case 7:shared.hostHeartbeat=clockNow-6000;break;}Tick();Check(lb::leases[0].state==lb::Idle&&lb::leases[1].state==lb::Idle&&Power()==25,"context/owner/phase/host loss terminally ends both leases");}
    Setup();Start(0,200);lb::testBeforeCas=BridgeChange;Call();Check(lb::leases[0].state==lb::Cleanup&&paceCalls==1&&fabsf(At<float>(Controller+3592)-.9f)<.0001,"last-moment bridge change prevents pace mutation and forwards original once");Tick();
    Setup();lb::testBeforeCas=RoomChange;Start(1,10);Check(lb::leases[1].state==lb::Idle&&Power()==25,"last-moment scene change prevents coefficientCAS");
    Setup();Start(0,200);lb::testBeforeCas=ChangePlayerStatus;Call();
    Check(lb::leases[0].state==lb::Cleanup&&lb::testCasCalls==0&&paceCalls==1,
        "a changed player status reference count is detected again immediately before pacing writes");
    Tick();
    Setup();lb::testBeforeCas=OverlapControllerAndMatrix;Start(1,10);
    Check(lb::leases[1].state==lb::Idle&&lb::testCasCalls==0&&Power()==25,
        "overlapping allocations just before the damage update leave the original coefficient intact");
    Setup();Start(0,200);lb::testBeforeCas=Mutate;Call();Check(lb::leases[0].state==lb::Cleanup&&At<float>(Controller+3592)>2.8f,"foreign CAS winner preserved and old lease ended");Tick();
    Setup();lb::testAfterWrite=Mutate;Start(1,10);Check(Power()==17&&lb::leases[1].state==lb::Idle,"foreign post-write coefficient preserved, never reported delivered");
    Setup();Start(1,10);Power()=25;Tick();Check(lb::leases[1].state==lb::Idle&&Power()==25,"same-address original row reload relinquishes stale expected value");
    Setup();Start(1,10);At<BYTE>(Table+8+1650*48+12)^=1;Stop(1);Check(lb::leases[1].state==lb::Cleanup&&Power()==10,"foreign rowshape retains cleanup without writing");At<BYTE>(Table+8+1650*48+12)^=1;Tick();Check(lb::leases[1].state==lb::Idle&&Power()==25,"matching rowshape allows delayed restoration");
    Setup();Start(1,10,20,Owner,Bridge);DWORD old=0;VirtualProtect(reinterpret_cast<void*>(g_base+Table+8+1650*48),48,PAGE_READONLY,&old);Stop(1,Owner,Bridge);
    Snap();Check(lb::leases[1].state==lb::Cleanup&&shared.values[998]==uint32_t(Owner&0xffffffffULL)&&shared.values[1003]==10&&shared.values[997]==0,"readonly cleanup retains owner/value/generation with zero remaining");
    VirtualProtect(reinterpret_cast<void*>(g_base+Table+8+1650*48),48,old,&old);Tick();Check(Power()==25&&lb::leases[1].state==lb::Idle,"readonly cleanup is durable until actual release");
    Setup();Start(0,200);Call();lb::testRestore=false;Stop(0);Check(lb::leases[0].state==lb::Cleanup,"failed router restore retains owner");lb::testRestore=true;Tick();Check(lb::leases[0].state==lb::Idle,"router recovery releases retained owner");
    Setup();lb::testAfterWrite=Throw;Check(CatchStart(1)&&Power()==25&&lb::leases[1].state==lb::Idle,"SEH after actual coefficientCAS restores owned value and is terminal");
    Setup();Start(0,200);lb::testAfterWrite=Throw;Call();Check(paceCalls==1&&lb::leases[0].state==lb::Cleanup,"SEH in pace seam never suppresses original or confirms pending effect");Tick();
    Setup();Start(0,200);lb::testPace=ThrowPace;Check(CatchCall()&&paceCalls==1&&lb::leases[0].state==lb::Cleanup,"original SEH forwarded exactly once and ends owner");Tick();
    Setup();Start(0,200);Start(1,10);Check(lb::FreeCallback(g_base+Controller)==g_base+Controller+456&&freeCalls==1,"final-free boundary forwards original exactly once");
    Check(lb::leases[0].state==lb::Cleanup&&lb::leases[1].state==lb::Cleanup,"native destruction terminal before pointer reuse");At<float>(Controller+3592)=1;Call();Tick();Check(Power()==25&&lb::leases[0].state==lb::Idle,"identical controller address and bytes cannot revive retired lease");
    Setup();Start(0,200);Start(1,10);const DWORD thread=g_gameThread;g_gameThread=thread+1;lb::FreeCallback(g_base+Controller);g_gameThread=thread;Call();Tick();
    Check(lb::leases[0].state==lb::Idle&&lb::leases[1].state==lb::Idle&&Power()==25,"foreign-thread observed destruction epoch prevents game-thread ABA adoption");
    Setup();Start(0,200);lb::testHooks[0]=false;Call();lb::testHooks[0]=true;Tick();Check(lb::leases[0].state==lb::Idle,"observed hook loss remains terminal when hook returns before Tick");
}
void CheapIdle(){Setup();Snap();const auto tasks=lb::testTaskScans,arrays=lb::testArrayScans,tables=lb::testTableScans,pins=lb::testPinChecks;
    for(unsigned i=0;i<1000;++i){LaserBarrageTick(Context());if(i%10==0)Snap();}
    Check(tasks==lb::testTaskScans&&arrays==lb::testArrayScans&&tables==lb::testTableScans&&pins==lb::testPinChecks,"1000 idle updates and100 snapshots perform no task, array, tablekey or code scans");
    At<int>(Controller+3520)=5;Snap();Check(shared.values[985]==0&&shared.values[996]==0,"phase invalidates readiness immediately");At<int>(Controller+3520)=4;
    At<unsigned>(Boss+8)=0;Snap();Check(shared.values[985]==0&&shared.values[996]==0,"boss object binding invalidates readiness immediately");
}
void Patch(uintptr_t rva,const void* bytes,SIZE_T count){DWORD old=0,unused=0;Check(VirtualProtect(reinterpret_cast<void*>(g_base+rva),count,PAGE_EXECUTE_READWRITE,&old)!=FALSE,"private instruction range writable");
    memcpy(reinterpret_cast<void*>(g_base+rva),bytes,count);VirtualProtect(reinterpret_cast<void*>(g_base+rva),count,old,&unused);FlushInstructionCache(GetCurrentProcess(),reinterpret_cast<void*>(g_base+rva),count);}
void Jump(uintptr_t rva,uintptr_t destination){BYTE code[12]={0x48,0xb8};memcpy(code+2,&destination,8);code[10]=0xff;code[11]=0xe0;Patch(rva,code,sizeof(code));}
uintptr_t __fastcall AimFixture(uintptr_t record){++aimCalls;lb::Field<int>(record,36)=3;lb::Field<float>(record,40)=0;return g_base+Controller;}
unsigned NativeCadence(unsigned spacing){Setup();const auto native=reinterpret_cast<lb::Fn>(g_base+0x5393E0);lb::testPace=native;
    if(spacing>100)Check(Start(0,spacing,0).code==0,"model paced lease admitted before helper substitution");
    Jump(0x5387A0,reinterpret_cast<uintptr_t>(&AimFixture)); // Existing-record aim alone is a declared fixture; no attack/effect allocation.
    At<float>(Controller+3592)=0;At<float>(Controller+3596)=0;At<unsigned>(0x783CA0)=0x12345678;
    for(unsigned frame=0;frame<600;++frame){for(unsigned i=0;i<405;++i)At<int>(Records+44*i+36)=2;
        if(spacing>100)Call();else native(g_base+Controller);
        At<float>(Controller+3592)+=At<float>(0x717480);At<float>(Controller+3596)+=At<float>(0x717480);
        Check(isfinite(At<float>(Controller+3592))&&At<float>(Controller+3592)>=0&&At<float>(Controller+3592)<12,"original consumer leaves bounded finite primary credit");}
    Check(fabsf(At<float>(Controller+3608)-.5f)<.00001f&&At<float>(Controller+3596)==600,"original interval decay and elapsed phase clock unchanged");
    if(spacing>100)Check(lb::leases[0].state==lb::Active,"actual copied original consumer confirms paced session");
    const unsigned count=aimCalls;Patch(0x5387A0,laser_barrage_pins::Code5387A0,sizeof(laser_barrage_pins::Code5387A0));Reset();return count;
}
void OriginalCadence(){const unsigned normal=NativeCadence(100),mild=NativeCadence(101),half=NativeCadence(200),quarter=NativeCadence(400);
    Check(normal>mild&&mild>half&&half>quarter&&quarter>0,"actual original5393E0 emits progressively fewer aim requests for larger spacing");
    printf("Original primary cadence model: spacing100=%u,101=%u,200=%u,400=%u across600steps; aim fixture only, no native attack allocation\n",normal,mild,half,quarter);
}
uintptr_t __fastcall Nested(uintptr_t p){++paceCalls;if(lb::callbackDepth==1)lb::PaceCallback(p);return p+9;}
void MoreBoundaries(){
    Setup();Start(0,200);lb::testPace=Nested;Check(Call()==g_base+Controller+9&&paceCalls==2&&lb::leases[0].state==lb::Cleanup&&lb::testCasCalls==1,"nested callbacks each forward once; outer receipt cannot claim an unambiguous completion");Tick();
    Setup();Start(0,200);lb::testAfterWrite=BridgeChange;Call();Check(paceCalls==1&&lb::leases[0].state==lb::Cleanup&&lb::lastReason[0]==lb::HostLost,"bridge loss after actual pace write still forwards once but never confirms a stale owner");Tick();
    Setup();Start(0,200);lb::testAfterWrite=RoomChange;Call();Check(paceCalls==1&&lb::leases[0].state==lb::Cleanup&&lb::lastReason[0]==lb::ContextChanged,"scene loss after actual pace write ends lease before confirmation");Tick();
    Setup();Start(0,200);At<BYTE>(0x717008)=1;Call();At<BYTE>(0x717008)=0;Call();Tick();Check(lb::leases[0].state==lb::Idle&&lb::testCasCalls==0&&paceCalls==2,"observed context loss cannot revive before Tick when context returns");
    Setup();Start(0,200);At<float>(Controller+3592)=.25f;Call();Check(At<float>(Controller+3592)==0&&lb::leases[0].state==lb::Active,"credit reduction clamps atzero instead of inventing negative time");Reset();
}
void Measure(){Setup();Start(0,200,0);LARGE_INTEGER f{},a{},b{};QueryPerformanceFrequency(&f);QueryPerformanceCounter(&a);
    constexpr unsigned iterations=2000;for(unsigned i=0;i<iterations;++i){At<float>(Controller+3592)=1;Call();}QueryPerformanceCounter(&b);
    const double microseconds=double(b.QuadPart-a.QuadPart)*1000000./double(f.QuadPart)/iterations;
    Check(lb::leases[0].state==lb::Active&&paceCalls==iterations,"active bounded callback measurement preserved actual ownership and forward count");
    printf("Private active admission/CAS/forward model mean: %.3f us/callback (%u iterations; generation resolver and original body are fixtures, excludes VEH/game/rendering)\n",microseconds,iterations);
    namespace al=actor_lifetime;al::installedBase=g_base;al::observerStatus=al::Observing;al::testMemoryType=MEM_IMAGE;al::testForeignAllocation=false;
    for(const auto& p:al::kPins){DWORD old=0;VirtualProtect(reinterpret_cast<void*>(g_base+p.rva),p.count,PAGE_READWRITE,&old);memcpy(reinterpret_cast<void*>(g_base+p.rva),p.bytes,p.count);VirtualProtect(reinterpret_cast<void*>(g_base+p.rva),p.count,old,&old);}
    At<uintptr_t>(al::kActionTable)=g_base+al::kAction;At<uintptr_t>(al::kAction)=g_base+al::kActionVtable;
    At<uintptr_t>(0x750300)=g_base+al::kSoraSlot;At<uintptr_t>(0x7523B8)=g_base+al::kMickeySlot;
    At<uintptr_t>(al::kBirthSlot)=reinterpret_cast<uintptr_t>(&al::BirthHook);At<uintptr_t>(al::kSoraSlot)=reinterpret_cast<uintptr_t>(&al::SoraDeathHook);At<uintptr_t>(al::kMickeySlot)=reinterpret_cast<uintptr_t>(&al::MickeyDeathHook);
    ZeroMemory(al::watches,sizeof(al::watches));al::watches[0]={g_base+Boss,11,1,true};al::watches[1]={g_base+Player,12,1,true};al::watches[2]={g_base+Partner,13,1,true};
    lb::testRealResolver=true;Check(lb::Generations(lb::leases[0],Context()),"actual production generation resolver validates three owned actor watches and live list");
    QueryPerformanceCounter(&a);for(unsigned i=0;i<iterations;++i){At<float>(Controller+3592)=1;Call();}QueryPerformanceCounter(&b);
    const double full=double(b.QuadPart-a.QuadPart)*1000000./double(f.QuadPart)/iterations;
    Check(lb::leases[0].state==lb::Active&&paceCalls==2*iterations,"full lifetime resolver active benchmark forwards each original once");
    printf("Private active callback including actual generation resolver: %.3f us/callback (%u iterations, three live actors; original body fixture, excludes VEH/game/rendering)\n",full,iterations);
    Reset();
}
volatile LONG rawCalls=0,rawErrors=0,rawStarted=0;uintptr_t rawCaller=0;
uintptr_t __fastcall RawOriginal(uintptr_t p){InterlockedIncrement(&rawCalls);return p+23;}
DWORD WINAPI LaserRouteWorker(void*){InterlockedExchange(&rawStarted,1);for(unsigned i=0;i<4000;++i)if(reinterpret_cast<lb::Fn>(rawCaller)(123)!=146)InterlockedIncrement(&rawErrors);return 0;}
void RealRoutes(){
    for(unsigned kind=0;kind<2;++kind){Setup();rawCalls=rawErrors=rawStarted=0;const uintptr_t site=kind?lb::FreeSite:lb::PaceSite,callee=kind?0x152570:0x5393E0;
        const BYTE prologue[]={0x48,0x83,0xec,0x28},epilogue[]={0x48,0x83,0xc4,0x28,0xc3};Patch(site-4,prologue,sizeof(prologue));Patch(site+5,epilogue,sizeof(epilogue));
        Jump(callee,reinterpret_cast<uintptr_t>(&RawOriginal));rawCaller=g_base+site-4;
        if(kind)lb::testFree=reinterpret_cast<lb::Fn>(g_base+callee);else lb::testPace=reinterpret_cast<lb::Fn>(g_base+callee);
        const bool installed=kind?(lb::freeRouter.Prepare(g_base,reinterpret_cast<uintptr_t>(&lb::FreeCallback))&&lb::freeRouter.Install()):
            (lb::paceRouter.Prepare(g_base,reinterpret_cast<uintptr_t>(&lb::PaceCallback))&&lb::paceRouter.Install());
        Check(installed,"real VEH router installed at exact new original CALL displacement in private RX image");
        for(unsigned i=0;i<64;++i)Check(reinterpret_cast<lb::Fn>(rawCaller)(123)==146,"real processor breakpoint reaches production wrapper and original stub once");
        HANDLE thread=CreateThread(nullptr,0,LaserRouteWorker,nullptr,0,nullptr);Check(thread!=nullptr,"private concurrent caller created");
        while(!InterlockedCompareExchange(&rawStarted,0,0))YieldProcessor();
        Check(kind?lb::freeRouter.Restore():lb::paceRouter.Restore(),"concurrent restore succeeds without dropping already-raised exceptions");
        Check(WaitForSingleObject(thread,10000)==WAIT_OBJECT_0,"private invocation thread joined");CloseHandle(thread);
        Check(rawCalls==4064&&rawErrors==0,"all real concurrent invocations reach original exactly once across restore");
        Check(kind?lb::freeRouter.TestRemoveAfterJoin():lb::paceRouter.TestRemoveAfterJoin(),"fixture-only VEH removed after all invocations joined");
    }
}
}
int main(){setvbuf(stdout,nullptr,_IONBF,0);g_base=reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr,kImageSize,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));if(!g_base)return 2;
    Lifecycle();Admission();ContextAndFaults();CheapIdle();MoreBoundaries();OriginalCadence();Measure();RealRoutes();printf("LaserBarrageTests: %u checks, %u failures\n",checks,failures);VirtualFree(reinterpret_cast<void*>(g_base),0,MEM_RELEASE);return failures?1:0;}




