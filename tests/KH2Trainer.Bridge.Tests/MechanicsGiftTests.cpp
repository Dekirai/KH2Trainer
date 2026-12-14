#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define KH2DEV_PAYLOAD_TESTS
#define KH2_SCRIPT_EXPANSION_TESTS
#define KH2_MECHANICS_GIFT_TESTS
#include "../../src/KH2Trainer.Bridge/TrainerBridge.cpp"
namespace {
// Include directly until/unless the shared production integration includes it.
#include "../../src/KH2Trainer.Bridge/MechanicsGiftFeatures.inl"
namespace gift=mechanics_gift;
using gift::Field;
unsigned checks=0,failures=0,factoryCalls=0,initCalls=0,messageCalls=0,factoryMode=0,messageMode=0;
SharedState shared{};HANDLE semaphore=nullptr,engineMutex=nullptr;
constexpr uintptr_t Player=0x10000,Status=0x20000,ObjectTable=0x30000,ModelBar=0x40000,MissionBar=0x60000;
constexpr uintptr_t Script=0x61000,Cache=0x70000,Scheduler=0x80000,MissionDescriptor=0x90000,Vm=0xA0000;
constexpr uintptr_t Wrapper=0xB0000,FieldHeap=0x1000000,GiftBase=0x2000000;
uintptr_t created[3]{};
void Check(bool v,const char* s){++checks;if(!v){++failures;printf("FAIL %s\n",s);}}
uint32_t Enc(uintptr_t p){const uintptr_t region=p&~uintptr_t(0x1FFFFFF);
    for(unsigned i=1;i<64;++i){auto& v=At<uintptr_t>(0x2B0D720+8*i);if(!v||v==region){v=region;return 0x80000000u|(i<<25)|uint32_t(p&0x1FFFFFF);}}abort();}
TrainerContext Context(){TrainerContext c{};c.base=g_base;c.player=g_base+Player;c.status=g_base+Status;c.sceneReady=true;return c;}
void Heap(uintptr_t p,uintptr_t end){Field<uintptr_t>(p)=g_base+0x5B2BB0;Field<uintptr_t>(p,64)=p+128;Field<uintptr_t>(p,72)=end;
    Field<uintptr_t>(p,96)=end;Field<unsigned>(p,112)=32;Field<uintptr_t>(p,120)=p;}
uintptr_t Block(uintptr_t heap,SIZE_T size){const uintptr_t h=heap+128;const SIZE_T extent=((size+15)&~SIZE_T(15))+48;
    Field<uintptr_t>(heap,96)=h;Field<uintptr_t>(heap,80)=extent;Field<uintptr_t>(heap,88)=h;
    Field<uintptr_t>(h)=Field<uintptr_t>(heap,72);Field<uintptr_t>(h,8)=heap+96;Field<unsigned>(h,16)=static_cast<unsigned>(extent);
    Field<uintptr_t>(h,24)=heap;Field<uint64_t>(h,extent-16)=0xDEADBEEFDEADBEEFULL;Field<uint64_t>(h,extent-8)=0x0123456787654321ULL;return h+32;}
uintptr_t __fastcall Factory(unsigned id,const gift::Vector* position,float yaw){
    ++factoryCalls;Check(id==2179&&position->x==100&&position->y==160&&position->z==300&&position->w==1&&yaw==0,
        "fixed native factory receives only gift2179 and admitted player position");
    if(factoryMode==1||(factoryMode==2&&factoryCalls==2))return 0;
    if(factoryMode==3)return g_base+Player;
    if(factoryMode==4)RaiseException(0xE0425155,0,0,nullptr);
    const uintptr_t a=g_base+GiftBase+(factoryCalls-1)*0x10000;created[factoryCalls-1]=a;
    Field<unsigned>(a)=Enc(g_base+gift::gift_pins::Descriptor);Field<unsigned>(a,4)=Enc(a);Field<unsigned>(a,8)=Enc(g_base+ObjectTable+8);
    Field<unsigned>(a,12)=Enc(g_base+gift::gift_pins::ScatterDescriptor);Field<unsigned>(a,1736)=0x40004;
    Field<unsigned>(a,288)=2;Field<uintptr_t>(a,2336)=g_base+ModelBar;Field<float>(a,2996)=1;
    Field<unsigned>(a,2704)=Enc(At<uintptr_t>(0x2A171C8));At<uintptr_t>(0x2A171C8)=a;
    if(factoryMode!=13)++At<uint16_t>(Cache+2);
    if(factoryMode==5)At<BYTE>(0x717009)++;
    if(factoryMode==6)++gift::testGeneration;
    if(factoryMode==7)Field<unsigned>(a,8)=Enc(g_base+ObjectTable+104);
    if(factoryMode==8)At<unsigned>(a-g_base+2704)=0xFE000000;
    if(factoryMode==9)At<int>(Player+3360)++;
    if(factoryMode==14)At<int>(mission_features::kStorage+408)++;
    return a;
}
intptr_t __fastcall Init(uintptr_t descriptor,uintptr_t actor){++initCalls;
    Check(descriptor==g_base+gift::gift_pins::Descriptor,"original gift descriptor supplies init");
    if(factoryMode==10)RaiseException(0xE0425156,0,0,nullptr);
    if(factoryMode!=11)Field<unsigned>(actor,2488)|=0x80;
    if(factoryMode==12)At<BYTE>(0x717009)++;
    return 0;
}
char __fastcall Message(unsigned id,unsigned count){++messageCalls;
    Check(id==80&&count==gift::delivered&&At<int>(Player+3360)==5-int(count),"normal message observes stock already debited");
    if(messageMode==1)RaiseException(0xE0425157,0,0,nullptr);
    if(messageMode!=2)At<int>(mission_features::kStorage+408)-=count;
    if(messageMode==3)At<BYTE>(0x717009)++;
    if(messageMode==4)++gift::testGeneration;
    if(messageMode==5)MechanicsGiftReset(Context());
    return 1;
}
void Setup(){
    ZeroMemory(reinterpret_cast<void*>(g_base),kImageSize);ZeroMemory(&shared,sizeof(shared));g_shared=&shared;g_gameThread=GetCurrentThreadId();g_disabled=0;
    script_expansion::testNow=GetTickCount();if(!script_expansion::testNow)script_expansion::testNow=1;shared.hostHeartbeat=script_expansion::testNow;
    script_expansion::testControllable=true;command_challenge::randomAttempted=true;command_challenge::bridgeBase=g_base;command_challenge::bridge=0x1234567887654321ULL;
    gift::receipt={};gift::requested=gift::delivered=gift::resetEpoch=0;gift::busy=false;gift::testPins=gift::testUnpins=gift::testDeepScans=0;
    gift::testObserver=gift::testSourceAlive=true;gift::testGeneration=1;gift::testFactory=Factory;gift::testInit=Init;gift::testMessage=Message;
    factoryCalls=initCalls=messageCalls=factoryMode=messageMode=0;for(auto& a:created)a=0;
    for(const auto& p:gift::gift_pins::Code)memcpy(reinterpret_cast<void*>(g_base+p.rva),p.bytes,p.size);
    for(const auto& p:mission_event_features::code)memcpy(reinterpret_cast<void*>(g_base+p.rva),p.bytes,p.size);
    At<uintptr_t>(gift::gift_pins::Descriptor)=g_base+gift::gift_pins::Vtable;
    for(unsigned i=0;i<_countof(gift::gift_pins::DescriptorTargets);++i)At<uintptr_t>(gift::gift_pins::Vtable+8*i)=g_base+gift::gift_pins::DescriptorTargets[i];
    At<uintptr_t>(0x750D30)=g_base+0x750950;At<uintptr_t>(0x750950)=g_base+0x5CCEB8;At<uintptr_t>(0x5CCEC8)=g_base+0x409AC0;
    At<uintptr_t>(0x750D30+12*8)=g_base+gift::gift_pins::ScatterDescriptor;At<uintptr_t>(gift::gift_pins::ScatterDescriptor)=g_base+gift::gift_pins::ScatterVtable;
    At<uintptr_t>(gift::gift_pins::ScatterVtable+8)=g_base+0x3F8950;
    At<BYTE>(0x717008)=14;At<BYTE>(0x9BA8D0)=1;At<int>(0x716884)=1;At<uintptr_t>(0x716868)=g_base+Scheduler;At<uintptr_t>(0x9BA888)=g_base+Scheduler;
    At<uintptr_t>(0x2A105D0)=g_base+Player;At<unsigned>(Player)=Enc(g_base+0x750300);At<uintptr_t>(0x750300)=g_base+0x5CBA28;At<uintptr_t>(0x5CBA28+96)=g_base+0x3B3030;
    At<unsigned>(Player+1736)=0x1000080;At<int>(Player+3360)=5;At<gift::Vector>(Player+1648)={100,200,300,1};
    At<uintptr_t>(Player+1472)=g_base+Status;At<int>(Status)=At<int>(Status+4)=100;At<unsigned>(Status+616)=Enc(g_base+Player);
    At<uintptr_t>(0x2A171C8)=g_base+Player;
    At<uintptr_t>(0x2A25030)=g_base+ObjectTable;At<int>(ObjectTable+4)=1;memcpy(reinterpret_cast<void*>(g_base+ObjectTable+8),gift::gift_pins::Object,96);
    At<unsigned>(ModelBar)=0x01524142;At<unsigned>(ModelBar+4)=3;
    for(unsigned i=0;i<3;++i){const auto& e=gift::gift_pins::ModelEntries[i];const uintptr_t at=ModelBar+16+16*i;
        At<uint16_t>(at)=e.type;At<uint16_t>(at+2)=e.link;At<unsigned>(at+4)=e.tag;At<unsigned>(at+8)=Enc(g_base+ModelBar+e.offset);At<unsigned>(at+12)=e.size;}
    At<uintptr_t>(mission_features::kMission)=g_base+mission_features::kStorage;
    At<uintptr_t>(mission_features::kDescriptor)=g_base+MissionDescriptor;
    const uintptr_t mission=g_base+mission_features::kStorage;
    Field<unsigned>(mission)=222;Field<unsigned>(mission,4)=1;Field<uintptr_t>(mission,8)=g_base+MissionDescriptor;
    Field<uintptr_t>(mission,96)=g_base+MissionBar;Field<int>(mission,1072)=1;Field<int>(mission,1048)=1;Field<uintptr_t>(mission,976)=mission+352;
    Field<uintptr_t>(mission+352)=g_base+0x5C4248;Field<unsigned>(mission+352,24)=5;Field<int>(mission+352,28)=0;
    Field<int>(mission+352,36)=50;Field<int>(mission+352,56)=5;
    At<uintptr_t>(0x5C4248+32)=g_base+0x3FA4C0;At<uintptr_t>(0x5C4248+40)=g_base+0x3FA1D0;
    At<unsigned>(MissionBar)=0x01524142;At<unsigned>(MissionBar+4)=1;At<uint16_t>(MissionBar+16)=3;
    At<unsigned>(MissionBar+24)=Enc(g_base+Script);At<unsigned>(MissionBar+28)=sizeof(gift::gift_pins::MissionScript);
    memcpy(reinterpret_cast<void*>(g_base+Script),gift::gift_pins::MissionScript,sizeof(gift::gift_pins::MissionScript));
    At<uintptr_t>(0x2AE5D88)=g_base+Vm;At<uintptr_t>(Vm)=g_base+Script;
    At<uintptr_t>(0x29F33C8)=g_base+Cache;
    for(unsigned i=0;i<2;++i){const uintptr_t c=Cache+128*i;At<BYTE>(c+1)=3;At<uint16_t>(c+2)=1;At<int>(c+72)=10+i;}
    strcpy_s(reinterpret_cast<char*>(g_base+Cache+4),68,"obj/PRIZE_BOX_NM.mdlx");At<uintptr_t>(Cache+88)=g_base+ModelBar;At<unsigned>(Cache+112)=Enc(g_base+Cache+128);
    strcpy_s(reinterpret_cast<char*>(g_base+Cache+132),68,"msn/us/NM00_MS202.bar");At<uintptr_t>(Cache+216)=g_base+MissionBar;
    At<int>(0x74A8E0)=20;for(unsigned i=0;i<20;++i)At<int>(0x74A890+4*i)=i;
    for(unsigned i=0;i<16;++i)At<int>(0x2AE6ED0+96*i)=-1;
    At<uintptr_t>(0x5B2BB8)=g_base+0x19C2B0;At<uintptr_t>(0x5B2BC0)=g_base+0x19C470;
    Heap(g_base+FieldHeap,g_base+FieldHeap+0x100000);At<uintptr_t>(0x9BA920)=At<uintptr_t>(0x2A250A0)=g_base+FieldHeap;
    At<uintptr_t>(0xAC0FD8)=g_base+Wrapper;At<HANDLE>(Wrapper+8)=semaphore;At<HANDLE>(0x8BAFC0)=engineMutex;
    At<float>(0x2A0F7DC)=100;At<float>(0x2A0F830)=20;
}
TrainerResult Command(double amount=1,double nonce=17){double args[8]{amount,nonce};TrainerResult r{};
    Check(MechanicsGiftHandle(Context(),750,args,r),"gift command handled");return r;}
bool CatchDrop(){bool caught=false;__try{gift::Drop(Context(),1,17);}__except(EXCEPTION_EXECUTE_HANDLER){caught=true;}return caught;}
void Positive(){
    Setup();gift::Proposal p{};const auto list=reinforcement::ReadList();
    Check(gift::Hint(Context(),p),"real shape provides cheap ready hint");Check(gift::Admission(Context(),p,list),"full original object/cache/heap/mission admission is usable");
    Check(Command(1).code==0&&factoryCalls==1&&initCalls==1&&messageCalls==1,"one gift delivered using native factory/init/message path");
    Check(At<int>(Player+3360)==4&&At<int>(mission_features::kStorage+408)==4,"only confirmed gift decrements held and mission counts");
    Check(gift::receipt.outcome==script_expansion::Completed&&gift::delivered==1&&gift::testPins==gift::testUnpins,"delivery receipt is complete and temporary source ownership released");
    Check(created[0]&&reinforcement::ReadList().Contains(created[0])&&(Field<unsigned>(created[0],2488)&0x80),"created box stays on native list with native scatter/init state");
    const unsigned calls=factoryCalls;MechanicsGiftReset(Context());MechanicsGiftTick(Context());
    Check(factoryCalls==calls&&reinforcement::ReadList().Contains(created[0]),"reset/tick never remove native-owned world gifts or restore stock");
    MechanicsGiftSnapshot(Context());Check(shared.values[751]==4&&shared.values[753]==2&&shared.values[754]==17&&shared.values[757]==1&&shared.values[758]==1,"snapshot correlates exact nonce and actual delivered count");
    Check(shared.values[759]==0x87654321u&&shared.values[760]==0x12345678u,"receipt identifies current bridge instance");
    Check(Command(1).code==0&&factoryCalls==calls&&messageCalls==1,"same nonce never redelivers a one-shot effect");
    Setup();Check(Command(3).code==0&&gift::delivered==3&&factoryCalls==3&&messageCalls==1,"manual batch bounded to three uses one native aggregate loss message");
    Setup();At<uint16_t>(Cache+2)=65531;Check(Command(3).code==0&&At<uint16_t>(Cache+2)==65534&&gift::delivered==3,
        "reserved three-reference headroom remains usable throughout the whole manual batch");
    Setup();factoryMode=2;Check(Command(3).code==0&&gift::delivered==1&&At<int>(Player+3360)==4&&messageCalls==1,"partial factory exhaustion reports only confirmed delivered units");
    Setup();factoryMode=1;Check(Command().code==3&&!gift::delivered&&At<int>(Player+3360)==5&&!messageCalls,"null factory result preserves all stock and never announces loss");
    Check(gift::receipt.outcome==script_expansion::Rejected&&gift::receipt.nonce==17&&gift::receipt.serial==1,"rejection has correlated serial/nonce receipt");
    Setup();gift::receipt.serial=UINT32_MAX;Check(Command().code==0&&gift::receipt.serial==1,"receipt serial wraps without zero");
}
void Negative(){
    for(unsigned bad=0;bad<25;++bad){Setup();switch(bad){
        case 0:At<BYTE>(0x717008)=2;break;case 1:At<int>(Player+3360)=0;break;case 2:At<int>(Player+3360)=-1;break;
        case 3:At<BYTE>(Script+100)^=1;break;case 4:At<int>(mission_features::kStorage+1072)=0;break;
        case 5:At<BYTE>(Cache+1)=2;break;case 6:At<uint16_t>(Cache+2)=65532;break;
        case 7:At<unsigned>(Cache+240)=Enc(g_base+Cache);break;case 8:At<unsigned>(Cache+240)=0xFE000000u;break;
        case 9:At<uint16_t>(ModelBar+16)=3;break;case 10:At<unsigned>(ModelBar+24)=0;break;
        case 11:At<unsigned>(ObjectTable+8+72)=0;break;case 12:At<BYTE>(0x3F8010)^=1;break;
        case 13:At<uintptr_t>(gift::gift_pins::Vtable+8)++;break;case 14:gift::testObserver=false;break;
        case 15:At<int>(mission_features::kStorage+408)=0;break;case 16:At<int>(0x74A8E0)=21;break;
        case 17:At<int>(0x74A890+4)=0;break;case 18:At<uintptr_t>(0x2AE5D88)=0;break;
        case 19:At<uintptr_t>(0x5CBA28+96)=g_base+0x3F8010;break;case 20:At<uintptr_t>(0x2A25048)=1;break;
        case 21:At<uintptr_t>(FieldHeap+72)=g_base+FieldHeap+4096;At<uintptr_t>(FieldHeap+96)=g_base+FieldHeap+4096;break;
        case 22:At<HANDLE>(0x8BAFC0)=INVALID_HANDLE_VALUE;break;case 23:At<unsigned>(Player+2704)=0xFE000000u;break;
        case 24:At<uintptr_t>(0x2AE5D88+16)=g_base+Vm;break;}
        Check(Command().code==3&&!factoryCalls&&!messageCalls,"bad context/resource/code/ownership rejects before native spawn");
        Check(gift::receipt.outcome==script_expansion::Rejected&&gift::receipt.nonce==17,"admission failure remains an exact rejected request");}
    Setup();for(double bad:{0.,4.,-1.,1.5,static_cast<double>(NAN)})Check(Command(bad).code==2&&!factoryCalls,"manual amount bounds checked");
    Check(Command(1,-1).code==2&&Command(1,4294967296.0).code==2&&!factoryCalls,"nonce is bounded uint32");
    Setup();Check(Command(3).code==0,"three first gifts delivered");Check(Command(3,18).code==3&&factoryCalls==3,"request cannot invent stock to reach requested amount");
    Setup();WaitForSingleObject(semaphore,0);Check(Command().code==3&&!factoryCalls,"busy nonrecursive heap semaphore rejects without waiting");ReleaseSemaphore(semaphore,1,nullptr);
    Setup();At<uintptr_t>(0x29F33C8)=1;At<uintptr_t>(0x2A171C8)=1;At<uintptr_t>(0x2A250A0)=1;script_expansion::testControllable=false;MechanicsGiftSnapshot(Context());MechanicsGiftTick(Context());
    Check(shared.values[755]==1&&gift::testDeepScans==0,"snapshot/tick deliberately perform no cache/list/heap scans or native work");
}
void Transitions(){
    for(unsigned mode:{3u,5u,6u,7u,8u,9u,11u,12u,13u,14u}){Setup();factoryMode=mode;Check(Command().code==3&&!messageCalls,"unconfirmed shape/scene/generation/init never announces delivery");
        Check(!gift::delivered&&At<int>(Player+3360)==(mode==9?6:5),"no stock write through changed or unconfirmed source");Check(gift::testPins==gift::testUnpins,"failure releases temporary source pin");}
    for(unsigned mode:{4u,10u}){Setup();factoryMode=mode;Check(CatchDrop(),"native factory/init exceptions propagate to bridge boundary");
        Check(gift::receipt.outcome==script_expansion::Changed&&!gift::busy&&gift::testPins==gift::testUnpins,"exception keeps uncertain receipt and balances pin/mutex");
        Check(WaitForSingleObject(engineMutex,0)==WAIT_OBJECT_0,"engine mutex released after exception");ReleaseMutex(engineMutex);}
    for(unsigned mode:{1u,2u,3u,4u,5u}){Setup();messageMode=mode;bool caught=CatchDrop();
        Check(caught==(mode==1),"only simulated native message exception propagates");Check(gift::receipt.outcome!=script_expansion::Completed,"unconfirmed callback result cannot fulfill a reward");
        Check(gift::delivered==1&&At<int>(Player+3360)==4&&created[0]&&reinforcement::ReadList().Contains(created[0]),"callback fault never rolls back committed stock or deletes native-owned gift");
        Check(!gift::busy&&gift::testPins==gift::testUnpins,"callback exit balances temporary source ownership");}
    Setup();const uintptr_t vmHeap=g_base+0x8CC5B0;Heap(vmHeap,g_base+0x8EC5B0);const uintptr_t manager=Block(vmHeap,72);
    Field<uintptr_t>(manager)=g_base+0x5B13E8;Field<uintptr_t>(manager,8)=vmHeap;At<uintptr_t>(0x5B13F0)=g_base+0x14F740;
    At<uintptr_t>(0x9BA888)=At<uintptr_t>(0x2A250A0)=manager;
    Check(Command().code==0,"known VM manager allocator and field-heap allocator forms both admit positive flow");
}
}
int main(){g_base=reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr,kImageSize,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
    semaphore=CreateSemaphoreW(nullptr,1,1,nullptr);engineMutex=CreateMutexW(nullptr,FALSE,nullptr);if(!g_base||!semaphore||!engineMutex)return 2;
    Positive();Negative();Transitions();printf("MechanicsGiftTests: %u checks, %u failures\n",checks,failures);
    CloseHandle(semaphore);CloseHandle(engineMutex);VirtualFree(reinterpret_cast<void*>(g_base),0,MEM_RELEASE);return failures?1:0;}
