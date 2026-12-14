// Private synthetic-image tests. Original leaf routines are executed only in
// this fixture, with the medal audio call replaced by an isolated return stub.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
namespace { DWORD clockNow=100000;DWORD WINAPI TestClock(){return clockNow;} }
#define GetTickCount TestClock
#define KH2DEV_PAYLOAD_TESTS
#define KH2_COMMAND_CHALLENGE_TESTS
#define KH2_GUMMI_MECHANICS_TESTS
#include "../../src/KH2Trainer.Bridge/TrainerBridge.cpp"
#undef GetTickCount
namespace {
namespace gm=gummi_mechanics;
SharedState shared{};
constexpr uintptr_t Player=0x50000,Drain=Player+4944;
constexpr uint64_t Bridge=0x9345678912345678ULL;
unsigned checks=0,failures=0;
void Check(bool okay,const char* message){++checks;if(!okay){++failures;printf("FAIL %s\n",message);}}
uint32_t Encode(uintptr_t p){const uintptr_t region=p&~uintptr_t(0x1ffffff);for(unsigned i=1;i<64;++i){auto& v=At<uintptr_t>(0x2B0D720+8*i);
    if(!v||v==region){v=region;return 0x80000000u|(i<<25)|uint32_t(p&0x1ffffff);}}abort();}
TrainerContext Context(){return MakeTrainerContext();}
gm::Medal& Medals(){return At<gm::Medal>(gm::MedalRva);}
void Setup(){
    DWORD old=0;Check(VirtualProtect(reinterpret_cast<void*>(g_base),kImageSize,PAGE_READWRITE,&old)!=FALSE,"private image writable for setup");
    ZeroMemory(reinterpret_cast<void*>(g_base),kImageSize);ZeroMemory(&shared,sizeof(shared));
    g_shared=&shared;g_gameThread=GetCurrentThreadId();g_disabled=0;g_initialized=false;g_hostExpired=false;g_snapshotSchedule={};
    actor_lifetime::observerStatus=actor_lifetime::Fault;clockNow=100000;shared.hostHeartbeat=clockNow;
    gm::receipt={};gm::cache={};gm::testMemoryType=MEM_IMAGE;gm::testForeignAllocation=false;gm::testCasAvailable=true;
    gm::testBeforeCas=nullptr;gm::testDrain=nullptr;gm::testContextReads=gm::testCasCalls=gm::testDrainCalls=0;
    command_challenge::bridge=Bridge;command_challenge::bridgeBase=g_base;command_challenge::randomAttempted=true;
    At<uintptr_t>(gummi::ModuleRva)=g_base+gummi::ModuleVtableRva;At<uintptr_t>(gummi::ModuleRva+8)=g_base+0x90000;
    At<int>(gummi::ModuleRva+36)=1;At<uintptr_t>(gummi::ModeListRva)=g_base+gummi::ModuleRva;
    At<uintptr_t>(gummi::HeapRva)=At<uintptr_t>(gummi::ModuleHeapRva)=g_base+0xA0000;
    At<uintptr_t>(gummi::SchedulerRva)=g_base+0x90000;At<int>(gummi::MissionPhaseRva)=8;
    At<uintptr_t>(gummi::PlayerRva)=g_base+Player;At<uintptr_t>(gummi::DescriptorRva)=g_base+gummi::DescriptorVtableRva;
    At<unsigned>(Player)=Encode(g_base+gummi::DescriptorRva);At<uintptr_t>(Player+1360)=g_base+Player+1392;
    At<uintptr_t>(Player+1392)=g_base+gummi::StateVtableRva;At<float>(Player+1400)=50;At<int>(Player+1404)=100;
    At<int>(Player+1496)=2;At<unsigned>(0x9A8788)=3;At<unsigned>(0x716C04)=1;
    At<uintptr_t>(Player+1160)=g_base+gm::ShipVtable;At<uintptr_t>(Drain)=g_base+gm::DrainVtable;
    At<uintptr_t>(Drain+8)=g_base+Player+1160;At<int>(Drain+16)=4;At<int>(Drain+24)=0;
    Medals()={0,5,8,0};At<unsigned>(gummi::ScoreRva)=1230;
    for(const auto& p:gm::kPins)memcpy(reinterpret_cast<void*>(g_base+p.rva),p.bytes,p.size);
    // This leaf has no external calls; only this code page is executable.
    Check(VirtualProtect(reinterpret_cast<void*>(g_base+0x2317B0),37,PAGE_EXECUTE_READ,&old)!=FALSE,"private Drain leaf executable");
    FlushInstructionCache(GetCurrentProcess(),reinterpret_cast<void*>(g_base+0x2317B0),37);
    gummi::Context c{};Check(gummi::BuildContext(c)&&gummi::ActionReady(c)&&gm::CodeReady(),"fixture passes actual Gummi admission and all original pins");
}
TrainerResult Call(unsigned slot,double first=0,double nonce=0){double a[8]={first,nonce};TrainerResult r{};
    Check(GummiMechanicsHandle(Context(),slot,a,r),"owned Gummi command routed");return r;}
void Wire(unsigned command,double first=0,double nonce=0){shared.commandId=command;shared.commandIssuedAt=clockNow;
    ZeroMemory(shared.arguments,sizeof(shared.arguments));shared.arguments[0]=first;shared.arguments[1]=nonce;++shared.requestSequence;
    TrainerFrame();Check(shared.responseSequence==shared.requestSequence,"production TrainerFrame acknowledges requested sequence");}
bool Valid(unsigned s){return(shared.validValues[s/64]&(uint64_t(1)<<(s%64)))!=0;}
void Snap(){ZeroMemory(shared.validValues,sizeof(shared.validValues));GummiMechanicsSnapshot(Context());}
void __fastcall NoRelease(uintptr_t){}
void __fastcall BadRelease(uintptr_t p){gm::Field<int>(p,16)=5;gm::Field<int>(p,20)=100;}
void __fastcall SceneRelease(uintptr_t p){gm::Field<int>(p,16)=5;At<unsigned>(gummi::MissionPhaseRva)=14;}
void ChangeBeforeCas(){Medals().best=29;}
void FaultBeforeCas(){RaiseException(0xE1234567,0,0,nullptr);}
void __fastcall FaultRelease(uintptr_t p){gm::Field<int>(p,16)=5;RaiseException(0xE1234567,0,0,nullptr);}
bool FaultCall(unsigned slot,double first,double nonce=0){
    __try{Call(slot,first,nonce);}
    __except(GetExceptionCode()==0xE1234567?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){return true;}
    return false;
}
void WireAndReceipts(){
    Setup();BYTE playerBefore[0x1410];memcpy(playerBefore,reinterpret_cast<void*>(g_base+Player),sizeof(playerBefore));
    Wire(1850,10,123);Check(shared.resultCode==0&&Medals().level==6&&Medals().progress==0&&Medals().best==8,"1850 atomically adds ten progress units");
    Check(!memcmp(playerBefore,reinterpret_cast<void*>(g_base+Player),sizeof(playerBefore))&&At<unsigned>(gummi::ScoreRva)==1230,"medal action does not change ship HP or pickup score");
    Check(gm::receipt.serial==1&&gm::receipt.outcome==gm::Completed&&gm::receipt.kind==gm::MedalBoost&&gm::receipt.nonce==123&&gm::receipt.before==5&&gm::receipt.after==6,"boost receipt gives correlated level endpoints");
    const unsigned calls=gm::testCasCalls;Wire(1850,10,123);
    Check(shared.resultCode==0&&gm::testCasCalls==calls&&Medals().level==6&&gm::receipt.serial==1,"same nonce confirms without repeating CAS");
    Wire(1851,123);Check(shared.resultCode!=0&&gm::testCasCalls==calls,"nonce cannot be reused for a different action");
    Wire(1851,124);Check(shared.resultCode==0&&Medals().level==5&&Medals().best==8&&gm::receipt.kind==2&&gm::receipt.nonce==124,"1851 uses nonce in argument zero and preserves best level");
    Wire(1852,125);Check(shared.resultCode==0&&At<int>(Drain+16)==5&&gm::testDrainCalls==1&&gm::receipt.kind==3&&gm::receipt.before==4&&gm::receipt.after==5,"1852 executes actual original leaf and confirms 4 to 5");
    Wire(1852,125);Check(shared.resultCode==0&&gm::testDrainCalls==1,"Drain retry does not repeat native leaf");
    Snap();Check(Valid(858)&&shared.values[858]==3&&shared.values[859]==2&&shared.values[860]==3&&shared.values[861]==125,"receipt published through real snapshot slots");
    Check(shared.values[864]==uint32_t(Bridge&0xFFFFFFFFULL)&&shared.values[865]==uint32_t(Bridge>>32),"bridge identity is exact unsigned halves");
    for(unsigned i=850;i<=865;++i)Check((shared.supportedCapabilities[i/64]&(uint64_t(1)<<(i%64)))!=0,"all new capabilities wired into shipping bridge");
    Check((shared.supportedCapabilities[866/64]&(uint64_t(1)<<(866%64)))==0,"neighbor 866 remains reserved");
    command_challenge::bridge++;Snap();Check(gm::receipt.serial==0&&shared.values[858]==0,"new bridge clears old receipt");
    Setup();Wire(1850,1);Wire(1850,1);Check(Medals().progress==2&&gm::receipt.serial==2,"manual zero nonce can request distinct actions");
    Setup();shared.commandId=1850;shared.arguments[0]=1;shared.commandIssuedAt=clockNow-9000;++shared.requestSequence;TrainerFrame();
    Check(shared.resultCode!=0&&gm::testCasCalls==0,"expired transport command cannot alter medal state");
}
void Rejects(){
    Setup();const auto original=Medals();
    for(double v:{0.,-1.,31.,1.5,double(NAN),double(INFINITY)})Check(Call(850,v).code!=0&&gm::Equal(original,Medals()),"invalid boost units preserve all four cells");
    for(double v:{-1.,.5,4294967296.,double(NAN),double(INFINITY)})Check(Call(850,1,v).code!=0,"invalid nonce rejected");
    double args[8]={1,0};TrainerResult r{};args[7]=1;GummiMechanicsHandle(Context(),850,args,r);Check(r.code!=0,"unused arguments must be zero");
    gm::testCasAvailable=false;Check(Call(850,1).code!=0&&gm::testCasCalls==0,"missing CMPXCHG16B capability rejects before mutation");gm::testCasAvailable=true;
    gm::testMemoryType=MEM_PRIVATE;Check(Call(850,1).code!=0,"non-image medal allocation denied");gm::testMemoryType=MEM_IMAGE;
    gm::testForeignAllocation=true;Check(Call(850,1).code!=0,"different allocation owner denied");gm::testForeignAllocation=false;
    DWORD old=0,ignored=0;VirtualProtect(reinterpret_cast<void*>(g_base+gm::MedalRva),16,PAGE_READONLY,&old);
    Check(Call(850,1).code!=0,"read-only medal block denied");VirtualProtect(reinterpret_cast<void*>(g_base+gm::MedalRva),16,old,&ignored);
    ++g_base;Check(!gm::MedalMemory(),"unaligned destination never reaches 128-bit CAS");--g_base;
    gm::testBeforeCas=ChangeBeforeCas;Check(Call(850,1,321).code!=0&&gm::receipt.outcome==gm::Changed,"intervening writer causes compare failure");
    Check(Medals().progress==original.progress&&Medals().level==original.level&&Medals().flags==original.flags&&Medals().best==29,"CAS failure preserves foreign update and all other words");
    gm::testBeforeCas=nullptr;
    for(const gm::Medal bad: {gm::Medal{-1,5,8,0},gm::Medal{10,5,8,0},gm::Medal{0,-1,8,0},gm::Medal{0,31,31,0},gm::Medal{1,0,8,0},gm::Medal{0,5,4,0},gm::Medal{0,5,31,0},gm::Medal{0,5,8,1}}){
        Medals()=bad;const unsigned n=gm::testCasCalls;Check(Call(850,1).code!=0&&gm::testCasCalls==n&&gm::Equal(bad,Medals()),"inconsistent native medal state denied");}
    Medals()={9,30,30,1};Check(Call(850,1).code!=0,"full medal latch denies no-op boost");
    Medals()={0,0,30,0};Check(Call(851).code!=0,"zero level denies no-op penalty");
    Medals()=original;At<unsigned>(0x716C04)=4;Check(Call(851).code!=0&&Call(850,1).code!=0,"unverified mission variant rejected");
    Setup();for(const auto& p:gm::kPins){DWORD prior=0;BYTE* end=reinterpret_cast<BYTE*>(g_base+p.rva+p.size-1);
        VirtualProtect(end,1,PAGE_READWRITE,&prior);*end^=1;Check(Call(850,1).code!=0&&gm::testCasCalls==0,"every code/data pin participates in admission");
        *end^=1;VirtualProtect(end,1,prior,&ignored);}
    Setup();shared.hostHeartbeat=clockNow-5001;Check(Call(850,1).code!=0,"expired host heartbeat denies mutation");
    shared.hostHeartbeat=clockNow;g_gameThread=GetCurrentThreadId()+1;Check(Call(850,1).code!=0,"foreign thread denied");g_gameThread=GetCurrentThreadId();
    At<int>(gummi::ModuleRva+36)=2;Check(Call(850,1).code!=0,"paused module denied");
    Setup();gm::testBeforeCas=FaultBeforeCas;const auto before=Medals();
    Check(FaultCall(850,1,888)&&gm::receipt.outcome==gm::Changed&&gm::Equal(before,Medals()),"CAS-path exception propagates and leaves a terminal receipt without mutation");
    gm::testBeforeCas=nullptr;const unsigned calls=gm::testCasCalls;
    Check(Call(850,1,888).code!=0&&gm::testCasCalls==calls,"faulted medal nonce is not retried");
    GummiMechanicsReset(Context());Check(gm::receipt.outcome==gm::Changed,"reset preserves the terminal fault receipt");
    Check(Call(850,1,889).code==0,"distinct admitted request remains possible after a caught prior fault");
    Setup();At<unsigned>(gummi::ModuleRva+20)=0x80000000;At<uintptr_t>(0x2B0D720)=0;
    Check(!gummi::ModuleListed(),"a nonzero packed module link with missing real region is not a valid list terminator");
    Check(Call(850,1).code!=0&&gm::testCasCalls==0,"new medal action rejects unresolved module-list suffix through the actual decoder");
}
void DrainGuards(){
    Setup();for(int phase=0;phase<=7;++phase){if(phase==4)continue;At<int>(Drain+16)=phase;const unsigned n=gm::testDrainCalls;
        Check(Call(852).code!=0&&At<int>(Drain+16)==phase&&gm::testDrainCalls==n,"release cannot invoke native reset branch outside phase four");}
    At<int>(Drain+16)=4;for(int level:{-2,-1,3}){At<int>(Drain+24)=level;Check(Call(852).code!=0,"unloaded or invalid Drain stage denied");}
    for(int level:{0,1,2}){At<int>(Drain+24)=level;At<int>(Drain+16)=4;Check(Call(852).code==0&&At<int>(Drain+16)==5,"each charged stage executes original phase-only request");}
    At<int>(Drain+16)=4;At<int>(Drain+24)=0;At<uintptr_t>(Drain+8)=0;Check(Call(852).code!=0,"unbound Drain owner denied");At<uintptr_t>(Drain+8)=g_base+Player+1160;
    At<uintptr_t>(Player+1160)=0;Check(Call(852).code!=0,"foreign ship descriptor denied");At<uintptr_t>(Player+1160)=g_base+gm::ShipVtable;
    At<uintptr_t>(Drain)=0;Check(Call(852).code!=0,"foreign Drain descriptor denied");At<uintptr_t>(Drain)=g_base+gm::DrainVtable;
    At<int>(Drain+20)=141;Check(Call(852).code!=0,"invalid points denied");At<int>(Drain+20)=0;
    At<float>(Drain+28)=NAN;Check(Call(852).code!=0,"nonfinite timer denied");At<float>(Drain+28)=0;
    DWORD old=0,ignored=0;VirtualProtect(reinterpret_cast<void*>(g_base+Drain),32,PAGE_READONLY,&old);
    Check(Call(852).code!=0,"read-only Drain phase denied");VirtualProtect(reinterpret_cast<void*>(g_base+Drain),32,old,&ignored);
    gm::testDrain=NoRelease;Check(Call(852,401).code!=0&&gm::receipt.outcome==gm::Changed&&gm::receipt.after==4,"ACK without observed phase transition is not completed");
    gm::testDrain=BadRelease;Check(Call(852,402).code!=0&&gm::receipt.outcome==gm::Changed,"unexpected native side effect invalidates success receipt");
    At<int>(Drain+20)=0;At<int>(Drain+16)=4;gm::testDrain=SceneRelease;
    Check(Call(852,403).code!=0&&gm::receipt.outcome==gm::SceneEnded,"scene handoff after call cannot be acknowledged as completion");
    Setup();gm::testDrain=FaultRelease;
    Check(FaultCall(852,404)&&gm::receipt.outcome==gm::Changed&&At<int>(Drain+16)==5,"Drain exception after mutation propagates with terminal uncertainty and no rollback");
    gm::testDrain=nullptr;const unsigned calls=gm::testDrainCalls;
    Check(Call(852,404).code!=0&&gm::testDrainCalls==calls,"faulted Drain nonce cannot repeat the leaf");
}
void CachedSnapshot(){
    Setup();Snap();Check(shared.values[853]==7&&Valid(854)&&shared.values[854]==4,"all three readiness bits published in active mission");
    const auto reads=gm::testContextReads;for(unsigned i=0;i<2000;++i){GummiMechanicsTick(Context());Snap();}
    Check(gm::testContextReads==reads&&gm::testCasCalls==0&&gm::testDrainCalls==0,"idle tick and repeated snapshots avoid context list scans and mutations");
    clockNow+=499;Snap();Check(gm::testContextReads==reads,"readiness cache remains cheap before 500 ms");
    clockNow++;Snap();Check(gm::testContextReads==reads+1,"readiness cache refreshes at 500 ms");
    At<int>(gummi::MissionPhaseRva)=14;Snap();Check(shared.values[853]==0&&!Valid(854),"scene phase change immediately removes stale Drain readouts");
    At<int>(gummi::MissionPhaseRva)=8;Snap();Check(shared.values[853]==7&&Valid(854),"new active scene is revalidated immediately");
    At<int>(Drain+16)=6;Snap();Check(Valid(854)&&shared.values[854]==6&&shared.values[853]==3,"native recovery phase six is a valid readout but cannot release again");
    At<uintptr_t>(Drain+8)=0;Snap();Check(!Valid(854)&&shared.values[853]==3,"same-address Drain owner takeover immediately invalidates cached phase");
    At<uintptr_t>(Drain+8)=g_base+Player+1160;At<int>(Drain+16)=4;Snap();
    At<uintptr_t>(gummi::HeapRva)=0;Snap();Check(shared.values[853]==0&&!Valid(854),"heap retirement invalidates cache without waiting");
    At<uintptr_t>(gummi::HeapRva)=g_base+0xA0000;Snap();shared.hostHeartbeat=clockNow-5001;Snap();
    Check(shared.values[853]==0&&!Valid(854)&&shared.values[864]==0&&shared.values[865]==0,"heartbeat expiry removes readiness diagnostics and bridge identity");
    shared.hostHeartbeat=clockNow;Snap();At<int>(Player+1496)=3;Snap();Check(!Valid(854)&&shared.values[853]==0,"ship state transition invalidates cache immediately");
    Setup();gummi::Context c{};gummi::BuildContext(c);gm::Drain d{};
    for(int level:{-1,0,1,2})for(int points:{0,1,9,10,29,30,99,100,140}){
        At<int>(Drain+24)=level;At<int>(Drain+20)=points;const float prefix=level<0?0.f:level==0?10.f:40.f;
        const float expected=level==2?1.f:(prefix+float(points))/140.f;
        const bool okay=gm::ReadDrain(c,d);Check(okay==(expected<=1.f)&&(!okay||fabsf(d.ratio-expected)<.00001f),"bounded original charge percentage and stage two saturation");
        using RatioFn=float(__fastcall*)(uintptr_t);const float native=reinterpret_cast<RatioFn>(g_base+0x231650)(g_base+Drain);
        Check(native==expected,"charge ratio agrees with the actual private original getter including its constants");}
}
void NativeCounterComparison(){
    Setup();DWORD old=0;
    // Preserve all original medal instructions and relative switch tables.
    // Audio output is outside this isolated counter test, so its call target is RET.
    At<BYTE>(0x212650)=0xC3;
    for(uintptr_t rva:{uintptr_t(0x207C00),uintptr_t(0x151AE0),uintptr_t(0x212650)})
        Check(VirtualProtect(reinterpret_cast<void*>(g_base+rva),4096,PAGE_EXECUTE_READ,&old)!=FALSE,"original counter/getter page executable in private fixture");
    FlushInstructionCache(GetCurrentProcess(),reinterpret_cast<void*>(g_base),kImageSize);
    using Fn=void(__fastcall*)();auto nativeBoost=reinterpret_cast<Fn>(g_base+0x207C30);auto nativePenalty=reinterpret_cast<Fn>(g_base+0x207DB0);
    for(int level:{0,1,4,5,9,25,29,30})for(int progress:{0,1,8,9})for(unsigned flags:{0u,2u,4u,6u,0xABCD0080u})for(unsigned units:{1u,9u,10u,30u}){
        if(!level&&progress)continue;
        const gm::Medal before{progress,level,30,flags};const auto expected=gm::Boost(before,units);Medals()=before;
        for(unsigned i=0;i<units;++i)nativeBoost();
        Check(gm::Equal(Medals(),expected),"boost model matches original native counter bytes across boundaries and unrelated flags");
    }
    for(int level:{0,1,4,5,9,15,20,25,29,30})for(int progress:{0,1,8,9})for(unsigned flags:{0u,2u,4u,6u,0xABCD0080u})for(unsigned variant:{0u,1u,2u,3u}){
        if(!level&&progress)continue;const gm::Medal before{progress,level,30,flags};const auto expected=gm::Penalty(before,variant);
        At<unsigned>(0x716C04)=variant;Medals()=before;nativePenalty();Check(gm::Equal(Medals(),expected),"penalty model matches original native bytes for every supported variant");}
    for(unsigned flags:{1u,3u,5u,7u,0xABCD0081u})for(unsigned variant:{0u,1u,2u,3u}){
        const gm::Medal before{9,30,30,flags};Medals()=before;nativeBoost();Check(gm::Equal(Medals(),before),"original full latch prevents progress");
        At<unsigned>(0x716C04)=variant;Medals()=before;nativePenalty();Check(gm::Equal(Medals(),gm::Penalty(before,variant)),"full-latch penalty uses mission variant and preserves unrelated flag bits");}
    for(const gm::Medal before:{gm::Medal{0,0,0,0},gm::Medal{9,5,5,0},gm::Medal{8,29,29,4}})for(unsigned units:{1u,30u}){
        Medals()=before;for(unsigned i=0;i<units;++i)nativeBoost();
        Check(gm::Equal(Medals(),gm::Boost(before,units)),"original best-level advancement matches model at first and final levels");}
}
LONG FixtureFault(EXCEPTION_POINTERS* info){printf("Fixture exception 0x%08lX at +0x%llX\n",info->ExceptionRecord->ExceptionCode,
    static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(info->ExceptionRecord->ExceptionAddress)-g_base));return EXCEPTION_EXECUTE_HANDLER;}
}
int main(){
    setvbuf(stdout,nullptr,_IONBF,0);
    g_base=reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr,kImageSize,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));if(!g_base)return 2;
    Check(IsProcessorFeaturePresent(PF_COMPARE_EXCHANGE128)!=FALSE,"test CPU supports real 16-byte compare exchange");
    __try{printf("Wire and receipts\n");WireAndReceipts();printf("Admission\n");Rejects();printf("Drain\n");DrainGuards();
        printf("Snapshot\n");CachedSnapshot();printf("Original native counter comparison\n");NativeCounterComparison();}
    __except(FixtureFault(GetExceptionInformation())){++failures;}
    VirtualFree(reinterpret_cast<void*>(g_base),0,MEM_RELEASE);
    printf("GummiMechanicsTests: %u checks, %u failures\n",checks,failures);return failures?1:0;
}
