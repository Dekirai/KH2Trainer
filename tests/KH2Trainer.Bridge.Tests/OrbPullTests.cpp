// Private synthetic image. This suite never starts or attaches to KH2 and never
// invokes a copied game callback; the separate original-consumer probe does that.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
namespace {DWORD clockNow=100000;DWORD WINAPI TestClock(){return clockNow;}}
#define GetTickCount TestClock
#define KH2DEV_PAYLOAD_TESTS
#define KH2_SCRIPT_EXPANSION_TESTS
#define KH2_ORB_PULL_TESTS
#include "../../src/KH2Trainer.Bridge/TrainerBridge.cpp"
#undef GetTickCount
namespace {
#include "../../src/KH2Trainer.Bridge/OrbPullFeatures.inl"
namespace op=orb_pull;using op::Field;using Vector=op::Vector;
SharedState shared{};HANDLE engineMutex=nullptr;unsigned checks=0,failures=0,mutation=0,atIndex=0;
constexpr uintptr_t Player=0x10000,Status=0x20000,Manager=0x30000,Scheduler=0x40000;
constexpr uintptr_t Heap=0x1000000,Pool=Heap+0x1020,Buffer=Heap+0x2020;
constexpr uint64_t Bridge=0xA123456789ABCDEFULL;
void Check(bool okay,const char* text){++checks;if(!okay){++failures;printf("FAIL %s\n",text);}}
uint32_t Enc(uintptr_t p){if(!p)return 0;const uintptr_t region=p&~uintptr_t(0x1ffffff);
    for(unsigned i=1;i<64;++i){auto& v=At<uintptr_t>(0x2B0D720+8*i);if(!v||v==region){v=region;return 0x80000000u|(i<<25)|uint32_t(p&0x1ffffff);}}abort();}
TrainerContext Context(){return MakeTrainerContext();}
uintptr_t Node(unsigned index){return g_base+Buffer+index*op::Stride;}
uintptr_t Free(){return g_base+Buffer+op::Capacity*op::Stride;}
void Block(uintptr_t payload,SIZE_T bytes){const uintptr_t h=g_base+payload-32;const SIZE_T extent=((bytes+15)&~SIZE_T(15))+48;
    Field<unsigned>(h,16)=unsigned(extent);Field<uintptr_t>(h,24)=g_base+Heap;}
void Orb(unsigned index,unsigned kind){const uintptr_t n=Node(index);ZeroMemory(reinterpret_cast<void*>(n),op::Stride);
    Field<Vector>(n)={500.f+float(index)*200,0,300,1};Field<unsigned>(n,16)=Enc(g_base+0x413230);Field<BYTE>(n,20)=BYTE(kind);
    Field<BYTE>(n,25)=Field<BYTE>(n,26)=1;Field<unsigned>(n,28)=Enc(g_base+Pool);Field<unsigned>(n,40)=1;
    Field<float>(n,60)=12;Field<BYTE>(n,65)=2;Field<uintptr_t>(n,80)=g_base+0x5C7390+kind*16;Field<uintptr_t>(n,88)=g_base+Manager;}
void Populate(unsigned count){Check(count<=256,"fixture count bounded");
    At<int>(Pool+48)=int(256-count);At<uintptr_t>(Pool+16)=count?Node(0):0;At<uintptr_t>(Pool+24)=count?Node(count-1):0;
    for(unsigned i=0;i<count;++i){Orb(i,i%9);Field<unsigned>(Node(i),36)=i+1<count?Enc(Node(i+1)):0;}
    for(unsigned i=0;i<256-count;++i)Field<unsigned>(Free(),4*i)=count+i;}
void Setup(unsigned count=3){DWORD old=0;Check(VirtualProtect(reinterpret_cast<void*>(g_base),kImageSize,PAGE_READWRITE,&old)!=FALSE,"private fixture pages writable");
    ZeroMemory(reinterpret_cast<void*>(g_base),kImageSize);ZeroMemory(&shared,sizeof(shared));g_shared=&shared;g_gameThread=GetCurrentThreadId();g_disabled=0;
    g_initialized=false;g_hostExpired=false;g_snapshotSchedule={};actor_lifetime::observerStatus=actor_lifetime::Fault;
    clockNow=script_expansion::testNow=100000;shared.hostHeartbeat=clockNow;script_expansion::testControllable=true;
    command_challenge::randomAttempted=true;command_challenge::bridgeBase=g_base;command_challenge::bridge=Bridge;
    op::receipt={};op::receiptBridge=Bridge;op::requested=op::moved=op::resetEpoch=0;op::busy=false;op::cache={};op::testBeforeWrite=nullptr;
    op::testObserver=op::testSourceAlive=true;op::testGeneration=1;op::testPins=op::testUnpins=op::testDeepScans=op::testNodeVisits=0;mutation=atIndex=0;
    At<BYTE>(kSceneReadyRva)=1;At<uintptr_t>(kItemTableRva)=g_base+0x50000;At<BYTE>(0x9BA8D0)=1;At<int>(0x716884)=1;
    At<uintptr_t>(0x716868)=At<uintptr_t>(0x9BA888)=g_base+Scheduler;At<BYTE>(0x717008)=2;
    At<uintptr_t>(0x2A105D0)=g_base+Player;At<unsigned>(Player)=Enc(g_base+0x750300);At<unsigned>(Player+4)=Enc(g_base+Player);
    At<uintptr_t>(0x750300)=g_base+0x5CBA28;At<uintptr_t>(0x5CBA28+96)=g_base+0x3B3030;
    At<unsigned>(Player+1736)=0x1000080;At<uintptr_t>(Player+1472)=g_base+Status;
    At<int>(Status)=100;At<int>(Status+4)=120;At<int>(Status+608)=1;At<unsigned>(Status+616)=Enc(g_base+Player);
    At<Vector>(Player+1648)={100,200,300,1};At<Vector>(Player+112)={1000,1200,1300,1};
    At<uintptr_t>(0x2A171C8)=g_base+Player;At<unsigned>(Player+2704)=Enc(g_base+Manager);
    At<uintptr_t>(op::ManagerGlobal)=g_base+Manager;At<unsigned>(Manager)=Enc(g_base+op::orb_pins::Descriptor);
    At<unsigned>(Manager+4)=Enc(g_base+Manager);At<uintptr_t>(Manager+3064)=g_base+Pool;
    for(const auto& p:op::orb_pins::Code)memcpy(reinterpret_cast<void*>(g_base+p.rva),p.bytes,p.size);
    memcpy(reinterpret_cast<void*>(g_base+0x5C7390),op::orb_pins::Definitions,sizeof(op::orb_pins::Definitions));
    At<uintptr_t>(op::orb_pins::Descriptor)=g_base+op::orb_pins::Vtable;At<uintptr_t>(op::orb_pins::Vtable+352)=g_base+0x3DBEA0;
    for(unsigned i=0;i<_countof(op::orb_pins::PoolTargets);++i)At<uintptr_t>(op::orb_pins::PoolVtable+8*i)=g_base+op::orb_pins::PoolTargets[i];
    At<uintptr_t>(0x9BA920)=g_base+Heap;At<uintptr_t>(Heap)=g_base+0x5B2BB0;At<uintptr_t>(Heap+64)=g_base+Heap+128;At<uintptr_t>(Heap+72)=g_base+Heap+0x100000;
    Block(Pool,96);Block(Buffer,op::Capacity*(op::Stride+4));At<unsigned>(Pool+12)=16;
    At<uintptr_t>(Pool+32)=g_base+op::orb_pins::PoolVtable;At<uintptr_t>(Pool+40)=g_base+Heap;
    At<uintptr_t>(Pool+56)=g_base+Buffer;At<uintptr_t>(Pool+64)=Free();At<uint64_t>(Pool+72)=op::Stride;At<uint64_t>(Pool+80)=op::Capacity;
    At<HANDLE>(0x8BAFC0)=engineMutex;Populate(count);
    Check(Context().sceneReady&&Context().player==g_base+Player&&op::Codes(),"real context and all original pins admit synthetic image");}
TrainerResult Command(double count=3,double nonce=17){double a[8]={count,nonce};TrainerResult r{};Check(OrbPullHandle(Context(),930,a,r),"production handler routes orb command");return r;}
void Snap(){ZeroMemory(shared.validValues,sizeof(shared.validValues));OrbPullSnapshot(Context());}
void Wire(double count=3,double nonce=17){shared.commandId=1930;shared.commandIssuedAt=clockNow;ZeroMemory(shared.arguments,sizeof(shared.arguments));
    shared.arguments[0]=count;shared.arguments[1]=nonce;++shared.requestSequence;TrainerFrame();Check(shared.responseSequence==shared.requestSequence,"production frame acknowledges exact sequence");}
void Positive(){Setup(9);op::Observation o{};Check(op::Read(Context(),o,32)&&o.eligible==9&&o.selected==9,"all nine ordinary kinds have valid complete ownership");
    BYTE before[9][232];for(unsigned i=0;i<9;++i)memcpy(before[i],reinterpret_cast<void*>(Node(i)),232);
    Wire(9,UINT32_MAX);Check(shared.resultCode==0&&op::moved==9&&op::receipt.outcome==script_expansion::Completed,"wire moves each of nine eligible existing orbs");
    for(unsigned i=0;i<9;++i){const Vector got=Field<Vector>(Node(i));const float height=At<float>(0x5C7390+16*i+4);
        Check(got.x==100&&got.y==200-height&&got.z==300&&got.w==1,"native definition height is subtracted at pickup point");
        Check(!memcmp(before[i]+16,reinterpret_cast<void*>(Node(i)+16),216),"only position changes, no value, lifetime, callback, target or list mutation");}
    Check(At<int>(Status)==100&&op::testPins==1&&op::testUnpins==1,"trainer does not grant orb value and releases lifetime pin");
    Snap();Check(shared.values[932]==1&&shared.values[933]==2&&shared.values[934]==UINT32_MAX&&shared.values[936]==9&&shared.values[937]==9,"receipt reports exact request and actual relocated count");
    Check(shared.values[938]==uint32_t(Bridge&0xffffffffULL)&&shared.values[939]==uint32_t(Bridge>>32)&&shared.values[931]==0&&shared.values[935]==0,"no remaining distant orbs and bridge correlation accurate");
    const auto scans=op::testDeepScans;Check(Command(9,UINT32_MAX).code==0&&op::testDeepScans==scans&&op::testPins==1,"same successful nonce is never executed twice");
    Check(Command(9,18).code==3&&op::moved==0&&op::receipt.outcome==script_expansion::Rejected,"already moved orbs cannot produce a new success");
    Setup(256);Check(Command(32).code==0&&op::moved==32,"full capacity remains bounded to32 requested moves");Snap();Check(shared.values[931]==224,"remaining eligible count includes full verified partition");
    Check(op::testNodeVisits<=256*35,"explicit maximum request has bounded scans");
    Setup(2);Check(Command(32).code==0&&op::moved==2&&op::requested==32,"useful partial availability confirms only actual two positions");
    Setup(0);Check(Command().code==3&&!op::moved&&!op::testPins,"empty valid pool is a rejected no-op");
    Setup(1);op::receipt.serial=UINT32_MAX;Check(Command(1,UINT32_MAX).code==0&&op::receipt.serial==1&&op::receipt.nonce==UINT32_MAX,"serial wraps past zero, full uint32 nonce retained");
    Setup(1);At<unsigned>(Player+1696)=Enc(g_base+0x60000);Check(Command(1).code==0&&Field<Vector>(Node(0)).x==1000,"native child predicate selects alternate player coordinates");
    Setup(9);At<int>(Player+3552)=6;Check(Command(32).code==0&&op::moved==7&&Field<Vector>(Node(0)).x==500&&Field<Vector>(Node(1)).x==700,"Anti Form skips both HP kinds and moves other seven");
    Setup(1);const float height=At<float>(0x5C7394);Field<Vector>(Node(0))={260,200-height,300,1};Check(Command(1).code==0,"exact160 movement boundary admitted");
    Setup(1);Field<Vector>(Node(0))={259.99f,200-height,300,1};Check(Command(1).code==3,"below160 movement threshold rejects no-op");}
void InvalidArguments(){Setup();for(double v:{0.,-1.,33.,1.5,double(NAN),double(INFINITY)})Check(Command(v).code==2&&!op::receipt.serial,"invalid amount never publishes request or writes");
    for(double v:{-1.,.5,4294967296.,double(NAN),double(INFINITY)})Check(Command(1,v).code==2&&!op::receipt.serial,"nonce is exact bounded uint32");
    for(unsigned i=2;i<8;++i){double a[8]={1,17};a[i]=1;TrainerResult r{};OrbPullHandle(Context(),930,a,r);Check(r.code==2&&!op::receipt.serial,"reserved arguments rejected");}
    TrainerResult r{};Check(OrbPullHandle(Context(),930,nullptr,r)&&r.code==2,"null argument array rejected");
    for(unsigned slot=931;slot<=939;++slot)Check(OrbPullHandle(Context(),slot,nullptr,r)&&r.code==1,"readout slots cannot mutate");
    Check(!OrbPullHandle(Context(),929,nullptr,r)&&!OrbPullHandle(Context(),940,nullptr,r),"foreign slots untouched");}
void Admission(){
    for(unsigned n=0;n<42;++n){Setup();switch(n){
        case 0:At<BYTE>(kSceneReadyRva)=0;break;case 1:At<int>(Status)=0;break;case 2:At<unsigned>(Status+616)=0;break;
        case 3:At<int>(0x716884)=2;break;case 4:shared.hostHeartbeat=clockNow-5001;break;case 5:script_expansion::testControllable=false;break;
        case 6:At<unsigned>(op::WorkerGroup)=1;break;case 7:At<uintptr_t>(op::ManagerGlobal)=0;break;
        case 8:At<unsigned>(Manager)=Enc(g_base+0x750300);break;case 9:At<unsigned>(Manager+4)=Enc(g_base+Player);break;
        case 10:At<unsigned>(Manager+288)=0x10000000;break;case 11:At<unsigned>(Manager+2488)=4;break;
        case 12:At<unsigned>(Player+2704)=0;break;case 13:At<unsigned>(Manager+2704)=Enc(g_base+Player);break;
        case 14:At<unsigned>(Manager+2704)=0x80000000;break;case 15:At<uintptr_t>(Heap)=0;break;
        case 16:At<uintptr_t>(Pool-8)=g_base+Heap+16;break;case 17:At<unsigned>(Pool-16)=48;break;
        case 18:At<unsigned>(Pool-16)|=1;break;case 19:At<uintptr_t>(Heap+72)=g_base+Pool+32;break;
        case 20:At<unsigned>(Pool+8)=1;break;case 21:At<unsigned>(Pool+12)=15;break;
        case 22:At<uintptr_t>(Pool+32)=0;break;case 23:At<uintptr_t>(Pool+40)=0;break;
        case 24:At<uint64_t>(Pool+72)=231;break;case 25:At<uint64_t>(Pool+80)=255;break;
        case 26:At<int>(Pool+48)=-1;break;case 27:At<int>(Pool+48)=257;break;
        case 28:At<uintptr_t>(Pool+64)+=4;break;case 29:At<uintptr_t>(Buffer-8)=0;break;
        case 30:At<unsigned>(Buffer-16)=48;break;case 31:At<unsigned>(Pool+92)=257;break;
        case 32:At<unsigned>(Player+1696)=0x80000000;break;case 33:At<Vector>(Player+1648).w=0;break;
        case 34:At<Vector>(Player+1648).x=NAN;break;case 35:At<Vector>(Player+1648).z=1000001;break;
        case 36:op::testObserver=false;break;case 37:op::testSourceAlive=false;break;
        case 38:At<HANDLE>(0x8BAFC0)=nullptr;break;case 39:At<HANDLE>(0x8BAFC0)=INVALID_HANDLE_VALUE;break;
        case 40:g_gameThread++;break;case 41:command_challenge::bridgeBase++;break;}
        Check(Command().code==3&&!op::moved&&(op::receipt.outcome==script_expansion::Rejected||n>=40),"invalid scene, owner, heap, worker, mutex or shape rejected");
        Check(Field<Vector>(Node(0)).x==500&&op::testPins==op::testUnpins,"admission failure changes no orb and retains no ownership");}
    Setup();for(const auto& p:op::orb_pins::Code){At<BYTE>(p.rva+p.size-1)^=1;Check(Command(3,0).code==3&&!op::moved,"every copied native body guards admission");At<BYTE>(p.rva+p.size-1)^=1;}
    for(unsigned i=0;i<sizeof(op::orb_pins::Definitions);++i){At<BYTE>(0x5C7390+i)^=1;Check(Command(3,0).code==3&&!op::moved,"every original definition byte guards admission");At<BYTE>(0x5C7390+i)^=1;}
    for(unsigned i=0;i<_countof(op::orb_pins::PoolTargets);++i){At<uintptr_t>(op::orb_pins::PoolVtable+8*i)++;Check(Command(3,0).code==3,"all pool virtual methods checked");At<uintptr_t>(op::orb_pins::PoolVtable+8*i)--;}
    Setup();DWORD old=0;VirtualProtect(reinterpret_cast<void*>(g_base+Buffer),256*(232+4),PAGE_READONLY,&old);Check(Command().code==3,"read-only orb buffer rejected before write");
    Setup();VirtualProtect(reinterpret_cast<void*>(g_base+Pool),96,PAGE_READONLY,&old);Check(Command().code==3,"read-only pool ownership block rejected");}
void Partition(){for(unsigned n=0;n<15;++n){Setup();switch(n){
    case 0:Field<unsigned>(Free())=256;break;case 1:Field<unsigned>(Free(),4)=Field<unsigned>(Free());break;
    case 2:Field<unsigned>(Free())=0;break;case 3:At<int>(Pool+48)--;break;case 4:At<int>(Pool+48)++;break;
    case 5:At<uintptr_t>(Pool+16)=Node(0)+1;break;case 6:At<uintptr_t>(Pool+16)=Node(256);break;
    case 7:At<uintptr_t>(Pool+24)=Node(1);break;case 8:Field<unsigned>(Node(2),36)=Enc(Node(0));break;
    case 9:Field<unsigned>(Node(1),36)=Enc(Node(1));break;case 10:Field<unsigned>(Node(1),36)=0x80000000;break;
    case 11:Field<unsigned>(Node(1),28)=Enc(g_base+Pool+16);break;case 12:Field<uintptr_t>(Node(2),88)=g_base+Player;break;
    case 13:At<uintptr_t>(Pool+16)=0;break;case 14:Field<unsigned>(Node(0),36)=Enc(Node(2));break;}
    Check(Command().code==3&&!op::moved&&op::testNodeVisits<=256,"invalid free/list partition rejected with bounded visits");}
    Setup(256);Field<unsigned>(Node(255),36)=Enc(Node(0));Check(Command().code==3&&op::testNodeVisits==256,"capacity-cycle terminates at256, no mutation");}
void Eligibility(){for(unsigned n=0;n<17;++n){Setup(1);switch(n){
    case 0:Field<BYTE>(Node(0),20)=9;break;case 1:Field<unsigned>(Node(0),16)=Enc(g_base+0x413A80);break;
    case 2:Field<unsigned>(Node(0),40)=3;break;case 3:Field<uintptr_t>(Node(0),72)=g_base+Player;break;
    case 4:Field<BYTE>(Node(0),25)=0;break;case 5:Field<BYTE>(Node(0),26)=0;break;
    case 6:Field<BYTE>(Node(0),65)=1;break;case 7:Field<BYTE>(Node(0),65)=31;break;
    case 8:Field<float>(Node(0),60)=11.999f;break;case 9:Field<float>(Node(0),60)=NAN;break;
    case 10:Field<uintptr_t>(Node(0),80)=g_base+0x5C73A0;break;case 11:Field<Vector>(Node(0)).w=0;break;
    case 12:Field<Vector>(Node(0)).z=INFINITY;break;case 13:Field<Vector>(Node(0)).y=-1000001;break;
    case 14:At<int>(Player+3552)=6;break;case 15:Field<unsigned>(Node(0),16)=0x80000000;break;
    case 16:Field<BYTE>(Node(0),65)=0;break;}
    Check(Command(1).code==3&&!op::moved&&op::receipt.outcome==script_expansion::Rejected,"ineligible ordinary entry is a rejected no-op");}
    Setup(2);Field<BYTE>(Node(0),65)=1;Check(Command(1).code==0&&op::moved==1&&Field<Vector>(Node(0)).x==500&&Field<Vector>(Node(1)).x==100,"eligible later node selected without touching unsafe first entry");}
void Mutate(unsigned index){if(index!=atIndex)return;switch(mutation){
    case 1:At<BYTE>(0x717009)++;break;case 2:op::testGeneration++;break;case 3:op::testSourceAlive=false;break;
    case 4:At<Vector>(Player+1648).x++;break;case 5:At<unsigned>(op::WorkerGroup)=1;break;
    case 6:At<uintptr_t>(Pool+24)=Node(1);break;case 7:Field<unsigned>(Free(),4)=Field<unsigned>(Free());break;
    case 8:Field<unsigned>(Node(2),36)=0x80000000;break;case 9:Field<float>(Node(index),60)+=1;break;
    case 10:Field<uintptr_t>(Node(index),72)=g_base+Player;break;case 11:OrbPullReset(Context());break;
    case 12:RaiseException(0xE0425430,0,0,nullptr);break;case 13:{DWORD old=0;VirtualProtect(reinterpret_cast<void*>(g_base+Buffer),256*(232+4),PAGE_READONLY,&old);break;}
    case 14:Check(Command(1,99).code==3&&op::receipt.nonce==17,"reentrant dispatch cannot replace receipt or run another batch");break;
    case 15:At<uintptr_t>(0x9BA920)=g_base+Heap+16;break;case 16:At<uintptr_t>(0x716868)=g_base+Scheduler+16;break;
    case 17:command_challenge::bridge++;break;case 18:At<uintptr_t>(op::ManagerGlobal)=0;break;
    case 19:Field<uintptr_t>(Node(2),88)=g_base+Player;break;case 20:At<unsigned>(Pool-16)=48;break;
    case 21:At<int>(Player+3552)=6;break;case 22:Field<float>(g_base+0x5C7390+16*index,4)+=1;break;}}
bool Catch(){__try{Command();}__except(GetExceptionCode()==0xE0425430?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){return true;}return false;}
bool CatchWire(){__try{Wire();}__except(GetExceptionCode()==0xE0425430?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){return true;}return false;}
void Transitions(){for(unsigned m=1;m<=22;++m){for(unsigned index:{0u,1u}){Setup();mutation=m;atIndex=index;op::testBeforeWrite=Mutate;
        const bool fault=Catch();Check(fault==(m==12),"only explicit injected exception escapes to bridge boundary");
        const unsigned expected=m==14?3:index;Check(op::moved==expected,"partial failure records exactly committed positions");
        Check(op::receipt.outcome==(m==14?script_expansion::Completed:(m==1||m==15||m==16?script_expansion::SceneEnded:script_expansion::Changed)),"terminal receipt distinguishes scene change, changed and complete");
        Check(!op::busy&&op::testPins==op::testUnpins,"all exits balance lifetime pin and request state");
        Check(WaitForSingleObject(engineMutex,0)==WAIT_OBJECT_0,"all exits release native mutex");ReleaseMutex(engineMutex);
        if(m!=14&&m!=17){const auto scans=op::testDeepScans;Check(Command().code==3&&op::testDeepScans==scans,"uncertain or failed nonce never automatically retries");}
    }}
    Setup();mutation=12;op::testBeforeWrite=Mutate;Check(CatchWire()&&op::receipt.outcome==script_expansion::Changed,"frame-level SEH propagates with terminal changed receipt");}
void Receipts(){Setup(3);Check(Command(1,17).code==0&&op::moved==1,"first request completes one existing orb");
    const unsigned scans=op::testDeepScans,serial=op::receipt.serial;Check(Command(2,17).code==3&&op::testDeepScans==scans&&op::receipt.serial==serial&&op::moved==1,"same nonce with changed amount cannot replay a different request");
    command_challenge::bridge++;Snap();Check(op::receipt.serial==0&&op::receipt.outcome==script_expansion::Never&&shared.values[934]==0&&shared.values[937]==0,"new bridge cannot republish old completed receipt");
    Check(Command(1,17).code==0&&op::moved==1&&op::testPins==2&&Field<Vector>(Node(1)).x==100,"same numeric nonce in a new bridge executes new useful work");
    Setup(3);Check(Command(1,0).code==0&&Command(1,0).code==0&&op::testPins==2&&Field<Vector>(Node(1)).x==100,"manual noncezero remains explicit repeated one-shot requests");
    Setup();mutation=9;op::testBeforeWrite=Mutate;Check(Command().code==3&&op::receipt.outcome==script_expansion::Changed,"changed request creates a correlated terminal receipt");
    op::testBeforeWrite=nullptr;OrbPullReset(Context());const unsigned oldScans=op::testDeepScans;
    Check(Command().code==3&&op::testDeepScans==oldScans,"reset never clears failed replay guard within one bridge");
    Check(Command(3,18).code==0&&op::moved==3,"fresh explicit nonce may proceed after transient mutation settles");
    Setup();op::testBeforeWrite=Mutate;mutation=12;atIndex=1;Check(Catch()&&op::moved==1,"fault after first write preserves committed movement count");
    BestEffortTrainerFailureReset();Check(op::receipt.outcome==script_expansion::Changed&&op::moved==1&&!op::busy,"production failure cleanup never erases partial receipt or invents rollback");
    Setup();shared.commandId=1930;shared.commandIssuedAt=clockNow-8000;shared.arguments[0]=3;shared.arguments[1]=17;++shared.requestSequence;TrainerFrame();
    Check(shared.resultCode==4&&shared.responseSequence==shared.requestSequence&&!op::moved&&!op::receipt.serial,"expired wire request cannot move orbs or create receipt");
    Setup();shared.commandId=1930;shared.commandIssuedAt=clockNow;shared.arguments[0]=NAN;++shared.requestSequence;TrainerFrame();
    Check(shared.resultCode==2&&!op::moved&&!op::receipt.serial,"wire finite-number guard rejects before handler");}
void Cache(){Setup(3);Snap();Check(shared.values[931]==3&&shared.values[935]==1&&op::testDeepScans==1,"fresh readiness uses one bounded complete scan");
    for(unsigned i=0;i<1000;++i)OrbPullTick(Context());Check(op::testDeepScans==1,"one thousand idle ticks perform zero scans");
    script_expansion::testNow+=499;clockNow+=499;Snap();Check(op::testDeepScans==1,"readiness scan cached below500ms");
    script_expansion::testNow++;clockNow++;Snap();Check(op::testDeepScans==2,"readiness refresh at500ms");
    const unsigned scans=op::testDeepScans;At<unsigned>(op::WorkerGroup)=1;Snap();Check(shared.values[935]==0&&op::testDeepScans==scans,"worker activity invalidates readiness immediately without scan");
    At<unsigned>(op::WorkerGroup)=0;Snap();Check(shared.values[935]==1&&op::testDeepScans==scans+1,"restored quick context requires fresh scan");
    At<int>(Status)=0;Snap();Check(shared.values[935]==0,"dead player invalidates cached readiness immediately");
    Setup();Snap();Field<unsigned>(Free(),4)=Field<unsigned>(Free());Check(Command().code==3&&!op::moved,"cached hint cannot bypass full command-time partition check");
    Setup();Snap();At<BYTE>(0x717009)++;Snap();Check(op::testDeepScans==2,"room change discards cached pool observation");
    Setup();Snap();OrbPullReset(Context());Check(!op::cache.valid&&op::resetEpoch==1,"reset invalidates read-only cache without storing actor pointers");
    Setup();Field<unsigned>(Free(),4)=Field<unsigned>(Free());Snap();Check(!op::cache.valid&&op::cache.known&&op::testDeepScans==1,"negative complete-pool observation is cached");
    for(unsigned i=0;i<499;++i){++clockNow;++script_expansion::testNow;Snap();}
    Check(op::testDeepScans==1&&shared.values[935]==0,"negative readiness is not rescanned every snapshot");
    Field<unsigned>(Free(),4)=4;++clockNow;++script_expansion::testNow;Snap();Check(op::testDeepScans==2&&shared.values[935]==1,"negative cache refreshes at500ms and admits repaired partition");
    Field<unsigned>(Free(),4)=Field<unsigned>(Free());OrbPullReset(Context());Snap();const unsigned negativeScans=op::testDeepScans;
    At<unsigned>(op::WorkerGroup)=1;Snap();At<unsigned>(op::WorkerGroup)=0;Snap();Check(op::testDeepScans==negativeScans+1,"quick context loss discards negative cache immediately");
    OrbPullCapabilities();for(unsigned i=930;i<=939;++i)Check((shared.supportedCapabilities[i/64]&(uint64_t(1)<<(i%64)))!=0,"every shipping orb slot advertised");}
struct LockState{HANDLE acquired,release;bool abandon;};
DWORD WINAPI Locker(void* p){auto& state=*static_cast<LockState*>(p);WaitForSingleObject(engineMutex,INFINITE);SetEvent(state.acquired);
    if(!state.abandon){WaitForSingleObject(state.release,INFINITE);ReleaseMutex(engineMutex);}return 0;}
void LockContention(){for(bool abandon:{false,true}){Setup();LockState s{CreateEventW(nullptr,TRUE,FALSE,nullptr),CreateEventW(nullptr,TRUE,FALSE,nullptr),abandon};
    HANDLE t=CreateThread(nullptr,0,Locker,&s,0,nullptr);WaitForSingleObject(s.acquired,INFINITE);if(abandon)WaitForSingleObject(t,INFINITE);
    Check(Command().code==3&&!op::moved,"busy or abandoned native mutex rejects nonblockingly");
    if(!abandon)SetEvent(s.release);WaitForSingleObject(t,INFINITE);CloseHandle(t);CloseHandle(s.acquired);CloseHandle(s.release);
    Check(Command(3,18).code==0&&op::moved==3,"fresh explicit request works after balanced mutex recovery");}}
}
int main(){g_base=reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr,kImageSize,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));engineMutex=CreateMutexW(nullptr,FALSE,nullptr);
    if(!g_base||!engineMutex)return 2;Positive();InvalidArguments();Admission();Partition();Eligibility();Transitions();Receipts();Cache();LockContention();
    printf("OrbPullTests: %u checks, %u failures\n",checks,failures);CloseHandle(engineMutex);VirtualFree(reinterpret_cast<void*>(g_base),0,MEM_RELEASE);return failures?1:0;}
