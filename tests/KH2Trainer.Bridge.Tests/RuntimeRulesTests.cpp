// Private synthetic image only. Copied original leaves/formation code execute
// in this process; no KH2 process, asset, save or Twitch connection is touched.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
namespace { DWORD clockNow=100000;DWORD WINAPI TestClock(){return clockNow;} }
#define GetTickCount TestClock
#define KH2DEV_PAYLOAD_TESTS
#define KH2_COMMAND_CHALLENGE_TESTS
#define KH2_RUNTIME_RULES_TESTS
#include "../../src/KH2Trainer.Bridge/TrainerBridge.cpp"
#undef GetTickCount
namespace {
namespace rr=runtime_rules;namespace sr=runtime_rules::ship_rules;namespace mr=runtime_rules::mission_rules;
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
TrainerResult Call(unsigned slot,double first=0,double nonce=0){double a[8]={first,nonce};TrainerResult r{};
    Check(RuntimeRulesHandle(Context(),slot,a,r),"runtime rule handler routes owned command");return r;}
void Wire(unsigned command,double first,double nonce=0){shared.commandId=command;shared.commandIssuedAt=clockNow;
    ZeroMemory(shared.arguments,sizeof(shared.arguments));shared.arguments[0]=first;shared.arguments[1]=nonce;++shared.requestSequence;
    TrainerFrame();Check(shared.responseSequence==shared.requestSequence,"production TrainerFrame acknowledges exact sequence");}
bool Valid(unsigned s){return(shared.validValues[s/64]&(uint64_t(1)<<(s%64)))!=0;}
void Snap(){ZeroMemory(shared.validValues,sizeof(shared.validValues));RuntimeRulesSnapshot(Context());}
void __fastcall FormationStub(uintptr_t f,int mode){rr::Field<int>(f,136)=mode;rr::Field<int>(f,168)=mode==5?1:0;}
void __fastcall NoFormation(uintptr_t,int){}
void __fastcall FaultFormation(uintptr_t,int){RaiseException(0xE1234567,0,0,nullptr);}
void __fastcall MutatedFaultFormation(uintptr_t f,int mode){FormationStub(f,mode);RaiseException(0xE1234567,0,0,nullptr);}
void __fastcall SceneFormation(uintptr_t f,int mode){FormationStub(f,mode);At<uintptr_t>(gummi::HeapRva)=0;}
void __fastcall NoRepair(uintptr_t,int){}
void __fastcall FaultRepair(uintptr_t p,int delta){rr::Field<int>(p,76)+=delta;RaiseException(0xE1234567,0,0,nullptr);}
void __fastcall TimerRepair(uintptr_t p,int delta){rr::Field<int>(p,76)+=delta;At<float>(Player+1524)=0;}
void __fastcall SceneRepair(uintptr_t p,int delta){rr::Field<int>(p,76)+=delta;At<int>(gummi::MissionPhaseRva)=14;}
void ForeignCas(){At<float>(mission_features::kStorage+1704)=3;}
void SceneCas(){++At<unsigned>(mission_features::kStorage);}
void FaultCas(){RaiseException(0xE1234567,0,0,nullptr);}
bool FaultCall(unsigned slot,double first,double nonce){__try{Call(slot,first,nonce);}
    __except(GetExceptionCode()==0xE1234567?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){return true;}return false;}
void WireAndReceipts(){
    Setup();
    uint64_t expected[kMaskWordCount]{};
    for(unsigned i=880;i<=896;++i) expected[i/64]|=uint64_t(1)<<(i%64);
    RuntimeRulesCapabilities();
    Check(!memcmp(shared.supportedCapabilities,expected,sizeof(expected)),
        "the runtime rules publisher owns exactly 880 through 896");
    ZeroMemory(shared.supportedCapabilities,sizeof(shared.supportedCapabilities));
    const float hp=At<float>(State+8),timer=At<float>(Player+1524);Wire(1881,5,101);
    Check(shared.resultCode==0&&At<int>(State+76)==5&&sr::testRepairCalls==1,"1881 executes real original additive repair setter once");
    Check(At<float>(State+8)==hp&&At<float>(Player+1524)==timer&&At<float>(Params+8+88)==60,"repair amount does not instantly heal, restart timer or change period");
    Check(rr::receipt.serial==1&&rr::receipt.kind==2&&rr::receipt.outcome==2&&rr::receipt.nonce==101&&rr::receipt.before==2&&rr::receipt.after==5,"repair receipt confirms exact endpoints and nonce");
    Wire(1881,5,101);Check(shared.resultCode==0&&sr::testRepairCalls==1&&rr::receipt.serial==1,"same nonce replay acknowledges without another additive call");
    Wire(1880,1,101);Check(shared.resultCode!=0&&sr::testFormationCalls==0,"same nonce cannot be reused for another rule kind");
    Wire(1881,0,102);Check(shared.resultCode==0&&At<int>(State+76)==0&&At<float>(Player+1524)==timer,"zero repair uses negative delta and preserves repair clock");
    Wire(1880,1,103);Check(shared.resultCode==0&&At<int>(Player+2952)==1&&At<int>(Form+136)==1&&sr::testFormationCalls==1,"1880 executes original 0 to1 formation exactly once");
    Check(At<unsigned>(Gun0+156)==0x212&&At<unsigned>(Gun1+156)==0x212,"original formation applies normal weapon-mode bit to both supported part types");
    Wire(1880,1,103);Check(shared.resultCode==0&&sr::testFormationCalls==1,"formation same nonce never repeats original call");
    Snap();Check(Valid(889)&&shared.values[889]==3&&shared.values[890]==2&&shared.values[891]==1&&shared.values[892]==103,"snapshot exposes current exact rule receipt");
    Check(shared.values[895]==uint32_t(Bridge&0xffffffffULL)&&shared.values[896]==uint32_t(Bridge>>32),"snapshot retains full unsigned bridge identity");
    for(unsigned i=880;i<=896;++i)Check(shared.supportedCapabilities[i/64]&(uint64_t(1)<<(i%64)),"shipping bridge advertises every runtime-rule slot");
    Check(shared.supportedCapabilities[897/64]&(uint64_t(1)<<(897%64)),
        "the shipping bridge also advertises adjacent sidecar-route command 897");
    command_challenge::bridge++;Snap();Check(rr::receipt.serial==0&&shared.values[889]==0,"new bridge clears old receipt before publication");
    Setup(true);Wire(1882,2,104);Check(shared.resultCode==0&&At<float>(mission_features::kStorage+1704)==2&&mr::testWrites==1,"1882 atomically changes current mission factor");
    Wire(1882,2,104);Check(shared.resultCode==0&&mr::testWrites==1&&rr::receipt.serial==1,"mission nonce prevents duplicate CAS");
    Wire(1882,.5,105);Check(shared.resultCode==0&&rr::receipt.kind==3&&rr::receipt.before==2&&rr::receipt.after==.5,"mission drought uses same receipt contract");
    Snap();Check(shared.values[883]==4&&Valid(888)&&shared.values[888]==.5,"mission factor is observed in correct field-only snapshot");
    Setup();Wire(1881,3);Wire(1881,4);Check(sr::testRepairCalls==2&&rr::receipt.serial==2,"manual zero nonce remains reusable for distinct changes");
    shared.commandId=1881;shared.arguments[0]=5;shared.commandIssuedAt=clockNow-8000;++shared.requestSequence;TrainerFrame();
    Check(shared.resultCode!=0&&At<int>(State+76)==4,"expired transport request never reaches native setter");
    Setup();rr::receipt.serial=UINT_MAX;Wire(1881,5,4294967295.);Snap();
    Check(rr::receipt.serial==1&&shared.values[889]==1&&rr::receipt.nonce==UINT_MAX&&shared.values[892]==4294967295.,"serial wrap skips zero and maximum uint nonce survives snapshot exactly");
}
void ParameterGuards(){
    Setup();for(double x:{0.,2.,-2.,.5,double(NAN),double(INFINITY)})Check(Call(880,x).code!=0&&sr::testFormationCalls==0,"invalid formation step rejected");
    for(double x:{-1.,1000.,.5,double(NAN),double(INFINITY),101.,2.})Check(Call(881,x).code!=0&&sr::testRepairCalls==0,"invalid, over-max or unchanged repair rejected");
    for(double n:{-1.,.5,4294967296.,double(NAN),double(INFINITY)})Check(Call(881,5,n).code!=0,"nonce must be an unsigned integer");
    for(unsigned i=2;i<8;++i){double a[8]={5};a[i]=1;TrainerResult r{};RuntimeRulesHandle(Context(),881,a,r);Check(r.code!=0&&sr::testRepairCalls==0,"unused arguments reject mutation");}
    for(unsigned slot=883;slot<=896;++slot)Check(Call(slot,1).code!=0,"observation slots cannot be used as setters");
    TrainerResult r{};double a[8]{};Check(!RuntimeRulesHandle(Context(),879,a,r)&&!RuntimeRulesHandle(Context(),897,a,r),"foreign slots are left to other modules");
    Setup(true);for(double x:{0.,.249,4.001,16.,-1.,1.,double(NAN),double(INFINITY)})Check(Call(882,x).code!=0&&mr::testWrites==0,"mission bounds and no-op reject before CAS");
    for(double x:{.25,4.,.5,2.,1.})Check(Call(882,x).code==0&&At<float>(mission_features::kStorage+1704)==float(x),"mission exact allowed endpoints and fractions");
}
void RepairGuards(){
    Setup();sr::RepairView v{};
    for(int n:{0,-1,513}){At<int>(Params+4)=n;Check(Call(881,5).code!=0,"systemparam count must be bounded");}At<int>(Params+4)=1;
    At<uintptr_t>(Player+1376)=g_base+Params+9;Check(Call(881,5).code!=0,"misaligned systemparam row rejected");At<uintptr_t>(Player+1376)=g_base+Params+8;
    At<int>(Params+8)=1;Check(Call(881,5).code!=0,"repair must use systemparam ID zero");At<int>(Params+8)=0;
    At<int>(Params+4)=2;At<float>(Params+136+88)=60;At<uintptr_t>(Player+1376)=g_base+Params+136;
    Check(Call(881,5).code!=0,"second duplicate IDzero cannot bypass native first-match binding");At<int>(Params+8)=1;
    Check(sr::ReadRepair(Context(),v)&&v.row==g_base+Params+136,"later first IDzero is a legitimate row");
    At<uintptr_t>(Player+1376)=g_base+Params+8;At<int>(Params+8)=0;At<int>(Params+4)=1;
    for(float x:{0.f,-1.f,36001.f,float(NAN),float(INFINITY)}){At<float>(Params+96)=x;Check(Call(881,5).code!=0,"invalid repair period rejected");}At<float>(Params+96)=60;
    for(float x:{-36001.f,36001.f,float(NAN),float(INFINITY)}){At<float>(Player+1524)=x;Check(Call(881,5).code!=0,"invalid repair timer rejected");}At<float>(Player+1524)=20;
    for(int x:{-1,1000}){At<int>(State+76)=x;Check(Call(881,5).code!=0,"invalid existing repair value rejected");}At<int>(State+76)=2;
    DWORD old=0,ignored=0;VirtualProtect(reinterpret_cast<void*>(g_base+State),4096,PAGE_READONLY,&old);Check(Call(881,5).code!=0,"readonly repair cell rejected");VirtualProtect(reinterpret_cast<void*>(g_base+State),4096,old,&ignored);
    sr::testRepair=NoRepair;Check(Call(881,5,201).code!=0&&rr::receipt.outcome==rr::Changed,"setter return without changed amount is not a completed action");
    sr::testRepair=TimerRepair;Check(Call(881,5,202).code!=0&&rr::receipt.outcome==rr::Changed,"unexpected timer reset invalidates repair success");
    At<int>(State+76)=2;sr::testRepair=SceneRepair;Check(Call(881,5,203).code!=0&&rr::receipt.outcome==rr::SceneEnded,"scene change during setter cannot confirm old ship");
}
void FormationGuards(){
    Setup();sr::FormationView v{};
    for(int type:{-1,13,256}){At<int>(Part0+1224)=type;Check(Call(880,1).code!=0&&sr::testFormationCalls==0,"unsupported type or virtual type13 denied");}At<int>(Part0+1224)=1;
    At<uintptr_t>(Gun0+56)=g_base+Part1;Check(Call(880,1).code!=0,"foreign gun owner rejected");At<uintptr_t>(Gun0+56)=g_base+Part0;
    At<unsigned>(Gun0+164)=Encode(g_base+Gun0);Check(Call(880,1).code!=0,"cyclic gun chain rejected");At<unsigned>(Gun0+164)=0;
    At<unsigned>(Part0+1344)=Encode(g_base+Part0);Check(Call(880,1).code!=0,"cyclic part chain rejected");At<unsigned>(Part0+1344)=0;
    At<uintptr_t>(Pet1+1240)=g_base+Part0;Check(Call(880,1).code!=0,"shared part across companion lists rejected");At<uintptr_t>(Pet1+1240)=g_base+Part1;
    At<uintptr_t>(Part1+1440)=g_base+Gun0;Check(Call(880,1).code!=0,"shared gun across part lists rejected");At<uintptr_t>(Part1+1440)=g_base+Gun1;
    for(uintptr_t raw:{Gun0+164,Part0+1344}){At<unsigned>(raw)=0x80000000;At<uintptr_t>(0x2B0D720)=0;Check(Call(880,1).code!=0,"real packed nonzero decoding null is not a valid terminator");At<unsigned>(raw)=0;}
    At<unsigned>(Pet0+1080)=1;Check(Call(880,1).code!=0,"wrong companion index rejected");At<unsigned>(Pet0+1080)=0;
    At<uintptr_t>(Pet0+1288)=g_base+State+8;Check(Call(880,1).code!=0,"companion ship-state takeover rejected");At<uintptr_t>(Pet0+1288)=g_base+State;
    At<uintptr_t>(Form+144)=0;Check(Call(880,1).code!=0,"unbound formation owner rejected");At<uintptr_t>(Form+144)=g_base+Player;
    At<uintptr_t>(Form+152)=0;Check(Call(880,1).code!=0,"formation and player companion bindings must agree");At<uintptr_t>(Form+152)=g_base+Pet0;
    At<unsigned>(State+84)=0;Check(Call(880,1).code!=0,"formation ability required");At<unsigned>(State+84)=2;
    At<int>(Player+2952)=4;Check(Call(880,1).code!=0,"out-of-range formation index rejected");At<int>(Player+2952)=0;
    At<int>(Form+136)=5;Check(Call(880,1).code!=0,"index and mode must agree");At<int>(Form+136)=0;
    At<int>(Form+168)=1;Check(Call(880,1).code!=0,"mode and coordinate space must agree");At<int>(Form+168)=0;
    At<float>(Player+104)=0;Check(Call(880,1).code!=0,"singular matrix rejected");At<float>(Player+104)=1;
    At<float>(Form+8)=NAN;Check(Call(880,1).code!=0,"nonfinite companion position rejected");At<float>(Form+8)=0;
    At<float>(0xAEA1A0+144)=INFINITY;Check(Call(880,1).code!=0,"nonfinite camera reference rejected");At<float>(0xAEA1A0+144)=0;
    DWORD old=0,ignored=0;VirtualProtect(reinterpret_cast<void*>(g_base+Gun0),168,PAGE_READONLY,&old);Check(Call(880,1).code!=0,"touched gun flags must be writable");VirtualProtect(reinterpret_cast<void*>(g_base+Gun0),168,old,&ignored);
    // The normal original non-conversion cases mutate both gun lists, preserving unrelated bits.
    Check(Call(880,1).code==0&&At<int>(Form+136)==1,"normal type1/type3 formation executes after guards restored");
    Check(Call(880,1).code==0&&At<int>(Form+136)==2&&sr::testFormationCalls==2,"real original case1 to2 executes once");
    // Coordinate conversion branches use a declared seam; no unpinned trigonometric call is executed.
    sr::testFormation=FormationStub;
    for(int expected:{3,0,1,2})Check(Call(880,1).code==0&&At<int>(Player+2952)==expected&&At<int>(Form+136)==sr::formationModes[expected],"next wraps all four native formation modes");
    for(int expected:{1,0,3,2})Check(Call(880,-1).code==0&&At<int>(Player+2952)==expected,"previous wraps all four native formation modes");
    sr::testFormation=NoFormation;Check(Call(880,1,210).code!=0&&rr::receipt.outcome==rr::Changed,"index-only mutation is not a successful native formation");
    Setup();sr::testFormation=SceneFormation;Check(Call(880,1,211).code!=0&&rr::receipt.outcome!=rr::Completed,"context change after formation cannot confirm success");
}
void FormationSingleAndBounds(){
    for(unsigned keep:{0u,1u}){
        Setup();const uintptr_t removed=keep?1672:1680,paired=keep?152:160;
        At<uintptr_t>(Player+removed)=At<uintptr_t>(Form+paired)=0;
        Check(Call(880,1).code==0&&sr::testFormationCalls==1&&At<int>(Form+136)==1,"original setter accepts each single-companion position without dereferencing absent pet");
        Check(At<unsigned>((keep?Gun1:Gun0)+156)==0x212&&At<unsigned>((keep?Gun0:Gun1)+156)==0x12,"single-companion original updates only present companion weapons");
    }
    Setup();At<uintptr_t>(Player+1672)=At<uintptr_t>(Player+1680)=At<uintptr_t>(Form+152)=At<uintptr_t>(Form+160)=0;
    Check(Call(880,1).code!=0&&sr::testFormationCalls==0,"no installed companion cannot produce a formation action");
    Setup();At<uintptr_t>(Player+1680)=At<uintptr_t>(Form+160)=g_base+Pet0;Check(Call(880,1).code!=0,"aliased companion slots rejected before duplicate weapon operation");
    for(unsigned id:{63u,64u,67u,68u,72u,73u,75u,76u}){
        Setup();At<BYTE>(Gun0+146)=static_cast<BYTE>(id);At<BYTE>(Gun1+146)=static_cast<BYTE>(id);
        const bool selected=(id>=64&&id<=67)||(id>=73&&id<=75);
        Check(Call(880,1).code==0&&At<unsigned>(Gun0+156)==(selected?0x212u:0x12u),"actual type1 original applies formation bit only to native gun ID ranges");
        Check(At<unsigned>(Gun1+156)==0x212,"actual type3 original applies formation bit regardless of gun ID");
    }
    Setup();sr::testFormation=FormationStub;At<uintptr_t>(Pet0+1240)=g_base+0x1800000;At<uintptr_t>(Pet1+1240)=0;
    for(unsigned i=0;i<129;++i){uintptr_t p=0x1800000+2048*i;At<int>(p+1224)=0;At<unsigned>(p+1344)=i<128?Encode(g_base+p+2048):0;}
    Check(Call(880,1).code!=0&&sr::testFormationCalls==0,"part walk rejects beyond128 unique nodes before native call");
    At<unsigned>(0x1800000+2048*127+1344)=0;Check(Call(880,1).code==0,"exact128-node part bound remains usable");
    Setup();sr::testFormation=FormationStub;At<uintptr_t>(Part0+1448)=g_base+0x1800000;At<uintptr_t>(Pet1+1240)=0;
    for(unsigned i=0;i<257;++i){uintptr_t p=0x1800000+256*i;At<uintptr_t>(p+56)=g_base+Part0;At<BYTE>(p+146)=64;At<unsigned>(p+164)=i<256?Encode(g_base+p+256):0;}
    Check(Call(880,1).code!=0&&sr::testFormationCalls==0,"gun walk rejects beyond256 unique nodes before native call");
    At<unsigned>(0x1800000+256*255+164)=0;Check(Call(880,1).code==0,"exact256-node gun bound remains usable");
}
void MissionGuards(){
    Setup(true);const uintptr_t m=mission_features::kStorage;
    mr::testMemoryType=MEM_PRIVATE;Check(Call(882,2).code!=0&&mr::testWrites==0,"mission rule requires image-owned static storage");mr::testMemoryType=MEM_IMAGE;
    mr::testForeignAllocation=true;Check(Call(882,2).code!=0,"foreign static allocation denied");mr::testForeignAllocation=false;
    for(float value:{-1.f,17.f,float(NAN),float(INFINITY)}){At<float>(m+1704)=value;Check(Call(882,2).code!=0,"invalid current mission factor denied");}At<float>(m+1704)=1;
    for(unsigned flags:{0u,5u,17u}){At<unsigned>(m+4)=flags;Check(Call(882,2).code!=0,"inactive or completed mission flags denied");}At<unsigned>(m+4)=1;
    for(int phase:{0,2,3,4,5}){At<int>(m+1072)=phase;Check(Call(882,2).code!=0,"only active mission phase admitted");}At<int>(m+1072)=1;
    At<int>(m+1048)=2;At<uintptr_t>(m+976)=At<uintptr_t>(m+984)=g_base+m+296;Check(Call(882,2).code!=0,"duplicate native mission object registry rejected");At<int>(m+1048)=0;
    At<uintptr_t>(mission_features::kMission)=g_base+m+8;Check(Call(882,2).code!=0,"heap or shifted mission cannot replace fixed storage");At<uintptr_t>(mission_features::kMission)=g_base+m;
    At<unsigned>(Status+616)=0x80000000;At<uintptr_t>(0x2B0D720)=0;Check(Call(882,2).code!=0,"invalid actual packed player backlink rejected");At<unsigned>(Status+616)=Encode(g_base+Actor);
    At<int>(Status)=0;Check(Call(882,2).code!=0,"dead player denied");At<int>(Status)=100;
    for(uintptr_t flag:{uintptr_t(0x9006B0),uintptr_t(0xABAC58),uintptr_t(0xABAC59),uintptr_t(0xABADE0)}){At<BYTE>(flag)=1;Check(Call(882,2).code!=0,"cutscene or loading gate denied");At<BYTE>(flag)=0;}
    for(uintptr_t flag:{uintptr_t(0xAC0F48),uintptr_t(0x2A11478),uintptr_t(0x2AE8050),uintptr_t(0x2AE9FA8)}){At<uintptr_t>(flag)=1;Check(Call(882,2).code!=0,"native scene transition gate denied");At<uintptr_t>(flag)=0;}
    At<unsigned>(0x2A11400)=0x20;Check(Call(882,2).code!=0,"paused native field denied");At<unsigned>(0x2A11400)=0;
    DWORD old=0,ignored=0;VirtualProtect(reinterpret_cast<void*>(g_base+m+1704),4,PAGE_READONLY,&old);Check(Call(882,2).code!=0,"read-only image cell denied");VirtualProtect(reinterpret_cast<void*>(g_base+m+1704),4,old,&ignored);
    mr::testBeforeCas=ForeignCas;Check(Call(882,2,301).code!=0&&rr::receipt.outcome==rr::Changed&&At<float>(m+1704)==3,"CAS preserves intervening foreign factor without rollback");
    mr::testBeforeCas=SceneCas;At<float>(m+1704)=1;const auto writes=mr::testWrites;
    Check(Call(882,2,302).code!=0&&rr::receipt.outcome==rr::SceneEnded&&At<float>(m+1704)==1&&mr::testWrites==writes,"observed mission identity change is rejected before CAS without touching new mission factor");
    mr::testBeforeCas=nullptr;
}
template<class P,SIZE_T N>void MutatePins(const P(&pins)[N],unsigned slot,double value){for(const auto& p:pins){
    BYTE* cell=reinterpret_cast<BYTE*>(g_base+p.rva+p.size-1);DWORD old=0,ignored=0;VirtualProtect(cell,1,PAGE_READWRITE,&old);*cell^=1;
    const auto serial=rr::receipt.serial;Check(Call(slot,value).code!=0&&rr::receipt.serial==serial,"every original pin is enforced before receipt/mutation");
    *cell^=1;VirtualProtect(cell,1,old,&ignored);}}
void PinsAndFailures(){
    Setup();MutatePins(sr::repairPins,881,5);MutatePins(sr::formationPins,880,1);
    shared.hostHeartbeat=clockNow-5001;Check(Call(881,5).code!=0&&Call(880,1).code!=0,"expired host rejects new Gummi operations");shared.hostHeartbeat=clockNow;
    g_gameThread++;Check(Call(881,5).code!=0,"foreign thread rejects native setter");g_gameThread=GetCurrentThreadId();
    At<unsigned>(gummi::ModuleRva+20)=0x80000000;At<uintptr_t>(0x2B0D720)=0;Check(Call(881,5).code!=0&&Call(880,1).code!=0,"nonzero unresolved real packed module link rejected");
    Setup(true);MutatePins(mr::kPins,882,2);
    Setup();sr::testRepair=FaultRepair;Check(FaultCall(881,5,401)&&rr::receipt.outcome==rr::Changed&&At<int>(State+76)==5,"setter exception after write is terminal uncertainty without fabricated rollback");
    const auto repairCalls=sr::testRepairCalls;sr::testRepair=nullptr;Check(Call(881,5,401).code!=0&&sr::testRepairCalls==repairCalls,"faulted repair nonce cannot repeat");
    RuntimeRulesReset(Context());Check(rr::receipt.outcome==rr::Changed,"reset retains terminal receipt");
    Setup();sr::testFormation=FaultFormation;Check(FaultCall(880,1,402)&&rr::receipt.outcome==rr::Changed,"formation exception produces terminal receipt");
    const auto formationCalls=sr::testFormationCalls;sr::testFormation=nullptr;Check(Call(880,1,402).code!=0&&sr::testFormationCalls==formationCalls,"faulted formation nonce cannot repeat");
    Setup();sr::testFormation=MutatedFaultFormation;Check(FaultCall(880,1,404)&&rr::receipt.outcome==rr::Changed&&At<int>(Form+136)==1&&At<int>(Player+2952)==1,"exception after formation state mutation is terminal uncertainty without restoration");
    const auto changedFormationCalls=sr::testFormationCalls;sr::testFormation=nullptr;Check(Call(880,1,404).code!=0&&sr::testFormationCalls==changedFormationCalls,"mutation followed by SEH cannot be repeated with the same nonce");
    Setup(true);mr::testBeforeCas=FaultCas;Check(FaultCall(882,2,403)&&rr::receipt.outcome==rr::Changed&&At<float>(mission_features::kStorage+1704)==1,"CAS exception before write retains factor and terminal receipt");
    const auto writes=mr::testWrites;mr::testBeforeCas=nullptr;Check(Call(882,2,403).code!=0&&mr::testWrites==writes,"faulted mission nonce cannot retry");
}
void CachedSnapshots(){
    Setup();Snap();Check(shared.values[883]==3&&Valid(884)&&shared.values[884]==2&&shared.values[885]==60&&shared.values[886]==1&&shared.values[887]==4,"Gummi diagnostics reflect admitted original state");
    auto reads=sr::testContextReads,parts=sr::testPartVisits;for(unsigned i=0;i<1000;++i){RuntimeRulesTick(Context());Snap();}
    Check(sr::testContextReads==reads&&sr::testPartVisits==parts&&sr::testRepairCalls==0&&sr::testFormationCalls==0,"idle ticks and cached snapshots do not scan native part lists or call originals");
    clockNow+=499;Snap();Check(sr::testContextReads==reads,"cache remains cheap for499ms");clockNow++;Snap();Check(sr::testContextReads==reads+1,"cache revalidates at500ms");
    At<int>(State+76)=7;Snap();Check(shared.values[884]==7,"same-address repair change invalidates cheap key immediately");
    At<unsigned>(Part0+1344)=0x80000000;At<uintptr_t>(0x2B0D720)=0;Check(Call(880,1).code!=0&&sr::testFormationCalls==0,"warm readiness cache never bypasses fresh full part-link admission");At<unsigned>(Part0+1344)=0;
    At<uintptr_t>(Form+144)=0;Snap();Check(shared.values[883]==2&&!Valid(886),"formation owner handoff removes readiness without cache delay");At<uintptr_t>(Form+144)=g_base+Player;
    Snap();At<uintptr_t>(Form+152)=0;Snap();Check(shared.values[883]==2&&!Valid(886),"same-address companion binding handoff invalidates cache immediately");At<uintptr_t>(Form+152)=g_base+Pet0;
    Snap();At<int>(Form+168)=1;Snap();Check(shared.values[883]==2&&!Valid(886),"coordinate-space mismatch invalidates cache immediately");At<int>(Form+168)=0;
    At<int>(gummi::MissionPhaseRva)=14;Snap();Check(shared.values[883]==0&&!Valid(884),"flight phase change removes stale observations immediately");
    At<int>(gummi::MissionPhaseRva)=8;Snap();shared.hostHeartbeat=clockNow-5001;Snap();Check(shared.values[883]==0&&shared.values[895]==0&&!Valid(884),"host expiry removes readiness and bridge identity");
    Setup(true);Snap();reads=mr::testReads;for(unsigned i=0;i<1000;++i){RuntimeRulesTick(Context());Snap();}Check(mr::testReads==reads&&mr::testWrites==0,"mission idle snapshots do not repeat full view reads");
    clockNow+=500;Snap();Check(mr::testReads==reads+1,"mission full view refresh at500ms");At<float>(mission_features::kStorage+1704)=.5;Snap();Check(shared.values[888]==.5,"mission factor changes invalidate cheap key");
    At<int>(mission_features::kStorage+1072)=2;Snap();Check(shared.values[883]==0&&!Valid(888),"mission phase changes clear factor readiness immediately");
    At<int>(mission_features::kStorage+1072)=1;Snap();At<int>(Status)=0;Snap();Check(shared.values[883]==0&&!Valid(888),"player death removes stale mission readiness");
    At<int>(Status)=100;Snap();At<unsigned>(Status+616)=0x80000000;At<uintptr_t>(0x2B0D720)=0;Snap();Check(shared.values[883]==0&&!Valid(888),"status owner backlink handoff invalidates cached mission immediately");
}
LONG FixtureFault(EXCEPTION_POINTERS* info){printf("Fixture exception0x%08lX at+0x%llX\n",info->ExceptionRecord->ExceptionCode,
    static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(info->ExceptionRecord->ExceptionAddress)-g_base));return EXCEPTION_EXECUTE_HANDLER;}
}
int main(){setvbuf(stdout,nullptr,_IONBF,0);g_base=reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr,kImageSize,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));if(!g_base)return 2;
    __try{printf("Wire and receipts\n");WireAndReceipts();printf("Parameters\n");ParameterGuards();printf("Repair\n");RepairGuards();
        printf("Formation\n");FormationGuards();FormationSingleAndBounds();printf("Mission\n");MissionGuards();printf("Pins/faults\n");PinsAndFailures();printf("Snapshots\n");CachedSnapshots();}
    __except(FixtureFault(GetExceptionInformation())){++failures;}
    VirtualFree(reinterpret_cast<void*>(g_base),0,MEM_RELEASE);printf("RuntimeRulesTests: %u checks, %u failures\n",checks,failures);return failures?1:0;}

