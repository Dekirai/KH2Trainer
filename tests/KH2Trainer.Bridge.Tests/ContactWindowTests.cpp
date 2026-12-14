#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
namespace {DWORD clockNow=100000;DWORD WINAPI TestClock(){return clockNow;}}
#define GetTickCount TestClock
#define KH2DEV_PAYLOAD_TESTS
#define KH2_COMMAND_CHALLENGE_TESTS
#define KH2_MECHANICS_COMBAT_TESTS
#define KH2_CONTACT_WINDOW_TESTS
#include "../../src/KH2Trainer.Bridge/TrainerBridge.cpp"
#undef GetTickCount
namespace {
namespace cw=contact_window;
SharedState shared{};unsigned checks=0,failures=0,calls=0,behavior=0;
constexpr uintptr_t Player=0x220000,Enemy=0x224000,Object=0x228000,PlayerObject=0x228100,
    Attack=0x22B000,OtherAttack=0x22C000,Bar=0x2A30000,Table=Bar+256,Status=0x2A17290+632;
constexpr uint64_t Owner=0xF123456789ABCDEFULL,Bridge=0x9ABCDEF012345678ULL;
void Check(bool ok,const char* text){++checks;if(!ok){++failures;printf("FAIL %s\n",text);}}
uint32_t Encode(uintptr_t p){const uintptr_t region=p&~uintptr_t(0x1ffffff);for(unsigned i=1;i<64;++i){auto& cell=At<uintptr_t>(0x2B0D720+8*i);
    if(!cell||cell==region){cell=region;return 0x80000000u|(i<<25)|uint32_t(p&0x1ffffff);}}abort();}
uintptr_t Row(unsigned n=0){return g_base+Table+8+n*48;}
cw::HitList& List(unsigned receiver=0){return *reinterpret_cast<cw::HitList*>(g_base+(receiver?Enemy:Player)+3224);}
TrainerContext Context(){return MakeTrainerContext();}
uintptr_t __fastcall Native(uintptr_t list,uintptr_t attack,BYTE* accepted){
    ++calls;auto& h=*reinterpret_cast<cw::HitList*>(list);const unsigned id=cw::Field<unsigned>(attack,32),group=cw::Field<unsigned>(attack,36);
    if(behavior==1){*accepted=0;return Row();}
    if(behavior==2){behavior=0;BYTE inner=0;cw::Callback(list,attack,&inner);behavior=2;}
    if(behavior==3)RaiseException(0xE1234567,0,0,nullptr);
    *accepted=BYTE(id<256&&!(h.bits[id>>5]&(1u<<(id&31)))&&(h.group==group||group==255||h.window<=0));
    if(*accepted){h.counter=h.group==group?h.counter+1:0;h.group=group;
        const uintptr_t actor=DecodePacked(h.owner);if(cw::Field<unsigned>(actor,1736)&4)h.window=30;}
    const uintptr_t row=Row(h.counter?1:0);const unsigned duration=cw::Field<uint16_t>(row,38);
    if(id<256)h.bits[id>>5]|=1u<<(id&31);
    if(duration)for(auto& timer:h.timer)if(!timer.id){timer={id,float(duration)};break;}
    if(behavior==4)At<int>(combat::LockRva)=0;
    if(behavior==5)cw::testHook=false;
    if(behavior==6)At<BYTE>(0x3CF400)^=1;
    if(behavior==7)h.counter+=7;
    if(behavior==8)cw::testActorGeneration++;
    if(behavior==9)At<BYTE>(0x717008)++;
    return row;
}
void Setup(){ZeroMemory(reinterpret_cast<void*>(g_base),kImageSize);ZeroMemory(&shared,sizeof(shared));
    g_shared=&shared;g_gameThread=GetCurrentThreadId();g_disabled=0;g_initialized=false;g_hostExpired=false;g_snapshotSchedule={};
    actor_lifetime::observerStatus=actor_lifetime::Fault;clockNow=cw::testNow=mechanics_combat::testNow=100000;shared.hostHeartbeat=clockNow;
    cw::lease={};cw::retiredOwner=0;cw::endReason=cw::changed=cw::skipped=cw::lastPoll=cw::lastReady=cw::readyMask=0;cw::depth=0;cw::invocation=0;
    cw::testControlled=cw::testGeneration=cw::testInstall=cw::testRestore=true;cw::testHook=false;cw::testActorGeneration=11;cw::testPlayerGeneration=12;
    cw::testOriginal=Native;cw::testBeforeChange=nullptr;cw::testListScans=cw::testCalls=0;calls=behavior=0;
    mechanics_combat::testControlled=true;mechanics_combat::lease={};
    command_challenge::bridge=Bridge;command_challenge::bridgeBase=g_base;command_challenge::randomAttempted=true;
    At<BYTE>(kSceneReadyRva)=At<BYTE>(0x9BA8D0)=1;At<uintptr_t>(kItemTableRva)=g_base+0x240000;
    At<uintptr_t>(0x716868)=g_base+0x210000;At<int>(0x716884)=1;At<uintptr_t>(0x9BA920)=g_base+0x211000;
    At<uintptr_t>(0x2A105D0)=At<uintptr_t>(0x2A171C8)=g_base+Player;
    At<unsigned>(Player+4)=Encode(g_base+Player);At<unsigned>(Player+8)=Encode(g_base+PlayerObject);
    At<uintptr_t>(Player+1472)=g_base+0x2A17290;At<unsigned>(Player+1736)=0x1000086;At<unsigned>(PlayerObject)=84;
    At<int>(0x2A17290)=At<int>(0x2A17290+4)=100;At<int>(0x2A17290+608)=1;At<int>(0x2A17290+612)=11;At<unsigned>(0x2A17290+616)=Encode(g_base+Player);
    At<unsigned>(Player+2704)=Encode(g_base+Enemy);
    At<unsigned>(Enemy)=Encode(g_base+mechanics_combat::Descriptor);At<unsigned>(Enemy+4)=Encode(g_base+Enemy);At<unsigned>(Enemy+8)=Encode(g_base+Object);
    At<unsigned>(Enemy+1736)=0x16;At<uintptr_t>(Enemy+1472)=g_base+Status;At<unsigned>(Object)=301;At<BYTE>(Object+4)=4;
    At<int>(Status)=At<int>(Status+4)=150;At<int>(Status+612)=5;At<unsigned>(Status+616)=Encode(g_base+Enemy);
    At<uintptr_t>(Player+3528)=g_base+combat::LockRva;At<uintptr_t>(combat::LockRva+56)=g_base+Player;
    At<int>(combat::LockRva)=2;At<unsigned>(combat::LockRva+4)=Encode(g_base+Enemy);
    for(const auto& p:contact_window_pins::Pins)memcpy(reinterpret_cast<void*>(g_base+p.rva),p.bytes,p.size);
    At<uintptr_t>(mechanics_attack_table::BarGlobal)=g_base+Bar;At<uintptr_t>(mechanics_attack_table::TableGlobal)=g_base+Table;
    At<unsigned>(Bar-16)=0x30000;At<unsigned>(Bar-12)=0x23234141;At<unsigned>(Bar-8)=1;
    At<unsigned>(Bar)=0x01524142;At<int>(Bar+4)=1;At<unsigned>(Bar+8)=Encode(g_base+Bar);
    At<uint16_t>(Bar+16)=2;At<unsigned>(Bar+20)=mechanics_attack_table::Tag;At<unsigned>(Bar+24)=Encode(g_base+Table);
    At<unsigned>(Bar+28)=8+2713*48+128;At<unsigned>(Table)=6;At<unsigned>(Table+4)=2713;
    cw::Field<BYTE>(Row(),1)=cw::Field<BYTE>(Row(1),1)=201;cw::Field<uint16_t>(Row(),2)=cw::Field<uint16_t>(Row(1),2)=674;
    cw::Field<uint16_t>(Row(),38)=16;cw::Field<uint16_t>(Row(1),38)=8;
    At<unsigned>(Attack+32)=17;At<unsigned>(Attack+36)=1000;At<uintptr_t>(Attack+48)=Row();At<unsigned>(0x2A24AD0)=1u<<17;
    At<uintptr_t>(0x2A24B40)=At<uintptr_t>(0x2A24B48)=g_base+Attack;
    List().owner=Encode(g_base+Player);List(1).owner=Encode(g_base+Enemy);
    List().next=Encode(g_base+Enemy+3224);List(1).next=Encode(g_base+Attack+60);
    At<uintptr_t>(0x2A24AC0)=g_base+Player+3224;At<uintptr_t>(0x2A24AC8)=g_base+Attack+60;
    for(double& value:shared.values)value=NAN;
    Check(combat::PlayerReady(Context())&&cw::Shape(g_base+Player,g_base+0x2A17290)&&cw::Shape(g_base+Enemy,g_base+Status),"fixture validates actual player/status/hitlist shape");
}
TrainerResult Call(unsigned slot,const double a[8]){TrainerResult r{};Check(ContactWindowHandle(Context(),slot,a,r),"contact-window slot routed");return r;}
TrainerResult Start(unsigned mode=1,unsigned receiver=0,float value=2,unsigned seconds=5,uint64_t owner=0,uint64_t bridge=0){
    double a[8]={value,double(receiver),0,double(seconds),double(uint32_t(owner)),double(uint32_t(owner>>32)),double(uint32_t(bridge)),double(uint32_t(bridge>>32))};return Call(819+mode,a);}
TrainerResult Stop(uint64_t owner=0,uint64_t bridge=0){double a[8]={double(uint32_t(owner)),double(uint32_t(owner>>32)),double(uint32_t(bridge)),double(uint32_t(bridge>>32))};return Call(823,a);}
uintptr_t Hit(unsigned receiver=0,BYTE* result=nullptr){BYTE a=77;const uintptr_t row=cw::Callback(g_base+(receiver?Enemy:Player)+3224,g_base+Attack,&a);if(result)*result=a;return row;}
bool FaultHit(){bool caught=false;__try{Hit();}__except(GetExceptionCode()==0xE1234567?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){caught=true;}return caught;}
void Advance(unsigned ms){clockNow+=ms;cw::testNow=mechanics_combat::testNow=clockNow;shared.hostHeartbeat=clockNow;ContactWindowTick(Context());}
void Wire(unsigned command,const double a[8]){shared.commandId=command;shared.commandIssuedAt=clockNow;memcpy(shared.arguments,a,sizeof(shared.arguments));++shared.requestSequence;
    TrainerFrame();Check(shared.requestSequence==shared.responseSequence,"TrainerFrame acknowledges contact-window command");}
void NativeCases(){
    for(unsigned receiver=0;receiver<2;++receiver)for(unsigned mode=1;mode<=3;++mode){Setup();double a[8]={mode==1?2.:mode==2?50.:0.,double(receiver),0,5};Wire(1819+mode,a);
        Check(shared.resultCode==0&&cw::lease.state==cw::Active&&cw::lease.mode==mode,"real wire command arms supported receiver and mode");
        BYTE accepted=0;const uintptr_t row=Hit(receiver,&accepted);auto& h=List(receiver);
        Check(calls==1&&accepted==1&&row==Row()&&cw::changed==1,"native original executes once and preserves accepted result/row");
        Check(h.group==1000&&h.counter==0&&(h.bits[0]&(1u<<17)),"native group/counter/allocated bit preserved");
        Check(h.window==(mode==1?60.f:30.f)&&h.timer[0].id==(mode==3?0u:17u)&&h.timer[0].time==(mode==2?8.f:16.f),"only fresh selected native window or timer is transformed");
        ContactWindowSnapshot(Context());Check(shared.values[824]==1&&shared.values[825]==mode&&shared.values[826]==receiver&&shared.values[827]==5&&shared.values[834]==1&&!shared.values[840],"active typed snapshot and readiness match lease");
        ZeroMemory(a,sizeof(a));Wire(1823,a);Check(!shared.resultCode&&cw::lease.state==cw::Empty&&!cw::testHook&&h.window==(mode==1?60.f:30.f),"real stop unhooks while preserving already accepted native timing");
    }
    Setup();List().group=1000;Check(!Start(2,0,25).code,"repeat mode accepted");Hit();Check(List().timer[0].time==2&&cw::changed==1,"follow-up selected row supplies8-unit timer instead of base16");
    Setup();cw::Field<uint16_t>(Row(),38)=1;Start(2,0,25);Hit();Check(List().timer[0].time==1&&!cw::changed,"shortened repeat timer retains native-unit minimum1");
    Setup();Start(1,0,0);Hit();Check(List().window==0&&cw::changed==1,"zero group factor removes freshly created protection window");
    Setup();Start(1,0,4);Hit();Check(List().window==120,"maximum factor scales native30 to120");
    Setup();Start(1,0,1);Hit();Check(List().window==30&&!cw::changed,"neutral factor preserves original without false modification count");
    Setup();Start(3,0,0);Hit();BYTE accepted=1;Hit(0,&accepted);Check(!accepted&&cw::changed==2&&!List().timer[0].id,"single-hit also removes newly allocated rejected-contact timer, preserving ID rejection"); for(unsigned i=0;i<10;++i)Hit(0,&accepted); Check(!accepted&&cw::changed==12&&!List().timer[0].id&&List().counter==0&&List().window==30,"successive rejected contacts cannot re-arm repeating damage during session");
    Setup();List().timer[0].time=NAN;Start(2,0,50);Hit();Check(cw::changed==1&&List().timer[0].time==8,"uninitialized free-slot float is not treated as an occupied timer");
    Setup();List().timer[0]={18,2};Start(2,0,50);Hit();Check(List().timer[0].id==18&&List().timer[0].time==2&&List().timer[1].id==17&&List().timer[1].time==8,"first actually free native slot only is changed");
    Setup();List().bits[0]=1u<<17;List().timer[0]={17,4};Start(3,0,0);Hit();Check(!cw::changed&&List().timer[0].id==17&&List().timer[0].time==4,"single-hit never removes a preexisting same-ID timer");
    Setup();List().bits[0]=1u<<17;for(unsigned i=0;i<4;++i)List().timer[i]={i+1,4};Start(3,0,0);Hit();Check(!cw::changed&&List().timer[0].id==1&&List().timer[3].id==4,"rejected full-slot contact has no fresh timer to suppress");
    Setup();List().timer[0]={17,4};Start(3,0,0);Hit();Check(!cw::changed&&List().timer[0].id==17&&List().timer[0].time==4,"reused ID with old native timer is conservatively left untouched");
    Setup();Start(3,0,0);Hit();List().bits[0]&=~(1u<<17);At<unsigned>(Attack+36)++;List().window=0;BYTE reused=0;Hit(0,&reused);
    Check(reused==1&&cw::changed==2&&!List().timer[0].id,"legitimate reused attack ID has no retained historical ownership and can hit anew");
}
void Guards(){
    for(unsigned variant=0;variant<18;++variant){Setup();Start(2,0,50);
        if(variant==0)At<unsigned>(Attack+8)=0x400;if(variant==1)At<unsigned>(Attack+32)=0;if(variant==2)At<unsigned>(Attack+32)=256;
        if(variant==3)At<unsigned>(0x2A24AD0)=0;if(variant==4)List().bits[0]=1u<<17;if(variant==5)List().timer[0]={17,3};
        if(variant==6)for(unsigned i=0;i<4;++i)List().timer[i]={i+1,3};if(variant==7)cw::Field<uint16_t>(Row(),38)=0;
        if(variant==8)cw::Field<BYTE>(Row(),4)=5;if(variant==9)cw::Field<BYTE>(Row(),4)=6;
        if(variant==10)List().window=NAN;if(variant==11)List().timer[0]={5,NAN};if(variant==12)At<uintptr_t>(Attack+48)=Row()+1;
        if(variant==13){At<unsigned>(Attack+196)=Encode(g_base+OtherAttack);At<unsigned>(OtherAttack+32)=17;At<uintptr_t>(0x2A24B48)=g_base+OtherAttack;}
        if(variant==14)At<unsigned>(Attack+196)=0x80000000;if(variant==15)List(1).next=0x80000000;
        if(variant==16)behavior=1;if(variant==17)behavior=7;
        Hit();Check(calls==1&&!cw::changed,"unsupported/existing/full/refused/corrupt native contact is not modified");
    }
    for(unsigned id:{1u,31u,32u,255u}){Setup();At<unsigned>(Attack+32)=id;At<unsigned>(0x2A24AD0+4*(id>>5))|=1u<<(id&31);Start(2,0,50);Hit();Check(cw::changed==1&&List().timer[0].id==id,"all supported dynamic allocator ID boundaries work");}
    Setup();At<unsigned>(Player+1736)&=~4u;Check(Start(1).code&&cw::lease.state==cw::Empty,"group mode requires native owner flag4");Check(!Start(2,0,50).code,"repeat mode remains available without native group flag");Hit();Check(cw::changed==1&&List().window==0,"repeat mode does not invent group-window writes");
    for(const auto& pin:contact_window_pins::Pins){Setup();At<BYTE>(pin.rva)^=1;Check(Start().code&&cw::lease.state==cw::Empty,"every captured native function pin participates in admission");}
    for(unsigned variant=0;variant<8;++variant){Setup();if(variant==0)cw::testGeneration=false;if(variant==1)cw::testInstall=false;
        if(variant==2)At<unsigned>(Bar)^=1;if(variant==3)List().next=Encode(g_base+Player+3224);if(variant==4)At<uintptr_t>(0x2A24AC8)=g_base+Enemy;
        if(variant==5)At<unsigned>(Player+4)=Encode(g_base+Enemy);if(variant==6)At<int>(0x2A17290)=0;if(variant==7)cw::testControlled=false;
        Check(Start().code&&cw::lease.state==cw::Empty,"failed observer/install/table/list/shape/control admission leaves no active lease");}
}
void ForeignWrite(uintptr_t list,unsigned mode){if(mode==1)cw::Field<float>(list,44)=777;else{cw::Field<unsigned>(list,48)=91;cw::Field<float>(list,52)=777;}}
void Lifecycle(){
    Setup();Check(!Start(2,1,50,5,Owner,Bridge).code,"reward owner acquires enemy session");const DWORD began=cw::lease.started;Advance(1000);
    Check(!Start(2,1,50,5,Owner,Bridge).code&&cw::lease.started==began,"idempotent owned start never extends TTL");
    Check(Start().code&&Start(2,1,25,5,Owner,Bridge).code,"manual steal and same-owner different parameters rejected");
    Check(!Stop().code&&!Stop(Owner+1,Bridge).code&&cw::lease.owner==Owner,"foreign stop never cancels reward");Check(Stop(Owner,Bridge+1).code&&cw::lease.owner==Owner,"wrong bridge cannot stop reward");
    cw::testRestore=false;Stop(Owner,Bridge);ContactWindowSnapshot(Context());Check(cw::lease.state==cw::CleanupPending&&shared.values[824]==2&&shared.values[828]==uint32_t(Owner&0xffffffffULL)&&shared.values[838]==11&&!shared.values[827]&&!shared.values[840],"failed restore retains inert owner/generation until confirmed cleanup");
    Hit(1);Check(calls==1&&!cw::changed,"cleanup-pending route passes through original without intervention");cw::testRestore=true;ContactWindowTick(Context());
    Check(cw::lease.state==cw::Empty&&!cw::testHook&&Start(2,1,50,5,Owner,Bridge).code,"cleanup releases owner and rejects late duplicate start");
    ContactWindowSnapshot(Context());Check(!shared.values[824]&&!shared.values[825]&&!shared.values[828]&&!shared.values[838]&&shared.values[833]==100,"empty snapshot clears owner/generation and publishes valid defaults");
    for(unsigned variant=0;variant<10;++variant){Setup();Start(2,1,50);
        if(variant==0)At<int>(combat::LockRva)=0;if(variant==1)At<BYTE>(0x717008)++;if(variant==2)cw::testActorGeneration++;
        if(variant==3)cw::testPlayerGeneration++;if(variant==4)At<int>(Status)=0;if(variant==5)At<int>(Status+612)++;
        if(variant==6)cw::testControlled=false;if(variant==7)cw::testGeneration=false;if(variant==8)cw::testHook=false;if(variant==9)At<BYTE>(0x3CF400)^=1;
        Hit(1);Check(calls==1&&!cw::changed&&cw::lease.state==cw::CleanupPending,"observed invalid context/code/hook terminates immediately before original");
        if(variant==0)At<int>(combat::LockRva)=2;if(variant==1)At<BYTE>(0x717008)--;if(variant==2)cw::testActorGeneration--;
        if(variant==3)cw::testPlayerGeneration--;if(variant==4)At<int>(Status)=150;if(variant==5)At<int>(Status+612)--;
        if(variant==6)cw::testControlled=true;if(variant==7)cw::testGeneration=true;if(variant==8)cw::testHook=true;if(variant==9)At<BYTE>(0x3CF400)^=1;
        Hit(1);Check(calls==2&&!cw::changed&&cw::lease.state==cw::CleanupPending,"restored context before next Tick cannot silently reactivate terminated lease");ContactWindowTick(Context());Check(cw::lease.state==cw::Empty,"terminal callback cleanup waits for callback exit");
    }
    for(unsigned b:{4u,5u,6u,8u,9u}){Setup();Start(2,1,50);behavior=b;Hit(1);Check(calls==1&&!cw::changed&&cw::lease.state==cw::CleanupPending,"post-original context/hook/code/generation loss is terminal before modification");}
    Setup();Start(2,0,50);behavior=2;Hit();Check(calls==2&&!cw::changed&&!cw::depth,"nested native contact invalidates outer observation without replay");
    Setup();Start(2,0,50);behavior=3;Check(FaultHit()&&calls==1&&!cw::depth&&cw::lease.state==cw::CleanupPending&&cw::endReason==cw::Fault,"native SEH propagates while depth and ownership are safely terminated");
    for(unsigned mode=1;mode<=3;++mode){Setup();Start(mode,0,mode==1?2.f:mode==2?50.f:0.f);cw::testBeforeChange=ForeignWrite;Hit();
        Check(!cw::changed&&(mode==1?List().window==777:List().timer[0].id==91&&List().timer[0].time==777),"atomic commit preserves intervening foreign timer/window writer");}
    Setup();Start(2,0,50,1);Advance(1000);Check(cw::lease.state==cw::Empty&&cw::endReason==cw::Deadline,"native deadline ends session at exact boundary");
    Setup();clockNow=cw::testNow=mechanics_combat::testNow=0xfffffe00;shared.hostHeartbeat=clockNow;Start(2,0,50,1);Advance(1001);Check(cw::lease.state==cw::Empty&&cw::endReason==cw::Deadline,"DWORD wrap preserves bounded deadline");
    Setup();Start();shared.hostHeartbeat=1;Hit();Check(cw::lease.state==cw::CleanupPending&&cw::endReason==cw::HostLost&&!cw::changed,"host loss blocks modification even before maintenance");
    Setup();Start();g_gameThread++;Hit();g_gameThread--;Check(calls==1&&!cw::changed&&cw::lease.state==cw::Active,"foreign thread always calls original and does not mutate game-thread ownership");
    Setup();Start();ContactWindowReset(Context());Check(cw::lease.state==cw::Empty&&cw::endReason==cw::Reset,"ResetAll requests and confirms native hook cleanup");
}
void ProtocolAndIdle(){
    Setup();const unsigned visits=cw::testListScans;for(unsigned i=0;i<100;++i){ContactWindowSnapshot(Context());ContactWindowTick(Context());}
    Check(cw::testListScans==visits&&shared.values[840]==63,"idle snapshots/ticks have no hitlist scan and cheap valid readiness hint");
    At<int>(combat::LockRva)=0;ContactWindowSnapshot(Context());Check(shared.values[840]==7,"changed lock removes enemy readiness in same snapshot");
    At<int>(combat::LockRva)=2;At<unsigned>(Enemy+1736)&=~4u;ContactWindowSnapshot(Context());Check(shared.values[840]==55,"group flag readiness is independent of timer modes");
    At<BYTE>(kSceneReadyRva)=0;ContactWindowSnapshot(Context());Check(!shared.values[840],"scene loss invalidates readiness immediately");
    for(unsigned variant=0;variant<14;++variant){Setup();double a[8]={2,0,0,5};unsigned slot=820;
        if(variant==0)a[0]=NAN;if(variant==1)a[0]=4.1;if(variant==2)a[0]=-1;if(variant==3)a[1]=2;
        if(variant==4)a[2]=1;if(variant==5)a[3]=0;if(variant==6)a[3]=31;if(variant==7)a[3]=1.5;
        if(variant==8)a[4]=-.5;if(variant==9)a[6]=1;if(variant==10){slot=821;a[0]=24;}if(variant==11){slot=821;a[0]=100.1;}
        if(variant==12){slot=821;a[0]=50.5;}if(variant==13){slot=822;a[0]=1;}
        Check(Call(slot,a).code&&cw::lease.state==cw::Empty,"protocol rejects invalid values, reserved argument, owner or duration");}
    Setup();double a[8]{};Check(Call(824,a).code&&Call(849,a).code,"observations and reserved contact-window slots cannot mutate native state");
}
}
int main(){g_base=reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr,kImageSize,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));if(!g_base)return 2;
    NativeCases();Guards();Lifecycle();ProtocolAndIdle();VirtualFree(reinterpret_cast<void*>(g_base),0,MEM_RELEASE);
    printf("ContactWindowTests: %u checks, %u failures\n",checks,failures);return failures?1:0;}
