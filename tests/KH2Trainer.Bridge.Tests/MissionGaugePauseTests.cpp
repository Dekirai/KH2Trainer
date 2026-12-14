// Private synthetic image, real copied original gauge leaves. No game process.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
namespace {DWORD clockNow=100000;DWORD WINAPI TestClock(){return clockNow;}}
#define GetTickCount TestClock
#define KH2DEV_PAYLOAD_TESTS
#define KH2_COMMAND_CHALLENGE_TESTS
#define KH2_MISSION_GAUGE_PAUSE_TESTS
#include "../../src/KH2Trainer.Bridge/TrainerBridge.cpp"
#undef GetTickCount
namespace {
namespace gp=mission_gauge_pause;SharedState shared{};unsigned checks=0,failures=0;
constexpr uintptr_t Actor=0x100000,Status=0x102000,Descriptor=0x110000,Bar=0x112000,Mission=mission_features::kStorage;
constexpr uint64_t Bridge=0x9345678912345678ULL,Owner=0x8147FEDC12345678ULL;
void Check(bool ok,const char* why){++checks;if(!ok){++failures;printf("FAIL %s\n",why);}}
uint32_t Encode(uintptr_t p){const uintptr_t region=p&~uintptr_t(0x1ffffff);for(unsigned i=1;i<64;++i){auto& r=At<uintptr_t>(0x2B0D720+8*i);
    if(!r||r==region){r=region;return 0x80000000u|(i<<25)|uint32_t(p&0x1ffffff);}}abort();}
uintptr_t Gauge(unsigned i){return Mission+592+72*i;}
unsigned& Mask(){return At<unsigned>(gp::CellRva);}
TrainerContext Context(){return MakeTrainerContext();}
void Setup(){DWORD old=0;Check(VirtualProtect(reinterpret_cast<void*>(g_base),kImageSize,PAGE_READWRITE,&old)!=FALSE,"private image writable");
    ZeroMemory(reinterpret_cast<void*>(g_base),kImageSize);ZeroMemory(&shared,sizeof(shared));g_shared=&shared;g_gameThread=GetCurrentThreadId();g_disabled=0;
    g_initialized=false;g_hostExpired=false;g_snapshotSchedule={};actor_lifetime::observerStatus=actor_lifetime::Fault;
    clockNow=100000;shared.hostHeartbeat=clockNow;command_challenge::bridge=Bridge;command_challenge::bridgeBase=g_base;command_challenge::randomAttempted=true;
    gp::lease={};gp::reason=gp::None;gp::cache={};gp::nextGeneration=0;gp::testMemoryType=MEM_IMAGE;gp::testForeignAllocation=false;
    gp::testViews=gp::testPins=gp::testCas=0;gp::testBeforeAcquire=gp::testAfterAcquire=gp::testBeforeRelease=nullptr;
    At<BYTE>(kSceneReadyRva)=1;At<uintptr_t>(kItemTableRva)=g_base+0x140000;At<BYTE>(0x9BA8D0)=1;At<int>(0x716884)=1;
    At<uintptr_t>(0x9BA920)=g_base+0x130000;At<uintptr_t>(0x716868)=g_base+0x131000;At<uintptr_t>(0x9BA888)=g_base+0x132000;
    At<uintptr_t>(0x2A105D0)=g_base+Actor;At<uintptr_t>(Actor+1472)=g_base+Status;At<unsigned>(Actor+1736)=0x1000080;
    At<int>(Status)=100;At<int>(Status+4)=120;At<int>(Status+608)=1;At<unsigned>(Status+616)=Encode(g_base+Actor);
    At<uintptr_t>(mission_features::kMission)=g_base+Mission;At<uintptr_t>(mission_features::kDescriptor)=g_base+Descriptor;
    At<unsigned>(Mission)=42;At<unsigned>(Mission+4)=1;At<uintptr_t>(Mission+8)=g_base+Descriptor;At<uintptr_t>(Mission+96)=g_base+Bar;
    At<int>(Mission+1072)=1;At<int>(Mission+1048)=3;At<float>(Mission+1704)=1;
    for(unsigned i=0;i<3;++i){const uintptr_t w=Gauge(i);At<uintptr_t>(Mission+976+8*i)=g_base+w;At<uintptr_t>(w)=g_base+0x5C4288;
        At<unsigned>(w+24)=5;At<int>(w+28)=int(i);At<int>(w+32)=10;At<int>(w+36)=100;At<float>(w+56)=50;}
    for(const auto& p:gp::kPins)memcpy(reinterpret_cast<void*>(g_base+p.rva),p.bytes,p.size);
    for(unsigned i=0;i<_countof(gp::GaugeMethods);++i)At<uintptr_t>(0x5C4288+8*i)=g_base+gp::GaugeMethods[i];
    bool executable=true;for(const auto& p:gp::kPins)executable&=VirtualProtect(reinterpret_cast<void*>(g_base+p.rva),p.size,PAGE_EXECUTE_READ,&old)!=FALSE;
    Check(executable,"only exact copied original code pages executable");FlushInstructionCache(GetCurrentProcess(),reinterpret_cast<void*>(g_base),kImageSize);
    gp::View v{};Check(gp::Read(Context(),v)&&v.count==3&&gp::CodeReady()&&gp::Cell(g_base)==2,"actual mission admission, original pins and three registered active gauges");
}
void OwnerWords(double* a,uint64_t owner,uint64_t bridge){a[0]=uint32_t(owner);a[1]=uint32_t(owner>>32);a[2]=uint32_t(bridge);a[3]=uint32_t(bridge>>32);}
TrainerResult Start(double seconds=20,uint64_t owner=0,uint64_t bridge=0){double a[8]={seconds};OwnerWords(a+1,owner,bridge);TrainerResult r{};
    Check(MissionGaugePauseHandle(Context(),910,a,r),"start routes through production handler");return r;}
TrainerResult Stop(uint64_t owner=0,uint64_t bridge=0){double a[8]{};OwnerWords(a,owner,bridge);TrainerResult r{};
    Check(MissionGaugePauseHandle(Context(),911,a,r),"stop routes through production handler");return r;}
void Tick(){MissionGaugePauseTick(Context());}
bool Valid(unsigned s){return(shared.validValues[s/64]&(uint64_t(1)<<(s%64)))!=0;}
void Snap(){ZeroMemory(shared.validValues,sizeof(shared.validValues));MissionGaugePauseSnapshot(Context());}
void Wire(unsigned command,const double a[8]){shared.commandId=command;shared.commandIssuedAt=clockNow;memcpy(shared.arguments,a,sizeof(shared.arguments));++shared.requestSequence;
    TrainerFrame();Check(shared.responseSequence==shared.requestSequence,"real TrainerFrame acknowledges sequence");}
void AddNativeBit(){Mask()|=1;}
void ChangeMission(){++At<unsigned>(Mission);}
void ChangeValue(){At<float>(Gauge(1)+56)=44;}
void RemoveOwnBit(){Mask()=1;}
void Throw(){RaiseException(0xE1234567,0,0,nullptr);}
void ThrowWithBit(){AddNativeBit();Throw();}
void ReadonlyAfterAcquire(){DWORD old=0;VirtualProtect(reinterpret_cast<void*>(g_base+gp::CellRva),4,PAGE_READONLY,&old);Throw();}
bool FaultStart(){__try{Start(20,Owner,Bridge);}__except(GetExceptionCode()==0xE1234567?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){return true;}return false;}
void WireAndLifecycle(){
    Setup();Snap();Check(Valid(912)&&shared.values[912]==0&&shared.values[913]==1&&shared.values[922]==0,"idle snapshot exposes fresh readiness without invented lease");
    double a[8]={20};OwnerWords(a+1,Owner,Bridge);Wire(1910,a);
    Check(shared.resultCode==0&&gp::lease.state==gp::Active&&Mask()==gp::Mask&&gp::lease.owner==Owner&&gp::lease.bridge==Bridge,"wire start acquires exact owner and only private mask bit");
    Snap();Check(shared.values[912]==1&&shared.values[913]==0&&shared.values[914]==20&&shared.values[922]==3,"active snapshot reports real duration and actual registered gauge count");
    Check(shared.values[915]==uint32_t(Owner&0xffffffffULL)&&shared.values[916]==uint32_t(Owner>>32)&&shared.values[917]==uint32_t(Bridge&0xffffffffULL)&&shared.values[918]==uint32_t(Bridge>>32)&&shared.values[919]==1,"full owner/bridge/generation halves preserved");
    for(unsigned i=910;i<=922;++i)Check((shared.supportedCapabilities[i/64]&(uint64_t(1)<<(i%64)))!=0,"shipping capability advertised");
    const auto generation=gp::lease.generation;Check(Stop().code==0&&gp::lease.state==gp::Active,"manual stop cannot cancel Twitch owner");
    Check(Stop(Owner+1,Bridge).code==0&&Stop(Owner,Bridge+1).code==0&&gp::lease.generation==generation,"foreign owner and bridge cannot stop another lease");
    Check(Start(20,Owner,Bridge).code!=0&&gp::lease.generation==generation,"duplicate acquire does not renew lifetime or reacquire");
    AddNativeBit();Tick();Check(gp::lease.state==gp::Active&&Mask()==(gp::Mask|1),"coexisting native pause owner is preserved while active");
    double stop[8]{};OwnerWords(stop,Owner,Bridge);Wire(1911,stop);Check(shared.resultCode==0&&gp::lease.state==gp::Idle&&Mask()==1&&gp::reason==gp::Stopped,"wire release removes only this owner bit");
    Snap();Check(shared.values[912]==0&&shared.values[915]==0&&shared.values[919]==0&&shared.values[914]==0&&shared.values[922]==0&&shared.values[921]==1,"idle clears ownership/count/generation but retains final reason");
    Setup();Check(Start(1).code==0,"timed manual lease admitted");clockNow+=999;Tick();Check(gp::lease.state==gp::Active,"lease lasts through999ms");clockNow++;Tick();Check(gp::lease.state==gp::Idle&&Mask()==0&&gp::reason==gp::Expired,"TTL releases without an extra frame of reacquisition");
    Setup();Check(Start(0).code==0,"unlimited manual lease admitted");clockNow+=300000;shared.hostHeartbeat=clockNow;Tick();Check(gp::lease.state==gp::Active,"manual durationzero has no invented expiry");MissionGaugePauseReset(Context());Check(gp::lease.state==gp::Idle&&Mask()==0,"ResetAll releases manual lease");
    Setup();gp::nextGeneration=UINT64_MAX;Check(Start().code==0&&gp::lease.generation==1,"generation wrap skipszero");Stop();
}
void NativeBoundary(){
    Setup();using Setter=char(__fastcall*)(float,int);using Bits=void(__fastcall*)(unsigned);using Activate=void(__fastcall*)(uintptr_t);
    using Configure=void(__fastcall*)(uintptr_t,int,int,int);
    const auto absolute=reinterpret_cast<Setter>(g_base+0x3FBCB0),relative=reinterpret_cast<Setter>(g_base+0x3FB3A0),normalized=reinterpret_cast<Setter>(g_base+0x3FBD90);
    const auto acquire=reinterpret_cast<Bits>(g_base+0x3A3F20),release=reinterpret_cast<Bits>(g_base+0x3A3E70);
    At<float>(0x717480)=2; // Avoid unrelated filename-specific scaling/CRT calls.
    for(unsigned i=0;i<3;++i){absolute(40,int(i));Check(At<float>(Gauge(i)+56)==40,"original ordinary absolute setter reaches each gauge");
        relative(10,int(i));Check(At<float>(Gauge(i)+56)==50,"original ordinary relative setter reaches each gauge");
        normalized(.6f,int(i));Check(fabsf(At<float>(Gauge(i)+56)-60)<.0001f,"original normalized setter reaches each gauge");}
    Check(Start(20).code==0,"owned pause admitted after native gauge writes");BYTE before[216];memcpy(before,reinterpret_cast<void*>(g_base+Gauge(0)),sizeof(before));
    for(unsigned i=0;i<3;++i){absolute(-100,int(i));relative(1000,int(i));normalized(0,int(i));}
    Check(!memcmp(before,reinterpret_cast<void*>(g_base+Gauge(0)),sizeof(before)),"ordinary setters return before value/threshold/boundary mutation for all three gauges");
    acquire(1);Check(Mask()==(gp::Mask|1),"actual original owner acquire preserves trainer bit");release(1);Check(Mask()==gp::Mask,"actual original owner release cannot release trainer bit");
    const auto activate=reinterpret_cast<Activate>(g_base+0x3F9E40);activate(g_base+Gauge(0));
    Check(At<float>(Gauge(0)+56)==10&&Mask()==gp::Mask,"original direct activation still resets value independently of ordinary setter pause");Tick();
    Check(gp::lease.state==gp::Idle&&Mask()==0&&gp::reason==gp::GaugeReconfigured&&At<float>(Gauge(0)+56)==10,"observed direct reset ends lease without restoring old gauge value");
    Check(Start(20).code==0,"fresh pause possible after explicit new request");
    reinterpret_cast<Configure>(g_base+0x3FA410)(g_base+Gauge(1),20,200,30);Tick();
    Check(gp::lease.state==gp::Idle&&gp::reason==gp::GaugeReconfigured&&At<int>(Gauge(1)+36)==200&&Mask()==0,"independent original configuration is preserved and ends old lease");
}
void Admission(){
    Setup();for(double n:{-1.,.5,121.,double(NAN),double(INFINITY)})Check(Start(n).code!=0&&Mask()==0,"invalid duration rejects without mutation");
    Check(Start(0,Owner,Bridge).code!=0&&Start(20,Owner,Bridge+1).code!=0&&Start(20,0,Bridge).code!=0&&Start(20,Owner,0).code!=0,"ownership arguments and nonzero Twitch duration enforced");
    for(unsigned i=1;i<5;++i){double a[8]={20};a[i]=.5;TrainerResult r{};MissionGaugePauseHandle(Context(),910,a,r);Check(r.code!=0,"ownership halves must be uint32");}
    for(unsigned i=5;i<8;++i){double a[8]={20};a[i]=1;TrainerResult r{};MissionGaugePauseHandle(Context(),910,a,r);Check(r.code!=0,"reserved start arguments reject mutation");}
    Mask()=1;Check(Start().code!=0&&Mask()==1,"already native-paused mission is rejected as no-op");Mask()=gp::Mask;Check(Start().code!=0&&gp::lease.state==gp::Idle,"preexisting private bit is not adopted");Mask()=0;
    At<int>(Mission+1048)=0;Check(Start().code!=0,"no registered gauges means no useful action");At<int>(Mission+1048)=3;
    At<uintptr_t>(Mission+984)=At<uintptr_t>(Mission+976);Check(Start().code!=0,"duplicate registered widget rejected");At<uintptr_t>(Mission+984)=g_base+Gauge(1);
    At<uintptr_t>(Gauge(0))=0;Check(Start().code!=0,"foreign gauge type rejected");At<uintptr_t>(Gauge(0))=g_base+0x5C4288;
    for(unsigned i=0;i<3;++i)At<unsigned>(Gauge(i)+24)=1;Check(Start().code!=0,"registered but inactive gauges are not a useful pause");
    At<unsigned>(Gauge(2)+24)=5;Check(Start().code==0&&gp::lease.view.count==1,"one active registered gauge is sufficient and accurately counted");Stop();
    At<int>(Gauge(2)+36)=0;Check(Start().code!=0,"zero maximum gauge cannot be paused as a meaningful reward");At<int>(Gauge(2)+36)=100;
    At<float>(Gauge(2)+56)=NAN;Check(Start().code!=0,"nonfinite gauge value rejected");At<float>(Gauge(2)+56)=50;
    gp::testMemoryType=MEM_PRIVATE;Check(Start().code!=0,"non-image mask storage rejected");gp::testMemoryType=MEM_IMAGE;
    gp::testForeignAllocation=true;Check(Start().code!=0,"foreign allocation cannot own mission mask");gp::testForeignAllocation=false;
    DWORD old=0,ignored=0;VirtualProtect(reinterpret_cast<void*>(g_base+gp::CellRva),4,PAGE_READONLY,&old);Check(Start().code!=0,"readonly mask denies acquire");VirtualProtect(reinterpret_cast<void*>(g_base+gp::CellRva),4,old,&ignored);
    for(const auto& p:gp::kPins){BYTE* end=reinterpret_cast<BYTE*>(g_base+p.rva+p.size-1);VirtualProtect(end,1,PAGE_READWRITE,&old);*end^=1;Check(Start().code!=0,"all native behavior pins gate acquire");*end^=1;VirtualProtect(end,1,old,&ignored);}
    for(unsigned i=0;i<_countof(gp::GaugeMethods);++i){auto& cell=At<uintptr_t>(0x5C4288+8*i);cell++;Check(Start().code!=0,"each rebased gauge virtual method is verified");cell--;}
    gp::testBeforeAcquire=AddNativeBit;Check(Start().code!=0&&Mask()==1&&gp::lease.state==gp::Idle,"native owner appearing before CAS is not overwritten or adopted");Mask()=0;
    gp::testBeforeAcquire=ChangeMission;Check(Start().code!=0&&Mask()==0&&gp::lease.state==gp::Idle,"mission replacement between admission and CAS prevents write");
    gp::testBeforeAcquire=nullptr;shared.hostHeartbeat=clockNow-5001;Check(Start().code!=0,"expired host denies acquire");shared.hostHeartbeat=clockNow;
    g_gameThread++;Check(Start().code!=0,"foreign thread denies acquire");g_gameThread=GetCurrentThreadId();
}
void ContextAndCleanup(){
    Setup();Start(20,Owner,Bridge);Mask()|=1;gp::testBeforeRelease=AddNativeBit;Check(Stop(Owner,Bridge).code==0&&Mask()==1,"release CAS preserves a native writer and only clears private bit");
    Setup();Start();gp::testBeforeRelease=RemoveOwnBit;Stop();Check(gp::lease.state==gp::Idle&&Mask()==1,"release race that removes private bit is observed without any reacquire");
    Setup();Start();Mask()=0;Tick();Check(gp::lease.state==gp::Idle&&gp::reason==gp::OwnershipLost,"lost private bit ends ownership permanently");Tick();Check(Mask()==0,"loss never reacquires automatically");
    Setup();Start();++At<unsigned>(Mission);Tick();Check(gp::lease.state==gp::Idle&&Mask()==0&&gp::reason==gp::ContextChanged,"same-address mission ID replacement releases only private bit");
    Setup();Start();At<BYTE>(0x717008)++;Tick();Check(gp::lease.state==gp::Idle&&Mask()==0,"room change ends old ownership");
    Setup();Start();At<uintptr_t>(mission_features::kMission)=0;Tick();Check(gp::lease.state==gp::Idle&&Mask()==0,"mission pointer retirement cleans retained static mask without dereferencing old mission");
    Setup();Start();Mask()=0;At<unsigned>(Mission)=73;Tick();Check(gp::lease.state==gp::Idle&&Mask()==0,"constructor reset and static-address reuse need no restoration");
    Setup();Start();At<unsigned>(Gauge(0)+24)|=8;Tick();Check(gp::lease.state==gp::Active,"separate native threshold-state command remains valid and does not pretend a value change");Stop();
    Setup();Start();At<int>(Status)=0;Tick();Check(gp::lease.state==gp::Idle&&Mask()==0,"loss of living-player context releases pause");
    Setup();Start();shared.hostHeartbeat=clockNow-5001;Tick();Check(gp::lease.state==gp::Idle&&Mask()==0&&gp::reason==gp::HostLost,"host-loss tick releases even without active readiness");
    Setup();Start(20,Owner,Bridge);command_challenge::bridge++;Tick();Check(gp::lease.state==gp::Idle&&Mask()==0,"bridge identity change cannot carry old ownership");
    Setup();Start(20,Owner,Bridge);const auto generation=gp::lease.generation;Mask()|=1;
    DWORD old=0,ignored=0;VirtualProtect(reinterpret_cast<void*>(g_base+gp::CellRva),4,PAGE_READONLY,&old);
    Check(Stop(Owner,Bridge).code!=0&&gp::lease.state==gp::Cleanup&&gp::lease.generation==generation&&Mask()==(gp::Mask|1),"readonly release retains exact owner and pending cleanup");
    Snap();Check(shared.values[912]==2&&shared.values[914]==0&&shared.values[915]==uint32_t(Owner&0xffffffffULL)&&shared.values[922]==3,"pending snapshot never falsely acknowledges absent ownership");
    clockNow+=200000;shared.hostHeartbeat=clockNow;Tick();Check(gp::lease.state==gp::Cleanup,"cleanup is not abandoned after time or original expiry");
    VirtualProtect(reinterpret_cast<void*>(g_base+gp::CellRva),4,old,&ignored);Tick();Check(gp::lease.state==gp::Idle&&Mask()==1,"late writable cleanup releases only trainer bit");
    Setup();Start();gp::testForeignAllocation=true;Tick();Stop();Check(gp::lease.state==gp::Idle&&Mask()==gp::Mask,"proven replacement allocation is never written through an old ownership record");
}
void ExceptionsAndCache(){
    Setup();gp::testBeforeAcquire=Throw;Check(FaultStart()&&gp::lease.state==gp::Idle&&Mask()==0&&gp::reason==gp::Fault,"pre-CAS exception leaves no ownership");
    Setup();gp::testAfterAcquire=ThrowWithBit;Check(FaultStart()&&gp::lease.state==gp::Idle&&Mask()==1&&gp::reason==gp::Fault,"post-CAS exception releases owned bit and preserves coexisting native bit");
    Setup();gp::testAfterAcquire=ReadonlyAfterAcquire;Check(FaultStart()&&gp::lease.state==gp::Cleanup&&Mask()==gp::Mask,"post-CAS fault with readonly cleanup retains ownership");
    DWORD ignored=0;VirtualProtect(reinterpret_cast<void*>(g_base+gp::CellRva),4,PAGE_READWRITE,&ignored);gp::testAfterAcquire=nullptr;Tick();Check(gp::lease.state==gp::Idle&&Mask()==0,"deferred cleanup recovers after protection returns");
    Setup();Snap();auto reads=gp::testViews,pins=gp::testPins,cas=gp::testCas;
    for(unsigned i=0;i<2000;++i){Tick();Snap();}Check(gp::testViews==reads&&gp::testPins==pins&&gp::testCas==cas,"idle ticks and cached snapshots perform no full mission/code scans or mutations");
    clockNow+=499;Snap();Check(gp::testViews==reads,"readiness remains cached below500ms");clockNow++;Snap();Check(gp::testViews==reads+1,"500ms expiry refreshes native admission");
    At<int>(Mission+1072)=2;Snap();Check(shared.values[913]==0,"phase change immediately invalidates readiness");At<int>(Mission+1072)=1;Snap();
    At<int>(Status)=0;Snap();Check(shared.values[913]==0,"player death immediately invalidates readiness");At<int>(Status)=100;Snap();
    At<unsigned>(Actor+288)|=0x100;Snap();Check(shared.values[913]==0,"player flags invalidate readiness without500ms delay");At<unsigned>(Actor+288)=0;Snap();
    Mask()=1;Snap();Check(shared.values[913]==0,"native mask acquisition immediately clears ready hint");Mask()=0;Snap();
    At<uintptr_t>(Gauge(0))=0;Check(Start().code!=0,"warm ready cache cannot bypass fresh deep gauge type validation");
}
LONG FixtureFault(EXCEPTION_POINTERS* e){printf("Fixture exception0x%08lX at+0x%llX\n",e->ExceptionRecord->ExceptionCode,
    static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(e->ExceptionRecord->ExceptionAddress)-g_base));return EXCEPTION_EXECUTE_HANDLER;}
}
int main(){setvbuf(stdout,nullptr,_IONBF,0);g_base=reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr,kImageSize,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));if(!g_base)return 2;
    __try{printf("Wire/lifecycle\n");WireAndLifecycle();printf("Native boundaries\n");NativeBoundary();printf("Admission\n");Admission();printf("Context/cleanup\n");ContextAndCleanup();printf("Exceptions/cache\n");ExceptionsAndCache();}
    __except(FixtureFault(GetExceptionInformation())){++failures;}
    VirtualFree(reinterpret_cast<void*>(g_base),0,MEM_RELEASE);printf("MissionGaugePauseTests: %u checks, %u failures\n",checks,failures);return failures?1:0;}
