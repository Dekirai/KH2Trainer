#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
namespace { DWORD spinNow=100000;DWORD WINAPI SpinNow(){return spinNow;} }
#define GetTickCount SpinNow
#define KH2DEV_PAYLOAD_TESTS
#define KH2_COMMAND_CHALLENGE_TESTS
#define KH2_SCREEN_SPIN_TESTS
#include "../../src/KH2Trainer.Bridge/TrainerBridge.cpp"
#undef GetTickCount
namespace {
namespace ss=screen_spin;
SharedState shared{};gameplay_state::State state{};
unsigned checks=0,failures=0,originalCalls=0;bool takeover=false,raiseFault=false,sawBorrowed=false;
constexpr uintptr_t managerRva=0x210000,heapRva=0x211000,playerRva=0x220000,taskRva=0x230000;
constexpr uint64_t Owner=0xF123456789ABCDEFULL,Instance=0x9ABCDEF012345678ULL;
void Check(bool ok,const char* what){++checks;if(!ok){++failures;printf("FAIL %s\n",what);}}
uint32_t Encode(uintptr_t p){const uintptr_t region=p&~uintptr_t(0x1ffffff);for(unsigned i=1;i<64;++i){auto& cell=At<uintptr_t>(0x2B0D720+8*i);
    if(!cell||cell==region){cell=region;return 0x80000000u|(i<<25)|uint32_t(p&0x1ffffff);}}abort();}
gameplay_state::State Scene(const TrainerContext&){return state;}
void __fastcall Draw(void*){
    ++originalCalls;
    if(At<BYTE>(ss::Controls+12)){
        if(At<float>(ss::Controls)==1&&At<float>(ss::Controls+8)==1){
            sawBorrowed=true;
            Check(ss::draws==0||ss::lease.active,"draw receipt is not advanced before original draw returns");
            Check(At<uint16_t>(ss::Quad+8)==512&&At<uint16_t>(ss::Quad+10)==416&&At<BYTE>(ss::Quad+23)==112&&At<BYTE>(ss::Controls+13)==0,
                "borrowed effect uses full current-frame dimensions and existing native alpha");
        }
        // Real15F250/16CC60 produce packet and texture-coordinate outputs.
        At<uint64_t>(ss::Quad+96)=0x123456789;At<uint64_t>(ss::Quad+112)=0xABCDEF;
        At<uint16_t>(ss::Quad+12)=256;At<uint16_t>(ss::Quad+14)=208;At<uint64_t>(ss::Quad+216)=0x1234;
    }
    if(takeover){At<float>(ss::Controls)=0;At<unsigned>(ss::Controls+4)=2;At<float>(ss::Controls+8)=0;
        At<BYTE>(ss::Controls+12)=1;At<BYTE>(ss::Controls+13)=1;At<unsigned>(ss::NativeOwner)=1;
        At<BYTE>(ss::Quad+23)=64;At<uint32_t>(ss::Quad+8)=640u|(480u<<16);At<float>(ss::Quad+272)=0;}
    if(raiseFault)RaiseException(0xE1234567,0,0,nullptr);
}
TrainerContext Context(){return MakeTrainerContext();}
void Setup(){
    ZeroMemory(reinterpret_cast<void*>(g_base),kImageSize);ZeroMemory(&shared,sizeof(shared));
    g_shared=&shared;g_gameThread=GetCurrentThreadId();g_disabled=0;g_initialized=false;g_hostExpired=false;g_snapshotSchedule={};
    actor_lifetime::observerStatus=actor_lifetime::Fault;
    spinNow=100000;shared.hostHeartbeat=spinNow;ss::lease={};ss::ForgetHook();ss::ended=0;ss::draws=0;ss::testScans=0;ss::testIdentity=true;
    ss::testScene=Scene;ss::testDraw=Draw;originalCalls=0;takeover=raiseFault=sawBorrowed=false;
    command_challenge::bridge=Instance;command_challenge::bridgeBase=g_base;command_challenge::randomAttempted=true;
    state={};state.known=state.controllable=true;state.role=player_role::Sora;state.form=0;
    At<BYTE>(kSceneReadyRva)=1;At<uintptr_t>(kItemTableRva)=g_base+0x240000;
    At<uintptr_t>(0x716868)=g_base+managerRva;At<int>(0x716884)=1;At<uintptr_t>(0x9BA920)=g_base+heapRva;
    At<int>(0x716608)=512;At<int>(0x71660C)=416;
    At<uintptr_t>(0x2A105D0)=g_base+playerRva;At<uintptr_t>(0x2A171C8)=g_base+playerRva;
    At<uintptr_t>(playerRva+1472)=g_base+0x2A17290;At<unsigned>(playerRva+1736)=0x1000080;
    At<int>(0x2A17290)=At<int>(0x2A17290+4)=100;At<unsigned>(0x2A17290+608)=1;At<int>(0x2A17290+612)=11;At<uint32_t>(0x2A17290+616)=Encode(g_base+playerRva);
    At<uintptr_t>(managerRva+16)=At<uintptr_t>(managerRva+24)=g_base+taskRva;
    At<uintptr_t>(taskRva)=g_base+0x15F030;At<uintptr_t>(taskRva+88)=g_base+managerRva;At<int>(taskRva+100)=75000;At<BYTE>(taskRva+24)=1;
    for(const auto& pin:ss::kPins)memcpy(reinterpret_cast<void*>(g_base+pin.rva),pin.bytes,pin.size);
    At<uintptr_t>(ss::Quad)=g_base+ss::QuadVtable;At<uint32_t>(ss::Quad+8)=256u|(208u<<16);At<unsigned>(ss::Quad+20)=0x70808080;
    const unsigned offsets[]={72,88,104,120,136,152,168,184};const uint64_t tags[]={76,78,6,20,71,66,8,0x5353535310ULL};
    for(unsigned i=0;i<_countof(offsets);++i)At<uint64_t>(ss::Quad+offsets[i])=tags[i];At<uint64_t>(ss::Quad+192)=340;
    At<unsigned>(ss::Controls+4)=1;At<BYTE>(ss::Controls+13)=1; // idle previous capture mode must be restored
    Check(Context().player==g_base+playerRva,"fixture has real bridge context");
}
TrainerResult Call(unsigned slot,const double args[8]){TrainerResult r{};Check(ScreenSpinHandle(Context(),slot,args,r),"screen slot routed");return r;}
TrainerResult Start(double speed=20,double duration=5,uint64_t owner=0,uint64_t instance=0){
    double args[8]={speed,duration,double(uint32_t(owner)),double(uint32_t(owner>>32)),double(uint32_t(instance)),double(uint32_t(instance>>32))};return Call(650,args);}
TrainerResult Stop(uint64_t owner=0,uint64_t instance=0){double args[8]={double(uint32_t(owner)),double(uint32_t(owner>>32)),double(uint32_t(instance)),double(uint32_t(instance>>32))};return Call(651,args);}
void Frame(){At<uintptr_t>(managerRva+32)=g_base+taskRva;ss::DrawFrame(reinterpret_cast<void*>(g_base+taskRva));At<uintptr_t>(managerRva+32)=0;}
bool FaultFrame(){bool caught=false;At<uintptr_t>(managerRva+32)=g_base+taskRva;
    __try{ss::DrawFrame(reinterpret_cast<void*>(g_base+taskRva));}__except(GetExceptionCode()==0xE1234567?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){caught=true;}
    At<uintptr_t>(managerRva+32)=0;return caught;}
void Wire(unsigned command,const double args[8]){
    shared.commandId=command;shared.commandIssuedAt=spinNow;memcpy(shared.arguments,args,sizeof(shared.arguments));++shared.requestSequence;
    TrainerFrame();Check(shared.requestSequence==shared.responseSequence,"actual TrainerFrame acknowledges screen command");
}
void WireAndDraw(){
    Setup();BYTE controls[14];memcpy(controls,reinterpret_cast<void*>(g_base+ss::Controls),14);
    const uint32_t priorSize=At<uint32_t>(ss::Quad+8),priorAngle=At<uint32_t>(ss::Quad+272);const BYTE priorAlpha=At<BYTE>(ss::Quad+23);
    double args[8]={30,5};Wire(1650,args);
    Check(shared.resultCode==0&&ss::lease.active&&At<uintptr_t>(taskRva)==reinterpret_cast<uintptr_t>(ss::DrawFrame),"actual1650 wire dispatch installs registered task wrapper");
    Check(!memcmp(controls,reinterpret_cast<void*>(g_base+ss::Controls),14)&&ss::draws==0,"start ACK changes no native singleton controls and proves no draw");
    spinNow+=100;shared.hostHeartbeat=spinNow;Frame();
    Check(originalCalls==1&&sawBorrowed&&ss::draws==1,"one successful native draw increments receipt after original returned");
    Check(!memcmp(controls,reinterpret_cast<void*>(g_base+ss::Controls),14)&&At<uint32_t>(ss::Quad+8)==priorSize&&At<uint32_t>(ss::Quad+272)==priorAngle&&At<BYTE>(ss::Quad+23)==priorAlpha,
        "all borrowed controls are returned before callback ends");
    Check(At<uint64_t>(ss::Quad+96)==0x123456789&&At<uint64_t>(ss::Quad+112)==0xABCDEF&&At<uint64_t>(ss::Quad+216)==0x1234&&At<BYTE>(0x718460)==1,
        "renderer packet outputs survive and ordinary inactive capture bookkeeping is preserved");
    ScreenSpinSnapshot(Context());Check(shared.values[652]==1&&shared.values[656]==1&&shared.values[659]==1&&shared.values[660]==uint32_t(Instance&UINT32_MAX),"manual typed lease and delivered draw publish coherently");
    ZeroMemory(args,sizeof(args));Wire(1651,args);Check(!ss::lease.active&&!ss::hookBase&&At<uintptr_t>(taskRva)==g_base+0x15F030,"actual1651 wire stop removes owned hook");
    ScreenSpinSnapshot(Context());Check(shared.values[652]==0&&shared.values[653]==0&&shared.values[654]==0&&shared.values[655]==0&&shared.values[656]==0&&shared.values[657]==4&&shared.values[659]==1,
        "inactive receipt clears ownership and remaining time while retaining last delivered draw count");
    Check(!Start().code&&ss::draws==0,"new lease resets old draw receipt before first native frame");Stop();
}
void Ownership(){
    Setup();Check(!Start(20,2,Owner,Instance).code,"Twitch owner with current bridge admitted");
    Check(Start(20,2).code&&ss::lease.owner==Owner,"manual start cannot steal owned lease");
    Check(!Stop().code&&ss::lease.active&&!Stop(Owner+1,Instance).code&&ss::lease.active,"foreign stops are no-op");
    Check(Stop(Owner,Instance+1).code&&ss::lease.active,"old bridge stop cannot release current owner");
    Check(!Stop(Owner,Instance).code&&!ss::lease.active&&ss::ended==ss::Stopped,"matching owner stops exactly its lease");
    Setup();Check(Start(20,2,Owner,0).code&&Start(20,2,0,Instance).code,"partial owned identity is rejected");
    Setup();Start();At<BYTE>(ss::Controls+12)=1;At<unsigned>(ss::NativeOwner)=1;At<BYTE>(ss::Quad+23)=50;Frame();
    Check(originalCalls==1&&!sawBorrowed&&!ss::lease.active&&ss::ended==ss::NativeTakeover&&At<BYTE>(ss::Quad+23)==50&&At<BYTE>(ss::Controls+12)==1,
        "native transition before callback keeps its own draw and globals");ScreenSpinTick(Context());Check(!ss::hookBase,"native takeover leaves no inert hook");
    Setup();Start();takeover=true;Frame();
    Check(originalCalls==1&&!ss::lease.active&&ss::draws==0&&ss::ended==ss::NativeTakeover&&At<BYTE>(ss::Controls+13)==1&&At<BYTE>(ss::Quad+23)==64&&At<unsigned>(ss::NativeOwner)==1,
        "a writer changing borrowed markers during draw is preserved and not counted as delivery");
    ScreenSpinReset(Context());Check(At<BYTE>(ss::Controls+12)==1&&At<BYTE>(ss::Quad+23)==64,"Reset does not erase foreign compositor ownership");
    Setup();Start();raiseFault=true;BYTE prior[14];memcpy(prior,reinterpret_cast<void*>(g_base+ss::Controls),14);
    Check(FaultFrame()&&originalCalls==1&&ss::draws==0&&!memcmp(prior,reinterpret_cast<void*>(g_base+ss::Controls),14),"native draw faults propagate after restoring borrowed inputs without a success receipt");
}
void Invalidations(){
    Setup();Start(20,1);spinNow+=1000;shared.hostHeartbeat=spinNow;ScreenSpinTick(Context());Check(!ss::lease.active&&!ss::hookBase&&ss::ended==ss::Deadline,"deadline releases private lease and hook");
    Setup();spinNow=0xffffff00;shared.hostHeartbeat=spinNow;Start(20,1);spinNow+=1000;shared.hostHeartbeat=spinNow;ScreenSpinTick(Context());Check(ss::ended==ss::Deadline,"lease deadline survives uptime wrap");
    for(unsigned mutation=0;mutation<5;++mutation){Setup();Start();
        if(mutation==0)At<BYTE>(0x717008)++;if(mutation==1)At<int>(0x2A17290+612)++;if(mutation==2)At<int>(0x716608)=1024;if(mutation==3)state.controllable=false;if(mutation==4)shared.hostHeartbeat=0;
        Frame();Check(originalCalls==1&&!ss::lease.active&&ss::draws==0&&!At<BYTE>(ss::Controls+12),"scene/player/generation/viewport/host change cannot borrow compositor");}
    Setup();Start();At<uintptr_t>(taskRva)=g_base+0x123456;ScreenSpinTick(Context());Check(!ss::lease.active&&!ss::hookBase&&At<uintptr_t>(taskRva)==g_base+0x123456,"foreign task replacement is preserved and forgotten without reacquisition");
    unsigned scans=ss::testScans;for(unsigned i=0;i<1000;++i)ScreenSpinTick(Context());Check(ss::testScans==scans,"foreign callback takeover leaves no idle cleanup scanning");
    At<uintptr_t>(taskRva)=g_base+0x15F030;ScreenSpinTick(Context());Check(!ss::hookBase&&!ss::lease.active,"removing a foreign callback does not restart an ended lease");
    Setup();Start();At<uintptr_t>(managerRva+16)=At<uintptr_t>(managerRva+24)=0;ScreenSpinTick(Context());
    Check(!ss::lease.active&&!ss::hookBase&&At<uintptr_t>(taskRva)==reinterpret_cast<uintptr_t>(ss::DrawFrame),"removed task ownership is forgotten without dereferencing or rewriting retired storage");
    scans=ss::testScans;for(unsigned i=0;i<1000;++i)ScreenSpinTick(Context());Check(ss::testScans==scans,"removed task leaves no idle scheduler scanning");
    Setup();Start();At<uintptr_t>(taskRva+120)=g_base+taskRva;ScreenSpinTick(Context());scans=ss::testScans;
    for(unsigned i=0;i<1000;++i)ScreenSpinTick(Context());Check(ss::testScans==scans,"ambiguous cleanup never rescans once per idle tick");
    for(unsigned i=0;i<10;++i){spinNow+=250;shared.hostHeartbeat=spinNow;ScreenSpinTick(Context());}
    Check(ss::testScans==scans+3&&ss::hookBase&&At<uintptr_t>(taskRva)==reinterpret_cast<uintptr_t>(ss::DrawFrame),"ambiguous cleanup is bounded to four attempts and preserves task fields");
    At<uintptr_t>(taskRva+120)=0;Check(!Start().code&&ss::lease.active,"later explicit acquisition rechecks repaired scheduler before reusing it");Stop();
    Setup();for(unsigned i=0;i<1000;++i)ScreenSpinTick(Context());Check(!ss::testScans,"idle maintenance does not traverse scheduler");
    for(const auto& pin:ss::kPins){Setup();At<BYTE>(pin.rva+pin.size-1)^=1;Check(Start().code&&!ss::lease.active,"every full contract body guards its last byte");}
    for(unsigned mutation=0;mutation<8;++mutation){Setup();if(mutation==0)At<BYTE>(taskRva+24)=0;if(mutation==1)At<unsigned>(taskRva+96)=1;if(mutation==2)At<uintptr_t>(taskRva+112)=g_base+0x1234;
        if(mutation==3)At<uintptr_t>(taskRva+120)=g_base+taskRva;if(mutation==4)At<uintptr_t>(ss::Quad)=g_base+1;if(mutation==5)At<uint64_t>(ss::Quad+104)=7;
        if(mutation==6)At<unsigned>(ss::NativeOwner)=1;if(mutation==7)At<int>(0x71660C)=0;
        Check(Start().code&&!ss::lease.active&&!At<BYTE>(ss::Controls+12),"uninitialized or malformed task/resource binding cannot admit spin");}
    Setup();for(double speed:{0.0,.5,91.0,-91.0})Check(Start(speed).code,"speed must stay within admitted nonzero bounds");
    Check(Start(20,0).code&&Start(20,31).code,"duration must be1..30 seconds");
}
}
int main(){g_base=reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr,kImageSize,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));if(!g_base)return 2;WireAndDraw();Ownership();Invalidations();printf("ScreenSpinTests: %u checks, %u failures\n",checks,failures);VirtualFree(reinterpret_cast<void*>(g_base),0,MEM_RELEASE);return failures?1:0;}
