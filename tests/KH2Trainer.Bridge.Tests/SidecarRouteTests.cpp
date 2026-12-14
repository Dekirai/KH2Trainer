// Offline private image only: execute copied retail selection/progress leaves.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
namespace{DWORD clockNow=100000;DWORD WINAPI TestClock(){return clockNow;}}
#define GetTickCount TestClock
#define KH2DEV_PAYLOAD_TESTS
#define KH2_COMMAND_CHALLENGE_TESTS
#define KH2_SIDECAR_ROUTE_TESTS
#include "../../src/KH2Trainer.Bridge/TrainerBridge.cpp"
#undef GetTickCount
namespace{
namespace sc=sidecar_route;
unsigned checks=0,failures=0;SharedState shared{};
constexpr uintptr_t Actor=0x100000,Status=0x102000,Manager=0x110000,Animation=0x111000,Matrix=0x112008,Scheduler=0x113000;
constexpr uintptr_t Task=0x120000,Bar=0x2A80000;
constexpr uint64_t Bridge=0xF1234567A1234567ULL;
void Check(bool okay,const char* text){++checks;if(!okay){++failures;printf("FAIL %s\n",text);}}
uint32_t Encode(uintptr_t p){if(!p)return 0;const uintptr_t region=p&~uintptr_t(0x1ffffff);
    for(unsigned i=1;i<64;++i){auto& a=At<uintptr_t>(0x2B0D720+8*i);if(!a||a==region){a=region;return 0x80000000u|(i<<25)|uint32_t(p&0x1ffffff);}}abort();}
TrainerContext Context(){return MakeTrainerContext();}
void WritableImage(){DWORD old=0;Check(VirtualProtect(reinterpret_cast<void*>(g_base),kImageSize,PAGE_READWRITE,&old)!=FALSE,"private image writable");}
void Executable(uintptr_t a,SIZE_T n){DWORD old=0;Check(VirtualProtect(reinterpret_cast<void*>(g_base+a),n,PAGE_EXECUTE_READ,&old)!=FALSE,"private original span executable");}
void MatrixIdentity(uintptr_t a){for(unsigned r=0;r<4;++r)for(unsigned c=0;c<4;++c)At<float>(a+16*r+4*c)=r==c?1.f:0.f;}
void Select(int i,int cursor,float position=0){At<int>(Manager+272)=i;At<int>(Manager+280)=cursor;At<float>(Manager+276)=position;At<uintptr_t>(Manager+104)=g_base+Bar+48+16+64*SIZE_T(i);At<int>(Manager+288)=0;}
void Setup(){
    WritableImage();ZeroMemory(reinterpret_cast<void*>(g_base),kImageSize);ZeroMemory(&shared,sizeof(shared));g_shared=&shared;g_gameThread=GetCurrentThreadId();
    g_disabled=0;g_initialized=false;g_hostExpired=false;g_snapshotSchedule={};actor_lifetime::observerStatus=actor_lifetime::Fault;
    clockNow=100000;shared.hostHeartbeat=clockNow;command_challenge::bridge=Bridge;command_challenge::bridgeBase=g_base;command_challenge::randomAttempted=true;
    sc::receipt={};sc::cache={};sc::testStart=nullptr;sc::testBeforeCall=nullptr;sc::testFullReads=sc::testTaskScans=sc::testAssetScans=sc::testPinChecks=sc::testNativeCalls=0;
    for(const auto& p:sidecar_route_pins::Pins)memcpy(reinterpret_cast<void*>(g_base+p.rva),p.bytes,p.size);
    const uintptr_t vtargets[]={0x553E30,0x554A20,0x549510,0x548BB0,0x554120,0x548EA0,0x548EB0,0x548BC0,0x554080,0x548EC0};
    for(unsigned i=0;i<_countof(vtargets);++i)At<uintptr_t>(sc::Vtable+8*i)=g_base+vtargets[i];
    At<uintptr_t>(0x750C68)=g_base+0x5CE0C8;At<uintptr_t>(Actor)=0;At<unsigned>(Actor)=Encode(g_base+0x750300);At<unsigned>(Actor+12)=Encode(g_base+0x750C68);
    At<uintptr_t>(0x2A105D0)=g_base+Actor;At<uintptr_t>(Actor+1472)=g_base+Status;At<unsigned>(Actor+1736)=0x1000080;At<unsigned>(Actor+288)=1;
    At<unsigned>(Status+616)=Encode(g_base+Actor);At<int>(Status)=100;At<int>(Status+4)=120;At<unsigned>(Status+608)=1;At<int>(Status+612)=7;
    At<BYTE>(kSceneReadyRva)=1;At<uintptr_t>(kItemTableRva)=g_base+0x140000;At<BYTE>(0x9BA8D0)=1;At<int>(0x716884)=1;
    At<uintptr_t>(0x9BA920)=g_base+0x130000;At<uintptr_t>(0x716868)=g_base+Scheduler;At<float>(0x717480)=1;
    At<uintptr_t>(sc::Global)=g_base+Manager;At<uintptr_t>(Manager)=g_base+sc::Vtable;At<int>(Manager+76)=5;At<BYTE>(Manager+84)=1;
    At<uintptr_t>(Manager+96)=g_base+Bar;At<uintptr_t>(Manager+112)=g_base+Bar+48;At<uintptr_t>(Manager+120)=g_base+Animation;At<int>(Manager+292)=-1;
    MatrixIdentity(Manager+128);MatrixIdentity(Manager+192);At<float>(Manager+268)=1;
    At<unsigned>(Bar-16)=87808;At<unsigned>(Bar-12)=0x23234141;At<unsigned>(Bar-8)=1;At<unsigned>(Bar)=0x01524142;At<int>(Bar+4)=2;At<unsigned>(Bar+8)=Encode(g_base+Bar);
    for(unsigned i=0;i<2;++i){const uintptr_t e=Bar+16+16*i;At<uint16_t>(e)=42;At<unsigned>(e+4)=0x325F6865;At<unsigned>(e+8)=Encode(g_base+Bar+(i?384:48));At<unsigned>(e+12)=i?87376:336;}
    memcpy(reinterpret_cast<void*>(g_base+Bar+48),sidecar_route_pins::Mpop,sizeof(sidecar_route_pins::Mpop));memcpy(reinterpret_cast<void*>(g_base+Bar+384),sidecar_route_pins::Tiaf,sizeof(sidecar_route_pins::Tiaf));
    At<uintptr_t>(Animation)=g_base+Bar+384;At<uintptr_t>(Animation+8)=g_base+Matrix;At<int>(Animation+16)=20;At<uint64_t>(Matrix-8)=20;
    for(unsigned i=0;i<20;++i)MatrixIdentity(Matrix+64*i);Select(0,0);
    const uintptr_t entries[]={0x789710,0x789730,0x789190,0x789750,0x7891B0},callbacks[]={0x5538D0,0x553970,0x549240,0x553AB0,0x549310};const int priorities[]={14001,30001,30010,300000,300001};
    At<uintptr_t>(Scheduler+16)=g_base+Task;At<uintptr_t>(Scheduler+24)=g_base+Task+4*0x100;
    for(unsigned i=0;i<5;++i){const uintptr_t t=Task+i*0x100,e=entries[i];At<uintptr_t>(t)=g_base+callbacks[i];At<uintptr_t>(t+24)=g_base+Manager;At<uintptr_t>(t+32)=g_base+e;At<uintptr_t>(t+88)=g_base+Scheduler;
        At<unsigned>(t+96)=1;At<int>(t+100)=priorities[i];At<uintptr_t>(t+104)=i==4?g_base+0x549320:0;At<uintptr_t>(t+120)=i<4?g_base+t+0x100:0;At<uintptr_t>(t+128)=i?g_base+t-0x100:0;
        At<int>(e)=priorities[i];At<uintptr_t>(e+8)=g_base+callbacks[i];At<uintptr_t>(e+16)=i==4?g_base+0x549320:0;At<uintptr_t>(e+24)=g_base+t;}
    for(const auto& p:sidecar_route_pins::Pins)if(p.rva<0x600000)Executable(p.rva,p.size);FlushInstructionCache(GetCurrentProcess(),reinterpret_cast<void*>(g_base),kImageSize);
    sc::View v{};Check(sc::Read(Context(),v,true)&&sc::Ready(v)==1,"real original resource/tasks/flight player admitted without fake admission seams");
}
TrainerResult Call(int direction,unsigned nonce=0){double args[8]={double(direction),double(nonce)};TrainerResult r{};Check(SidecarRouteHandle(Context(),897,args,r),"owned command handled");return r;}
void Wire(int direction,unsigned nonce=0){shared.commandId=1897;shared.commandIssuedAt=clockNow;ZeroMemory(shared.arguments,sizeof(shared.arguments));shared.arguments[0]=direction;shared.arguments[1]=nonce;++shared.requestSequence;TrainerFrame();Check(shared.responseSequence==shared.requestSequence,"production frame acknowledges sequence");}
bool Valid(unsigned n){return(shared.validValues[n/64]&(uint64_t(1)<<(n%64)))!=0;}
void Snapshot(){ZeroMemory(shared.validValues,sizeof(shared.validValues));SidecarRouteSnapshot(Context());}
void Progress(){reinterpret_cast<void(__fastcall*)(uintptr_t)>(g_base+0x553AB0)(g_base+Task+3*0x100);}
void __fastcall NoStart(uintptr_t,int,bool){}
void __fastcall FaultStart(uintptr_t,int,bool){RaiseException(0xE1324567,0,0,nullptr);}
void __fastcall MutateFault(uintptr_t m,int i,bool b){reinterpret_cast<sc::StartFn>(g_base+0x5546C0)(m,i,b);RaiseException(0xE1324567,0,0,nullptr);}
void __fastcall SceneStart(uintptr_t m,int i,bool b){reinterpret_cast<sc::StartFn>(g_base+0x5546C0)(m,i,b);++At<BYTE>(0x717008);}
void __fastcall BridgeStart(uintptr_t m,int i,bool b){reinterpret_cast<sc::StartFn>(g_base+0x5546C0)(m,i,b);++command_challenge::bridge;}
void __fastcall ForeignStart(uintptr_t m,int i,bool b){reinterpret_cast<sc::StartFn>(g_base+0x5546C0)(m,i,b);At<uintptr_t>(0x789768)=0;}
void BusyBefore(){At<int>(Manager+288)=1;}
void QueueBefore(){At<int>(Manager+292)=2;}
void BridgeBefore(){++command_challenge::bridge;}
void SceneBefore(){++At<BYTE>(0x717008);}
void ResourceBefore(){At<unsigned>(Bar+384+16+12)^=1;}
bool Faulted(){__try{Call(1,987);}__except(GetExceptionCode()==0xE1324567?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){return true;}return false;}
void NativeProgressAndReceipts(){
    Setup();Wire(1,1001);Check(shared.resultCode==0&&sc::receipt.serial==1&&sc::receipt.outcome==sc::Started&&sc::receipt.nonce==1001&&sc::testNativeCalls==1,"1897 dispatch calls real retail transition and publishes exact receipt");
    Check(At<int>(Manager+288)==1&&At<int>(Manager+280)==1&&At<float>(Manager+276)==0&&sc::receipt.section==1&&sc::receipt.previous==1,"first transition starts original first section, does not skip it");
    Progress();Check(At<float>(Manager+276)==.5f&&At<int>(Manager+288)==1,"registered original progress task advances curve by0.5 native delta");
    Wire(1,1001);Check(shared.resultCode==0&&sc::testNativeCalls==1&&At<float>(Manager+276)==.5f,"same nonce acknowledges exact prior start without restarting in-flight movement");
    Wire(-1,1001);Check(shared.resultCode!=0&&sc::testNativeCalls==1,"nonce cannot change direction");
    Wire(-1,1002);Check(shared.resultCode!=0&&sc::receipt.nonce==1001&&sc::testNativeCalls==1,"new action while moving does not overwrite receipt or reverse movement");
    Snapshot();Check(shared.values[905]==1&&shared.values[906]==2&&shared.values[907]==1001&&shared.values[908]==1&&shared.values[924]==1&&shared.values[925]==1&&shared.values[926]==1,"snapshot typed receipt fields exactly match start");
    Check(shared.values[898]==0&&Valid(899)&&shared.values[900]==1&&shared.values[902]==.5,"native movement observed live while ready mask is zero");
    Check(shared.values[909]==uint32_t(Bridge&0xffffffffULL)&&shared.values[923]==uint32_t(Bridge>>32),"64-bit bridge halves preserve unsigned range");
    for(unsigned i=897;i<=909;++i)Check(shared.supportedCapabilities[i/64]&(uint64_t(1)<<(i%64)),"primary capabilities published");for(unsigned i=923;i<=926;++i)Check(shared.supportedCapabilities[i/64]&(uint64_t(1)<<(i%64)),"secondary capabilities published");
    Check(!(shared.supportedCapabilities[927/64]&(uint64_t(1)<<(927%64))),"unimplemented trailing reservation not advertised");
    SidecarRouteReset(Context());Progress();Check(At<float>(Manager+276)==1&&sc::receipt.outcome==sc::Started,"reset does not roll back native movement or delete receipt");
    for(int i=0;i<5;++i)for(int dir:{1,-1}){Setup();Select(i,dir>0?i:i+1,dir>0?0.f:float(i==1?450:i<3?300:150));
        const float end=At<float>(Manager+276);(void)end;Check(Call(dir,unsigned(1100+i*2+(dir<0))).code==0,"every original section supports bounded forward or reverse start");
        const float max=float(At<int>(Bar+48+16+64*i+4));Check(At<int>(Manager+272)==i&&At<int>(Manager+288)==(dir>0?1:2)&&At<int>(Manager+280)==i+(dir>0?1:0)&&At<float>(Manager+276)==(dir>0?0:max),"real original endpoint/cursor rules");
        At<float>(Manager+276)=dir>0?max-.25f:.25f;Progress();Check(At<int>(Manager+288)==0&&At<float>(Manager+276)==(dir>0?max:0),"registered retail task clamps exact endpoint and becomes idle");
    }
    Setup();Select(4,5,150);Check(Call(1).code!=0&&sc::testNativeCalls==0,"forward cursor5 excludes native off-by-one lookup");Check(Call(-1).code==0&&At<int>(Manager+272)==4,"reverse cursor5 selects valid final section");
    Setup();Check(Call(-1).code!=0&&sc::testNativeCalls==0,"reverse cursor0 does not wrap to final section");
    sc::receipt.serial=UINT_MAX;Check(Call(1,UINT_MAX).code==0&&sc::receipt.serial==1&&sc::receipt.nonce==UINT_MAX,"serial wrap skipszero; unsigned nonce exact");
}
void ParameterGuards(){Setup();const double badDirections[]={0.,2.,-2.,.5,INFINITY,NAN};for(double bad:badDirections){double a[8]={bad,1};TrainerResult r{};SidecarRouteHandle(Context(),897,a,r);Check(r.code==2&&sc::receipt.serial==0&&sc::testNativeCalls==0,"invalid direction rejected before receipt/native call");}
    const double badNonces[]={-1.,.5,4294967296.,INFINITY,NAN};for(double bad:badNonces){double a[8]={1,bad};TrainerResult r{};SidecarRouteHandle(Context(),897,a,r);Check(r.code==2&&sc::receipt.serial==0,"invalid nonce rejected");}
    for(unsigned i=2;i<8;++i){double a[8]={1,1};a[i]=1;TrainerResult r{};SidecarRouteHandle(Context(),897,a,r);Check(r.code==2,"unused arguments fail closed");}
    for(unsigned s=898;s<=909;++s){double a[8]={1};TrainerResult r{};Check(SidecarRouteHandle(Context(),s,a,r)&&r.code==1,"diagnostic slot read-only");}
    double a[8]={1};TrainerResult r{};Check(!SidecarRouteHandle(Context(),927,a,r),"outside supported reservation not claimed");
}
void StateAndResourceGuards(){
    struct Mutation{uintptr_t r;uint64_t v;unsigned n;};
    const Mutation mutations[]={
        {sc::Global,0,8},{Manager,0,8},{Manager+76,4,4},{Manager+84,0,1},{Manager+284,1,1},{Manager+288,1,4},{Manager+288,3,4},{Manager+292,0,4},
        {Manager+272,5,4},{Manager+280,6,4},{Manager+104,0,8},{Manager+112,0,8},{Manager+120,0,8},{Manager+276,0x7fc00000,4},
        {Actor+12,0,4},{Actor+288,0,4},{Status,0,4},{0x2A11478,1,8},{0x716884,2,4},{0x9BA928,1,8},{0x2AE9FA8,1,8},{0xABAC58,1,1},{0x717480,0,4},
        {Bar-16,87760,4},{Bar-12,0,4},{Bar-8,2,4},{Bar+4,1,4},{Bar+8,0x80000000,4},{Bar+16,43,2},{Bar+20,0,4},{Bar+24,0x80000000,4},
        {Bar+28,335,4},{Bar+40,0,4},{Bar+44,87375,4},{Bar+48+16+10,1,1},{Bar+384+16+2,0,1},{Bar+384+87375,1,1},
        {Animation,0,8},{Animation+8,0,8},{Animation+16,21,4},{Matrix-8,19,8},{Matrix+64*19+60,0x7fc00000,4},
        {Scheduler+32,1,8},{Task+3*0x100+24,0,8},{Task+3*0x100+32,0,8},{Task+3*0x100+88,0,8},{Task+3*0x100+96,0,4},
        {Task+3*0x100+100,299999,4},{Task+3*0x100+104,1,8},{Task+3*0x100+112,1,8},{Task+3*0x100+128,0,8},{0x789768,0,8},
        {Task+4*0x100+104,0,8},{Scheduler+24,0,8}};
    for(const auto& m:mutations){Setup();memcpy(reinterpret_cast<void*>(g_base+m.r),&m.v,m.n);Check(Call(1,21).code!=0&&sc::testNativeCalls==0&&sc::receipt.serial==0,"malformed scene/resource/task rejected before native call");}
    Setup();At<uintptr_t>(Task+4*0x100+120)=g_base+Task;Check(Call(1).code!=0,"task cycle rejected");
    Setup();At<uintptr_t>(Task+4*0x100+120)=g_base+Task+5*0x100;At<uintptr_t>(Scheduler+24)=g_base+Task+5*0x100;
    memcpy(reinterpret_cast<void*>(g_base+Task+5*0x100),reinterpret_cast<void*>(g_base+Task+4*0x100),152);At<uintptr_t>(Task+5*0x100+128)=g_base+Task+4*0x100;At<uintptr_t>(Task+5*0x100+120)=0;
    Check(Call(1).code!=0,"duplicate cleanup task rejected");
    for(auto seam:{BusyBefore,QueueBefore,BridgeBefore,SceneBefore,ResourceBefore}){Setup();sc::testBeforeCall=seam;Check(Call(1,23).code!=0&&sc::testNativeCalls==0&&sc::receipt.serial==0,"immediate pre-call revalidation catches known admission change");}
    Setup();shared.hostHeartbeat=clockNow-5001;Check(Call(1).code!=0,"expired host rejects");Setup();g_disabled=1;Check(Call(1).code!=0,"disabled host rejects");Setup();++g_gameThread;Check(Call(1).code!=0,"wrong thread rejects");
}
void PinsAndFaults(){for(const auto& p:sidecar_route_pins::Pins){Setup();WritableImage();At<BYTE>(p.rva)^=1;Check(Call(1).code!=0&&sc::testNativeCalls==0,"each original code/constant span independently gates call");}
    Setup();sc::testStart=NoStart;Check(Call(1,200).code!=0&&sc::receipt.outcome==sc::Changed&&sc::receipt.serial==1,"no-op native callback never produces a successful start");
    Check(Call(1,200).code!=0&&sc::testNativeCalls==1,"uncertain request nonce cannot repeat");
    for(auto fn:{FaultStart,MutateFault}){Setup();sc::testStart=fn;Check(Faulted()&&sc::receipt.outcome==sc::Changed,"SEH after acceptance terminalizes but propagates original fault");
        const auto calls=sc::testNativeCalls;sc::testStart=nullptr;Check(Call(1,987).code!=0&&sc::testNativeCalls==calls,"fault nonce cannot replay mutation");SidecarRouteReset(Context());Check(sc::receipt.outcome==sc::Changed,"reset keeps terminal fault receipt");}
    Setup();sc::testStart=SceneStart;Check(Call(1,201).code!=0&&sc::receipt.outcome==sc::SceneEnded,"post-call scene replacement not confirmed");
    Setup();sc::testStart=BridgeStart;Check(Call(1,202).code!=0&&sc::receipt.outcome==sc::SceneEnded,"post-call bridge replacement not confirmed");
    Setup();sc::testStart=ForeignStart;Check(Call(1,203).code!=0&&sc::receipt.outcome==sc::Changed,"post-call task handoff not confirmed");
}
void CacheCosts(){Setup();Snapshot();const unsigned scans=sc::testTaskScans,assets=sc::testAssetScans,pins=sc::testPinChecks;
    for(unsigned i=0;i<1000;++i){SidecarRouteTick(Context());Snapshot();}Check(sc::testTaskScans==scans&&sc::testAssetScans==assets&&sc::testPinChecks==pins&&sc::testNativeCalls==0,"1000 cached snapshots and idle ticks do not repeat task/code/asset scans");
    clockNow+=499;Snapshot();Check(sc::testTaskScans==scans,"cache valid for499ms");++clockNow;Snapshot();Check(sc::testTaskScans==scans+1,"full validation refreshes at500ms");
    At<float>(Manager+276)=10;Snapshot();Check(shared.values[902]==10&&sc::testTaskScans==scans+1,"native curve position sampled fresh without expensive refresh per frame");
    At<int>(Manager+288)=1;Snapshot();Check(shared.values[898]==0&&shared.values[900]==1,"native busy transition invalidates readiness immediately");
    At<uintptr_t>(sc::Global)=0;Snapshot();Check(shared.values[898]==0&&!Valid(899)&&!Valid(904),"absent controller has unavailable observations and zero ready mask");
    const unsigned absent=sc::testTaskScans;for(unsigned i=0;i<1000;++i){++clockNow;SidecarRouteTick(Context());Snapshot();}Check(sc::testTaskScans==absent,"no task scans when scene lacks sidecar controller");
    Setup();Call(1,800);Snapshot();++command_challenge::bridge;Snapshot();Check(shared.values[905]==0&&shared.values[906]==0&&shared.values[908]==0&&shared.values[924]==0&&shared.values[925]==0,"new bridge discards old receipts");
    Setup();Snapshot();At<unsigned>(Bar+48+16+10)=1;Check(Call(1).code!=0&&sc::testNativeCalls==0,"warm hint never bypasses full action resource validation");
    Setup();Snapshot();At<uintptr_t>(Animation+8)=0;Snapshot();Check(shared.values[898]==0&&!Valid(899),"animation owner change invalidates cached observations immediately");
    Setup();Snapshot();shared.hostHeartbeat=clockNow-5001;Snapshot();Check(shared.values[898]==0&&shared.values[909]==0&&shared.values[923]==0&&!Valid(899),"host expiry clears bridge identity and readiness immediately");
}
LONG FixtureFault(EXCEPTION_POINTERS* info){printf("Fixture exception0x%08lX at+0x%llX\n",info->ExceptionRecord->ExceptionCode,static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(info->ExceptionRecord->ExceptionAddress)-g_base));return EXCEPTION_EXECUTE_HANDLER;}
}
int main(){setvbuf(stdout,nullptr,_IONBF,0);g_base=reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr,kImageSize,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));if(!g_base)return 2;
    __try{printf("Native progress/receipts\n");NativeProgressAndReceipts();printf("Parameters\n");ParameterGuards();printf("Resource/task admission\n");StateAndResourceGuards();printf("Pins/faults\n");PinsAndFaults();printf("Cache costs\n");CacheCosts();}
    __except(FixtureFault(GetExceptionInformation())){++failures;}
    VirtualFree(reinterpret_cast<void*>(g_base),0,MEM_RELEASE);printf("SidecarRouteTests: %u checks, %u failures\n",checks,failures);return failures?1:0;}
