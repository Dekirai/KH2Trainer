#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
namespace { DWORD clockNow=100000;DWORD WINAPI TestClock(){return clockNow;} }
#define GetTickCount TestClock
#define KH2DEV_PAYLOAD_TESTS
#define KH2_COMMAND_CHALLENGE_TESTS
#define KH2_MECHANICS_COMBAT_TESTS
#include "../../src/KH2Trainer.Bridge/TrainerBridge.cpp"
#undef GetTickCount
namespace {
namespace mc=mechanics_combat;
SharedState shared{};
constexpr uintptr_t Player=0x220000,Enemy=0x224000,Object=0x228000,Hit=0x229000,Defaults=0x22A000,
    Attack=0x22B000,OtherAttack=0x22C000,Actions=0x22D000,Vm=0x22E000,Wrapper=0x22F000,
    Bar=0x2A30000,Table=Bar+256,Status=0x2A17290+632;
constexpr uint64_t Owner=0xF123456789ABCDEFULL,Bridge=0x9ABCDEF012345678ULL;
unsigned checks=0,failures=0,moveCalls=0,contactCalls=0,queueCalls=0;
unsigned moveBehavior=0,contactBehavior=0,queueBehavior=0;
void Check(bool ok,const char* text){++checks;if(!ok){++failures;printf("FAIL %s\n",text);}}
uint32_t Encode(uintptr_t p){const uintptr_t region=p&~uintptr_t(0x1ffffff);for(unsigned i=1;i<64;++i){auto& cell=At<uintptr_t>(0x2B0D720+8*i);
    if(!cell||cell==region){cell=region;return 0x80000000u|(i<<25)|uint32_t(p&0x1ffffff);}}abort();}
uintptr_t Row(){return g_base+Table+8;}
uintptr_t Text(){return g_base+Table+8+2713*48;}
void __fastcall NativeMove(uintptr_t,uintptr_t actor,uintptr_t hit){
    ++moveCalls;if(moveBehavior==1)return;if(moveBehavior==7){mc::Field<unsigned>(hit,24)|=1;return;}
    const unsigned kind=mc::Class(mc::Field<BYTE>(hit,38));
    if(kind==4){float a=mc::Field<short>(Row(),12),b=mc::Field<short>(Row(),14);
        if(a==0&&b==0){a=At<float>(Defaults+36);b=At<float>(Defaults+40);}
        mc::Field<unsigned>(actor,384)=16;mc::Field<float>(actor,32)=b;mc::Field<float>(actor,36)=-a;mc::Field<float>(actor,40)=0;
    }else{float a=mc::Field<short>(Row(),12);if(a==32767)a=At<float>(Defaults+(kind==3?52:48));
        if(mc::Field<BYTE>(hit,38)==12||mc::Field<BYTE>(hit,38)==13)a*=.5f;
        mc::Field<float>(actor,3364)=a<0?-1.f:1.f;mc::Field<float>(actor,3376)=(fabsf(a)+At<float>(Status+456))*.1f;}
    mc::Field<unsigned>(hit,24)|=1;
    if(moveBehavior==2)mc::Field<float>(actor,36)=123;
    if(moveBehavior==3)mc::testTargetGeneration++;
    if(moveBehavior==4)mc::Field<BYTE>(hit,38)=5;
    if(moveBehavior==5){moveBehavior=0;mc::MoveCallback(g_base+mc::Descriptor,actor,hit);moveBehavior=5;}
    if(moveBehavior==6)RaiseException(0xE1234567,0,0,nullptr);
}
void __fastcall NativeContact(uintptr_t,uintptr_t actor,uintptr_t* first,uintptr_t*){
    ++contactCalls;if(contactBehavior==1)return;
    mc::Field<uintptr_t>(actor+912,280)=g_base+Actions;
    mc::Field<uintptr_t>(actor+912,288)=g_base+Vm+128;
    if(contactBehavior==2){ZeroMemory(reinterpret_cast<void*>(*first),200);*first=0;}
    if(contactBehavior==3)mc::Field<uintptr_t>(actor+912,280)=g_base+Actions+32;
    if(contactBehavior==4)mc::Field<int>(actor+912)=1;
    if(contactBehavior==5)mc::testTargetGeneration++;
    if(contactBehavior==6)mc::Field<unsigned>(g_base+Vm,56)=2;
    if(contactBehavior==7)mc::Field<unsigned>(actor+912,300)=1;
}
void __fastcall NativeQueue(uintptr_t ctl,const char* name){++queueCalls;Check(!strcmp(name,"mode_revenge"),"queue receives captured registered name only");
    if(queueBehavior==1)return;const int write=mc::Field<int>(ctl);mc::Field<uintptr_t>(ctl,8+16*write)=mc::Field<uintptr_t>(ctl,280);
    mc::Field<int>(ctl)=(write+1)%16;if(queueBehavior==2)mc::testTargetGeneration++;}
TrainerContext Context(){return MakeTrainerContext();}
void Setup(){
    ZeroMemory(reinterpret_cast<void*>(g_base),kImageSize);ZeroMemory(&shared,sizeof(shared));
    g_shared=&shared;g_gameThread=GetCurrentThreadId();g_disabled=0;g_initialized=false;g_hostExpired=false;g_snapshotSchedule={};
    actor_lifetime::observerStatus=actor_lifetime::Fault;clockNow=mc::testNow=100000;shared.hostHeartbeat=clockNow;
    mc::lease={};mc::moveHook={};mc::contactHook={};mc::depth=0;mc::invocation=mc::retiredOwner=0;mc::endReason=mc::moved=mc::queued=mc::lastContact=0;
    mc::cleanupAttempts=mc::lastCleanup=mc::lastReadiness=0;mc::readinessKnown=mc::diagnosticKnown=false;
    mc::testControlled=mc::testGenerations=mc::testPin=true;mc::testTargetGeneration=11;mc::testPlayerGeneration=12;
    mc::testMemoryType=MEM_IMAGE;mc::testForeignAllocation=false;mc::testProtectFail=-1;mc::testProtectCalls=0;mc::testActorVisits=0;
    mc::testMove=NativeMove;mc::testContact=NativeContact;mc::testQueue=NativeQueue;
    moveCalls=contactCalls=queueCalls=moveBehavior=contactBehavior=queueBehavior=0;
    command_challenge::bridge=Bridge;command_challenge::bridgeBase=g_base;command_challenge::randomAttempted=true;
    At<BYTE>(kSceneReadyRva)=At<BYTE>(0x9BA8D0)=1;At<uintptr_t>(kItemTableRva)=g_base+0x240000;
    At<uintptr_t>(0x716868)=g_base+0x210000;At<int>(0x716884)=1;At<uintptr_t>(0x9BA920)=g_base+0x211000;
    At<uintptr_t>(0x2A105D0)=At<uintptr_t>(0x2A171C8)=g_base+Player;
    At<uintptr_t>(Player+1472)=g_base+0x2A17290;At<unsigned>(Player+1736)=0x1000080;
    At<int>(0x2A17290)=At<int>(0x2A17290+4)=100;At<int>(0x2A17290+608)=1;At<int>(0x2A17290+612)=11;At<unsigned>(0x2A17290+616)=Encode(g_base+Player);
    At<unsigned>(Player+2704)=Encode(g_base+Enemy);
    At<unsigned>(Enemy)=Encode(g_base+mc::Descriptor);At<unsigned>(Enemy+4)=Encode(g_base+Enemy);At<unsigned>(Enemy+8)=Encode(g_base+Object);
    At<unsigned>(Enemy+1736)=0x12;At<uintptr_t>(Enemy+1472)=g_base+Status;
    At<unsigned>(Object)=301;At<BYTE>(Object+4)=4;
    At<int>(Status)=At<int>(Status+4)=150;At<int>(Status+612)=5;At<unsigned>(Status+616)=Encode(g_base+Enemy);At<float>(Status+456)=10;
    At<uintptr_t>(Player+3528)=g_base+combat::LockRva;At<uintptr_t>(combat::LockRva+56)=g_base+Player;
    At<int>(combat::LockRva)=2;At<unsigned>(combat::LockRva+4)=Encode(g_base+Enemy);
    for(const auto& p:mc::kPins)memcpy(reinterpret_cast<void*>(g_base+p.rva),p.bytes,p.size);
    At<uintptr_t>(mc::Descriptor)=g_base+mc::Vtable;At<uintptr_t>(mc::MoveSlot)=g_base+0x419D80;At<uintptr_t>(mc::ContactSlot)=g_base+0x419D90;
    At<uintptr_t>(mechanics_attack_table::BarGlobal)=g_base+Bar;At<uintptr_t>(mechanics_attack_table::TableGlobal)=g_base+Table;
    At<unsigned>(Bar-16)=0x30000;At<unsigned>(Bar-12)=0x23234141;At<unsigned>(Bar-8)=1;
    At<unsigned>(Bar)=0x01524142;At<int>(Bar+4)=1;At<unsigned>(Bar+8)=Encode(g_base+Bar);
    At<uint16_t>(Bar+16)=2;At<unsigned>(Bar+20)=mechanics_attack_table::Tag;At<unsigned>(Bar+24)=Encode(g_base+Table);
    At<unsigned>(Bar+28)=8+2713*48+128;At<unsigned>(Table)=6;At<unsigned>(Table+4)=2713;
    At<uintptr_t>(0x2AE5760)=g_base+Defaults;At<float>(Defaults+36)=5;At<float>(Defaults+40)=8;At<float>(Defaults+48)=20;At<float>(Defaults+52)=30;
    At<unsigned>(Hit+20)=Encode(g_base+Enemy);At<unsigned>(Hit+32)=Encode(Row());At<BYTE>(Hit+38)=At<BYTE>(Hit+39)=4;
    mc::Field<BYTE>(Row(),10)=4;mc::Field<short>(Row(),12)=5;mc::Field<short>(Row(),14)=10;
    At<unsigned>(Attack+16)=Encode(g_base+Enemy);At<uintptr_t>(Attack+48)=Row();
    strcpy_s(reinterpret_cast<char*>(Text()),128,"mode_revenge");mc::Field<int>(Row(),24)=int(Text()-Row());
    At<uintptr_t>(Enemy+912+272)=g_base+Actions;At<uintptr_t>(Enemy+912+264)=g_base+Wrapper;
    At<unsigned>(Wrapper+4)=Encode(g_base+Enemy);At<uintptr_t>(Enemy+1456)=g_base+Vm;At<unsigned>(Actions)=Encode(Text());
    for(double& v:shared.values)v=NAN;
    Check(Context().player==g_base+Player&&Context().status==g_base+0x2A17290&&combat::PlayerReady(Context()),"fixture exercises real player/phase admission");
}
TrainerResult Call(unsigned slot,const double a[8]){TrainerResult r{};Check(MechanicsCombatHandle(Context(),slot,a,r),"combat slot routed");return r;}
TrainerResult Start(unsigned mode=1,float h=2,float v=3,float r=2,unsigned duration=5,uint64_t owner=0,uint64_t instance=0){
    double a[8]={h,v,r,double(duration),double(uint32_t(owner)),double(uint32_t(owner>>32)),double(uint32_t(instance)),double(uint32_t(instance>>32))};
    if(mode==2){ZeroMemory(a,sizeof(a));a[0]=duration;a[1]=uint32_t(owner);a[2]=uint32_t(owner>>32);a[3]=uint32_t(instance);a[4]=uint32_t(instance>>32);}
    return Call(mode==1?780:mode==2?781:782,a);
}
TrainerResult Stop(uint64_t owner=0,uint64_t instance=0){double a[8]={double(uint32_t(owner)),double(uint32_t(owner>>32)),double(uint32_t(instance)),double(uint32_t(instance>>32))};return Call(783,a);}
void Move(){mc::testCaller=g_base+0x411046;mc::MoveCallback(g_base+mc::Descriptor,g_base+Enemy,g_base+Hit);}
bool FaultMove(){bool caught=false;__try{Move();}__except(GetExceptionCode()==0xE1234567?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){caught=true;}return caught;}
void Contact(){uintptr_t first=g_base+Attack,second=g_base+OtherAttack;mc::testCaller=g_base+0x3D2219;mc::ContactCallback(g_base+mc::Descriptor,g_base+Enemy,&first,&second);}
void Advance(unsigned ms){clockNow+=ms;mc::testNow=clockNow;shared.hostHeartbeat=clockNow;MechanicsCombatTick(Context());}
void Wire(unsigned command,const double a[8]){shared.commandId=command;shared.commandIssuedAt=clockNow;memcpy(shared.arguments,a,sizeof(shared.arguments));++shared.requestSequence;
    TrainerFrame();Check(shared.requestSequence==shared.responseSequence,"TrainerFrame acknowledges real mechanics command");}
void Movement(){
    Setup();double a[8]={2,3,2,5};Wire(1780,a);Check(shared.resultCode==0&&mc::lease.mode==1,"real1780 dispatch installs movement hook");
    BYTE row[48];memcpy(row,reinterpret_cast<void*>(Row()),48);Move();
    Check(moveCalls==1&&mc::moved==1&&At<float>(Enemy+32)==20&&At<float>(Enemy+36)==-15&&At<float>(Enemy+40)==0,"class4 scales only fresh native horizontal/vertical result");
    Check(!memcmp(row,reinterpret_cast<void*>(Row()),48)&&At<int>(Status)==150,"atkp parameters and HP are unchanged");
    MechanicsCombatSnapshot(Context());Check(shared.values[784]==1&&shared.values[793]==1&&shared.values[798]==5&&shared.values[799]==10&&shared.values[804]==-5&&shared.values[805]==10&&shared.values[815]==301,"observed diagnostics preserve original native values");
    ZeroMemory(a,sizeof(a));Wire(1783,a);Check(!mc::lease.mode&&At<uintptr_t>(mc::MoveSlot)==g_base+0x419D80&&At<float>(Enemy+32)==20,"real stop restores callback without undoing native movement");
    for(unsigned variant=0;variant<7;++variant){Setup();mc::Field<short>(Row(),12)=variant==0?0:variant==1?0:variant==2?32767:variant==3?5:variant==4?-10:variant==5?5:100;
        mc::Field<short>(Row(),14)=variant==0?0:variant==1?10:variant==2?10:variant==3?0:variant==4?-4:variant==5?10:10;
        if(variant==5)moveBehavior=2;Start();Move();
        if(variant==0)Check(mc::moved==1&&At<float>(Enemy+32)==16&&At<float>(Enemy+36)==-15,"zero pair uses native global defaults");
        if(variant==1)Check(mc::moved==1&&At<float>(Enemy+32)==20&&At<float>(Enemy+36)==0,"partial zero pair remains literal");
        if(variant==2)Check(mc::moved==0&&At<float>(Enemy+36)==-32767,"pair32767 is not a fallback and exceeds bounded intervention");
        if(variant==3)Check(mc::moved==1&&At<float>(Enemy+32)==0&&At<float>(Enemy+36)==-15,"zero horizontal component remains zero");
        if(variant==4)Check(mc::moved==1&&At<float>(Enemy+32)==-8&&At<float>(Enemy+36)==30,"signed pair keeps native direction/sign");
        if(variant==5)Check(mc::moved==0&&At<float>(Enemy+36)==123,"unexpected native output is preserved");
        if(variant==6)Check(mc::moved==0&&At<float>(Enemy+36)==-100,"scaled component cap rejects entire movement transaction");}
    for(unsigned code:{1u,3u,12u,13u,14u})for(short raw:{short(-10),short(0),short(32767)}){
        Setup();At<BYTE>(Hit+38)=At<BYTE>(Hit+39)=BYTE(code);mc::Field<BYTE>(Row(),10)=BYTE(code);mc::Field<short>(Row(),12)=raw;
        Start();Move();float value=raw==32767?(mc::Class(code)==3?30.f:20.f):float(raw);if(code==12||code==13)value*=.5f;
        Check(moveCalls==1&&mc::moved==1&&mc::Close(At<float>(Enemy+3376),(fabsf(value)+10)*.2f),"scalar defaults, signed value, current-code half and native status contribution preserved");
        Check(At<float>(Enemy+32)==0&&At<float>(Enemy+36)==0,"scalar intervention does not invent pair velocity");}
    Setup();At<BYTE>(Hit+38)=At<BYTE>(Hit+39)=3;mc::Field<BYTE>(Row(),10)=3;mc::Field<short>(Row(),12)=10;
    At<float>(Enemy+3364)=1;At<float>(Enemy+3376)=2;Start();Move();Check(mc::moved==0&&At<float>(Enemy+3376)==2,"unchanged old recoil is never rescaled");
    for(unsigned mutation=0;mutation<7;++mutation){Setup();Start();
        if(mutation==0)moveBehavior=1;if(mutation==1)At<BYTE>(Hit+38)=3;if(mutation==2)At<unsigned>(Hit+24)=1;
        if(mutation==3)At<unsigned>(Hit+20)=Encode(g_base+Player);if(mutation==4)mc::Field<BYTE>(Row(),10)=5;
        if(mutation==5)moveBehavior=3;if(mutation==6)moveBehavior=4;
        Move();Check(moveCalls==1&&mc::moved==0,"refused, processed, mismatched or recycled hit receives no intervention");}
    Setup();Start();mc::testCaller=g_base+0x411047;mc::MoveCallback(g_base+mc::Descriptor,g_base+Enemy,g_base+Hit);
    Check(moveCalls==1&&!mc::moved,"wrong caller passes through original exactly once");
    Setup();Start();g_gameThread++;Move();g_gameThread--;Check(moveCalls==1&&!mc::moved,"wrong thread passes through without modifier");
    Setup();Start(1,0,0,0);Move();Check(mc::moved==1&&At<float>(Enemy+32)==0&&At<float>(Enemy+36)==0,"zero factors remove the validated native contribution");
    Setup();Start();moveBehavior=5;Move();Check(moveCalls==2&&!mc::moved&&At<float>(Enemy+32)==10,"nested native hit passes through and cancels outer postprocessing");
    Setup();Start();moveBehavior=6;Check(FaultMove()&&moveCalls==1&&!mc::lease.mode&&mc::endReason==mc::Fault&&!mc::depth&&!mc::moved,"native exception propagates while ending ownership and unwinding callback depth");
    MechanicsCombatTick(Context());Check(!mc::moveHook.base,"exception-ended wrapper is restored on maintenance");
    Setup();Start(1,2,3,2,1);clockNow=mc::testNow=101001;shared.hostHeartbeat=clockNow;Move();Check(moveCalls==1&&!mc::moved,"callback deadline gate applies even before next trainer tick");
    Setup();Start();command_challenge::bridge++;Move();Check(moveCalls==1&&!mc::moved,"new bridge identity invalidates old lease before next tick");
    Setup();At<float>(Enemy+32)=10;At<float>(Enemy+36)=-5;At<unsigned>(Enemy+384)=16;Start();moveBehavior=7;Move();
    Check(moveCalls==1&&!mc::moved&&At<float>(Enemy+32)==10&&At<float>(Enemy+36)==-5,"unchanged preexisting launch vector is not rescaled merely because hit was marked processed");
}
void Contacts(){
    Setup();double a[8]={5};Wire(1781,a);Check(shared.resultCode==0&&mc::lease.mode==2,"real1781 dispatch installs contact hook");Contact();
    Check(contactCalls==1&&queueCalls==1&&mc::queued==1&&At<int>(Enemy+912)==1&&At<uintptr_t>(Enemy+920)==g_base+Actions,"new registered natural contact action is queued once");
    MechanicsCombatSnapshot(Context());char decoded[32]{};for(unsigned i=0;i<8;++i){const uint32_t word=uint32_t(shared.values[807+i]);memcpy(decoded+i*4,&word,4);}
    Check(shared.values[806]==4&&!strcmp(decoded,"mode_revenge")&&!(shared.validValues[798/64]&(uint64_t(1)<<(798%64))),"contact name published without invented movement diagnostics");
    Stop();Check(At<int>(Enemy+912)==1&&At<uintptr_t>(Enemy+920)==g_base+Actions,"stop preserves accepted native queue entry");
    Setup();Start(2);contactBehavior=2;Contact();Check(mc::queued==1&&queueCalls==1,"destroyed original contact objects are never reread after callback");
    for(unsigned behavior:{1u,3u,4u,5u,6u,7u}){Setup();Start(2);contactBehavior=behavior;Contact();Check(contactCalls==1&&!queueCalls&&!mc::queued,"unchanged/wrong action, busy queue, new generation and blocked VM cannot replay");}
    for(unsigned mutation=0;mutation<10;++mutation){Setup();Start(2);
        if(mutation==0)At<unsigned>(Attack+8)=0x40;if(mutation==1)At<unsigned>(Attack+8)=0x100;
        if(mutation==2)mc::Field<BYTE>(Row(),19)=2;if(mutation==3)mc::Field<int>(Row(),24)=0;
        if(mutation==4)mc::Field<int>(Row(),24)=-1;if(mutation==5)memset(reinterpret_cast<void*>(Text()),'x',32);
        if(mutation==6)At<unsigned>(Attack+16)=Encode(g_base+Player);if(mutation==7)At<unsigned>(Actions+32)=Encode(Text());
        if(mutation==8)At<unsigned>(Wrapper+4)=Encode(g_base+Player);if(mutation==9)At<uintptr_t>(Attack+48)=Row()+1;
        Contact();Check(contactCalls==1&&!queueCalls&&!mc::queued,"native contact gates, bounded ASCII/name identity and table membership enforced");}
    Setup();Start(2);queueBehavior=1;Contact();Check(queueCalls==1&&!mc::queued&&mc::lastContact==mc::QueueRefused,"queue receipt requires ring acknowledgement");
    Setup();Start(2);queueBehavior=2;Contact();Check(queueCalls==1&&!mc::queued&&!mc::lease.mode&&At<int>(Enemy+912)==1,"generation change after queue preserves native work but rejects receipt");
    Setup();double combined[8]={2,3,2,5};Wire(1782,combined);Move();Contact();Check(shared.resultCode==0&&mc::moved==1&&mc::queued==1,"real1782 supports both independent natural paths");
}
void Ownership(){
    Setup();Check(!Start(3,2,3,2,5,Owner,Bridge).code,"owned combined lease accepted");
    Check(Start().code&&mc::lease.owner==Owner,"manual start cannot steal reward");
    Check(!Stop().code&&!Stop(Owner+1,Bridge).code&&mc::lease.owner==Owner&&mc::Hooks(),"foreign stop leaves both owned hooks installed");
    Check(Stop(Owner,Bridge+1).code&&mc::lease.owner==Owner,"wrong bridge cannot stop reward");
    Check(!Stop(Owner,Bridge).code&&!mc::lease.mode&&!mc::moveHook.base&&!mc::contactHook.base,"matching stop clears lease and exact hook ownership");
    Check(Start(3,2,3,2,5,Owner,Bridge).code&&!mc::lease.mode,"late duplicate of most recently ended owner cannot restart effect");
    MechanicsCombatSnapshot(Context());Check(shared.values[784]==0&&shared.values[787]==0&&shared.values[788]==0&&shared.values[789]==0&&shared.values[795]==1,"inactive typed snapshot retains valid factors and clears ownership");
    for(unsigned mutation=0;mutation<10;++mutation){Setup();Start();
        if(mutation==0)clockNow+=5000;if(mutation==1)At<BYTE>(0x717008)++;if(mutation==2)mc::testTargetGeneration++;
        if(mutation==3)mc::testPlayerGeneration++;if(mutation==4)At<uintptr_t>(0x9BA920)=0;if(mutation==5)At<int>(combat::LockRva)=0;
        if(mutation==6)At<unsigned>(combat::LockRva+4)=Encode(g_base+Player);if(mutation==7)At<uintptr_t>(0x2A11478)=1;
        if(mutation==8)shared.hostHeartbeat=0;if(mutation==9)At<uintptr_t>(mc::MoveSlot)=g_base+0x123456;
        mc::testNow=clockNow;MechanicsCombatTick(Context());Check(!mc::lease.mode&&!mc::moveHook.base,"deadline/context/host/foreign callback releases without reacquisition");
        if(mutation==9)Check(At<uintptr_t>(mc::MoveSlot)==g_base+0x123456,"foreign callback is never overwritten during cleanup");}
    Setup();clockNow=mc::testNow=0xfffffff0;shared.hostHeartbeat=clockNow;Start(1,2,3,2,1);Advance(1001);Check(mc::endReason==mc::Deadline,"native deadline handles DWORD wrap");
    Setup();Start();MechanicsCombatReset(Context());Check(!mc::lease.mode&&mc::endReason==mc::Reset&&!mc::moveHook.base,"reset releases owned callback");
    Setup();for(unsigned i=0;i<1000;++i)MechanicsCombatTick(Context());Check(!mc::testActorVisits,"idle tick never scans live actor list");
    MechanicsCombatSnapshot(Context());const unsigned scans=mc::testActorVisits;for(unsigned i=0;i<100;++i)MechanicsCombatSnapshot(Context());Check(scans>0&&mc::testActorVisits==scans,"readiness bounded to500ms cache");
}
void Guards(){
    for(const auto& pin:mc::kPins){Setup();At<BYTE>(pin.rva+pin.size-1)^=1;Check(Start().code&&!mc::lease.mode,"each original body/table pin checks its final byte");}
    for(unsigned mutation=0;mutation<13;++mutation){Setup();
        if(mutation==0)At<uintptr_t>(mc::Descriptor)=0;if(mutation==1)At<unsigned>(Table+4)=2714;if(mutation==2)At<unsigned>(Bar-12)=0;
        if(mutation==3)At<unsigned>(Enemy+2704)=Encode(g_base+Enemy);if(mutation==4)At<unsigned>(Player+2704)=0;
        if(mutation==5)At<int>(Status+612)=0;if(mutation==6)At<unsigned>(Status+616)=Encode(g_base+Player);
        if(mutation==7)mc::testGenerations=false;if(mutation==8)mc::testPin=false;if(mutation==9)mc::testControlled=false;
        if(mutation==10)mc::testMemoryType=MEM_PRIVATE;if(mutation==11)mc::testForeignAllocation=true;if(mutation==12)At<unsigned>(Enemy+2488)=4;
        Check(Start().code&&!mc::lease.mode,"structural actor/table/generation/hook ownership guards reject invalid acquisition");}
    Setup();for(unsigned i=1;i<64;++i)if(!At<uintptr_t>(0x2B0D720+8*i)){At<unsigned>(Enemy+2704)=0x80000000u|(i<<25);break;}
    Check(!mc::Listed(g_base+Enemy),"nonzero packed next with absent segment does not truncate list to success");
    Setup();mc::testProtectFail=2;Check(Start(3).code&&!mc::lease.mode&&!mc::moveHook.base&&At<uintptr_t>(mc::MoveSlot)==g_base+0x419D80,"partial second-hook installation rolls first hook back");
    Setup();Start();mc::testProtectFail=mc::testProtectCalls;Stop();Check(mc::moveHook.base!=0,"failed cleanup retains own hook for bounded retry");Advance(250);Check(!mc::moveHook.base,"pending cleanup retries and restores original");
    Setup();Start();mc::testMemoryType=MEM_PRIVATE;Stop();for(unsigned i=0;i<4;++i)Advance(250);
    const unsigned retries=mc::cleanupAttempts;for(unsigned i=0;i<1000;++i)MechanicsCombatTick(Context());
    Check(mc::moveHook.base&&mc::cleanupAttempts==retries,"persistent cleanup failure has no per-frame protection retry");
    mc::testMemoryType=MEM_IMAGE;Advance(1000);Check(!mc::moveHook.base&&At<uintptr_t>(mc::MoveSlot)==g_base+0x419D80,"delayed repair after four attempts restores callback through low-rate retry");
    Setup();double bad[8]={NAN,1,1,5};Check(Call(780,bad).code==2,"NaN factor rejected");bad[0]=4;Check(Call(780,bad).code==2,"factor upper bound rejected");bad[0]=1;bad[3]=31;Check(Call(780,bad).code==2,"duration upper bound rejected");bad[3]=5;bad[4]=.5;Check(Call(780,bad).code==2,"fractional owner rejected");
    Check(Start(1,1,1,1,5,Owner,0).code&&Start(1,1,1,1,5,0,Bridge).code,"partial identity is rejected");
    Setup();MechanicsCombatSnapshot(Context());Check(isnan(shared.values[798])&&isnan(shared.values[806])&&isnan(shared.values[807]),"unobserved diagnostics remain unavailable");
}
}
int main(){setvbuf(stdout,nullptr,_IONBF,0);g_base=reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr,kImageSize,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));if(!g_base)return 2;
    Movement();Contacts();Ownership();Guards();printf("MechanicsCombatTests: %u checks, %u failures\n",checks,failures);
    VirtualFree(reinterpret_cast<void*>(g_base),0,MEM_RELEASE);return failures?1:0;}
