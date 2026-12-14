#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <limits>
namespace { DWORD fakeNow=100000; DWORD WINAPI DiscoveryNow(){return fakeNow;} }
#define GetTickCount DiscoveryNow
#define KH2DEV_PAYLOAD_TESTS
#define KH2_ACTOR_LIFETIME_TESTS
#define KH2_COMMAND_CHALLENGE_TESTS
#define KH2_DISCOVERY_WORLD_TESTS
#define KH2_WORLD_TESTS
#define KH2_CAMERA_EXTRA_TESTS
#include "../../src/KH2Trainer.Bridge/TrainerBridge.cpp"
// Also builds before root wire integration; pragma-once avoids a duplicate afterwards.
namespace { 
#include "../../src/KH2Trainer.Bridge/DiscoveryWorldFeatures.inl"
}
#undef GetTickCount

// All objects are private allocated memory. The optional native arithmetic tests
// execute only the pinned original counter leaves against these synthetic objects.
namespace {
namespace dw=discovery_world;
SharedState fixture{};
unsigned checks=0,failures=0,cameraCalls=0,cameraWrites=0,followCalls=0,comboCalls=0;
constexpr uintptr_t Actor=0x10000,Status=0x15000,ActorController=0x18000,ControllerVt=0x1A000;
constexpr uintptr_t Scheduler=0x20000,Heap=0x24000,FollowNode=0x30000,CameraNode=0x31000;
constexpr uintptr_t Combo=mission_features::kStorage+880,Ship=0x50000,Tuning=0xC1008;
constexpr uint64_t Owner=0xFEDCBA9876543210ULL;
void Check(bool value,const char* label){++checks;if(!value){++failures;printf("FAIL: %s\n",label);}}
uint32_t Encode(uintptr_t p) {
    const uintptr_t region=p&~uintptr_t(0x1FFFFFF);
    for(unsigned i=1;i<64;++i) {
        auto& v=At<uintptr_t>(0x2B0D720+8*i);
        if(!v||v==region){v=region;return 0x80000000u|(i<<25)|static_cast<uint32_t>(p&0x1FFFFFF);}
    }
    abort();
}
TrainerContext Context(){return MakeTrainerContext();}
void __fastcall SetCamera(void*,const dw::Vec* e,const dw::Vec* t,const dw::Vec* u) {
    ++cameraWrites;At<dw::Vec>(0xAC1020+72)=*e;At<dw::Vec>(0xAC1020+88)=*t;At<dw::Vec>(0xAC1020+104)=*u;
}
void __fastcall SetRoll(void*,const dw::Vec*,const dw::Vec*,float f){At<float>(0xAC1020+120)=f;}
void __fastcall SetFov(void*,float,int){}
void __fastcall CameraFrame(void*){++cameraCalls;}
void __fastcall FollowFrame(void*){++followCalls;}
void __fastcall ComboAdd(uintptr_t p,int n,float allowance) {
    ++comboCalls;auto& current=dw::Field<int>(p,56);auto& peak=dw::Field<int>(p,80);
    current+=n;
    if(current>peak) {
        peak=current;auto& threshold=dw::Field<int>(p,40);auto& flags=dw::Field<unsigned>(p,24);
        if(threshold>0 && (dw::Field<int>(p,32)<=threshold?current>=threshold:current<=threshold))flags|=8;
        if(threshold && current>threshold)threshold=current;
    }
    dw::Field<float>(p,84)=allowance;
}
void __fastcall ComboReset(uintptr_t p){++comboCalls;dw::Field<int>(p,56)=0;dw::Field<float>(p,84)=0;dw::Field<unsigned>(p,24)&=~8u;}
void __fastcall ComboSceneChange(uintptr_t p,int n,float allowance){ComboAdd(p,n,allowance);At<int>(mission_features::kStorage+1072)=2;}
void Setup() {
    DWORD old=0;VirtualProtect(reinterpret_cast<void*>(g_base),kImageSize,PAGE_READWRITE,&old);
    ZeroMemory(reinterpret_cast<void*>(g_base),kImageSize);ZeroMemory(&fixture,sizeof(fixture));
    fakeNow=100000;g_shared=&fixture;fixture.hostHeartbeat=fakeNow;g_gameThread=GetCurrentThreadId();g_disabled=0;g_hostExpired=false;
    actor_lifetime::observerStatus=actor_lifetime::Fault;
    cameraCalls=cameraWrites=followCalls=comboCalls=0;g_snapshotSchedule={};
    world_features::ClearCamera();world_features::beforeHeldCameraFrame=nullptr;
    world_features::testSetCamera=SetCamera;world_features::testSetRoll=SetRoll;world_features::testSetFov=SetFov;world_features::testCameraFrame=CameraFrame;
    camera_extra::pending={};camera_extra::extensionBeforeFollow=nullptr;camera_extra::testNow=fakeNow;
    camera_extra::testFollow=FollowFrame;camera_extra::testBeforeSwap=nullptr;
    dw::orbit={};dw::follow={};dw::followSerial=0;dw::followNonce=0;dw::orbitEndedReason=0;
    dw::testComboAdd=ComboAdd;dw::testComboReset=ComboReset;
    command_challenge::bridge=0;command_challenge::bridgeBase=0;command_challenge::randomAttempted=false;command_challenge::testRandom=true;
    for(const auto& pin:discovery_world_pins::Pins)memcpy(reinterpret_cast<void*>(g_base+pin.rva),pin.bytes,pin.size);
    for(const auto& pin:mission_event_features::code)memcpy(reinterpret_cast<void*>(g_base+pin.rva),pin.bytes,pin.size);
    memcpy(reinterpret_cast<void*>(g_base+0x164860),camera_extra::FollowBytes,sizeof(camera_extra::FollowBytes));
    memcpy(reinterpret_cast<void*>(g_base+0x430B60),camera_extra::RecenterBytes,sizeof(camera_extra::RecenterBytes));
    memcpy(reinterpret_cast<void*>(g_base+0x430B40),camera_extra::SnapBytes,sizeof(camera_extra::SnapBytes));
    memcpy(reinterpret_cast<void*>(g_base+0x165A40),camera_extra::RecenterSetter,sizeof(camera_extra::RecenterSetter));
    memcpy(reinterpret_cast<void*>(g_base+0x165BC0),camera_extra::SnapSetter,sizeof(camera_extra::SnapSetter));
    memcpy(reinterpret_cast<void*>(g_base+0x164E70),camera_extra::ControllerGetter,sizeof(camera_extra::ControllerGetter));
    At<BYTE>(kSceneReadyRva)=1;At<int>(0x716884)=1;At<uintptr_t>(kItemTableRva)=g_base+0x41000;
    At<uintptr_t>(0x2A105D0)=g_base+Actor;At<uintptr_t>(Actor+1472)=g_base+Status;
    At<uint32_t>(Status+616)=Encode(g_base+Actor);At<int>(Status)=100;At<int>(Status+4)=120;At<int>(Status+608)=1;
    At<unsigned>(Actor+1736)=0x80;At<uint32_t>(Actor)=Encode(g_base+ActorController);At<uintptr_t>(ActorController)=g_base+ControllerVt;
    At<uintptr_t>(0x716868)=g_base+Scheduler;At<uintptr_t>(0x9BA920)=g_base+Heap;At<uintptr_t>(0x9BA888)=g_base+0x40000;
    At<uintptr_t>(camera_extra::Controller+80)=g_base+Actor;
    At<BYTE>(0x717008)=2;At<BYTE>(0x717009)=3;
    At<uintptr_t>(Scheduler+16)=g_base+FollowNode;At<uintptr_t>(Scheduler+24)=g_base+CameraNode;
    At<uintptr_t>(FollowNode)=g_base+0x164860;At<uintptr_t>(FollowNode+88)=g_base+Scheduler;
    At<unsigned>(FollowNode+96)=1;At<int>(FollowNode+100)=26000;At<uintptr_t>(FollowNode+120)=g_base+CameraNode;
    At<uintptr_t>(CameraNode)=g_base+0x19CBA0;At<uintptr_t>(CameraNode+88)=g_base+Scheduler;
    At<unsigned>(CameraNode+96)=3;At<int>(CameraNode+100)=30000;At<uintptr_t>(CameraNode+128)=g_base+FollowNode;
    At<float>(camera_extra::Controller+88)=300;At<float>(camera_extra::Controller+212)=100;At<float>(camera_extra::Controller+216)=500;
    At<float>(0xAC1840+76)=1;At<float>(0xAC1840+80)=1;
    At<dw::Vec>(0xAC1020+72)={10,20,-70,1};At<dw::Vec>(0xAC1020+88)={10,20,30,1};At<dw::Vec>(0xAC1020+104)={0,-1,0,0};
    At<uint64_t>(0x9A98B0)=0x0000003A4A32484BULL;
    At<uintptr_t>(mission_features::kMission)=g_base+mission_features::kStorage;At<uintptr_t>(mission_features::kDescriptor)=g_base+0x80000;
    At<unsigned>(mission_features::kStorage)=42;At<unsigned>(mission_features::kStorage+4)=1;At<int>(mission_features::kStorage+1072)=1;
    At<uintptr_t>(mission_features::kStorage+8)=g_base+0x80000;At<uintptr_t>(mission_features::kStorage+96)=g_base+0x81000;
    At<int>(mission_features::kStorage+1048)=1;At<uintptr_t>(mission_features::kStorage+976)=g_base+Combo;
    At<uintptr_t>(Combo)=g_base+0x5C9DF8;At<unsigned>(Combo+24)=1;At<int>(Combo+36)=100;At<int>(Combo+56)=10;At<int>(Combo+80)=20;At<float>(Combo+84)=60;
    At<uintptr_t>(0x5C9DF8+32)=g_base+0x3FA4C0;At<uintptr_t>(0x5C9DF8+40)=g_base+0x3FA880;
    Check(command_challenge::Identity(Context()),"private bridge identity available");
}
TrainerResult Call(unsigned slot,double first=0,double second=0) {
    double args[8]={first,second};TrainerResult r{};Check(DiscoveryWorldHandle(Context(),slot,args,r),"discovery slot routed");return r;
}
TrainerResult Orbit(bool stop=false,uint64_t owner=Owner,uint64_t instance=0) {
    if(!instance)instance=command_challenge::bridge;
    double args[8]{};unsigned at=stop?0:2;
    if(!stop){args[0]=30;args[1]=2;}
    args[at]=uint32_t(owner);args[at+1]=uint32_t(owner>>32);args[at+2]=uint32_t(instance);args[at+3]=uint32_t(instance>>32);
    TrainerResult r{};DiscoveryWorldHandle(Context(),stop?524:523,args,r);return r;
}
void Advance(unsigned ms){fakeNow+=ms;camera_extra::testNow=fakeNow;fixture.hostHeartbeat=fakeNow;}
void FollowUpdate() {
    At<uintptr_t>(Scheduler+32)=g_base+FollowNode;
    camera_extra::FollowFrame(reinterpret_cast<void*>(g_base+FollowNode));
    At<uintptr_t>(Scheduler+32)=0;
}
void CameraTests() {
    Setup();Check(!Orbit().code&&dw::orbit.active&&world_features::freeCamera,"Twitch orbit captures normal camera without preparation");
    Check(Orbit().code&&!Call(524).code&&!Orbit(true,Owner+1).code&&dw::orbit.owner==Owner,"duplicate acquisition rejected and foreign-owner release acknowledges without changing owner");
    Check(Orbit(true,Owner,command_challenge::bridge+1).code&&dw::orbit.active,"stale bridge token cannot release current orbit");
    Advance(100);world_features::CameraFrame(reinterpret_cast<void*>(g_base+CameraNode));
    Check(cameraCalls==1&&cameraWrites==1&&fabsf(world_features::eye.x-4.766404f)<0.001f&&world_features::target.z==30,"render callback rotates eye around unchanged focus and calls normal frame once");
    DiscoveryWorldSnapshot(Context());Check(fixture.values[525]==1&&fixture.values[526]==1.9&&fixture.values[529]==2&&fixture.values[527]==uint32_t(Owner&UINT32_MAX),"owned snapshot reports active remaining source and token");
    world_features::fovEnabled=true;Check(!Orbit(true).code&&!world_features::freeCamera&&world_features::fovEnabled,"owned stop preserves an independent FOV override");
    Check(dw::orbitEndedReason==4&&!world_features::beforeHeldCameraFrame,"explicit stop drops callback and reason");
    Setup();Check(!Call(523,30,1).code,"manual orbit accepts zero owner and nonce");Advance(1000);DiscoveryWorldTick(Context());
    Check(!dw::orbit.active&&!world_features::freeCamera&&dw::orbitEndedReason==1,"native duration ends orbit without reacquisition");
    Setup();Check(world_features::CaptureCamera()&&Orbit().code,"orbit never takes a manual held camera");
    Check(!Call(520,90).code&&fabs(world_features::eye.x+90)<0.001&&fabs(world_features::eye.z-30)<0.001,"manual orbit step changes eye, not target");
    Check(!Call(521,-50).code&&fabs(world_features::Length(world_features::Sub(world_features::eye,world_features::target))-50)<0.001,"dolly scales distance with focus preserved");
    for(unsigned change=0;change<8;++change) {
        Setup();Check(!Orbit().code,"cleanup fixture starts");
        switch(change) {
        case 0:fixture.hostHeartbeat=fakeNow-5001;break;
        case 1:At<BYTE>(0x717009)^=1;break;
        case 2:At<uintptr_t>(0x9BA920)+=8;break;
        case 3:At<int>(0xAC1528)=1;break;
        case 4:At<int>(Status)=0;break;
        case 5:world_features::eye.x+=17;break;
        case 6:world_features::heldRoll+=0.2f;break;
        case 7:At<uintptr_t>(0x2A105D0)=0;break;
        }
        const float edited=world_features::eye.x;DiscoveryWorldTick(Context());
        Check(!dw::orbit.active&&!world_features::beforeHeldCameraFrame,"context or foreign edit terminates owned orbit");
        if(change==5||change==6)Check(world_features::freeCamera&&world_features::eye.x==edited&&dw::orbitEndedReason==3,"foreign camera edits stay held and untouched");
        else Check(dw::orbitEndedReason==2,"scene and connection cancellation identified");
    }
    Setup();Check(!Orbit().code,"reset fixture starts");DiscoveryWorldReset(Context());Check(!dw::orbit.active&&dw::orbitEndedReason==5,"reset cancels ownership");
    Setup();Check(!Orbit().code,"wrong thread fixture starts");++g_gameThread;DiscoveryWorldTick(Context());Check(dw::orbit.active,"foreign thread cannot mutate camera lease");g_gameThread=GetCurrentThreadId();DiscoveryWorldReset(Context());
}
void FollowTests() {
    Setup();Check(!Call(522,75).code&&dw::followSerial==1&&dw::follow.state==1&&At<float>(camera_extra::Controller+88)==300,"follow ACK queues without early write");
    Check(Call(522,20).code&&dw::followSerial==1,"busy follow does not advance serial");FollowUpdate();
    Check(followCalls==1&&At<float>(camera_extra::Controller+88)==400&&dw::follow.state==2&&!dw::follow.pending,"distance applies immediately before exactly one normal update");
    FollowUpdate();Check(followCalls==2&&dw::follow.state==2,"completed follow never writes a second request");
    Check(!Call(522,0).code&&dw::followSerial==2,"new follow receives next serial");DiscoveryWorldReset(Context());Check(dw::follow.state==3&&dw::followSerial==2,"reset cancels pending follow but preserves serial");
    dw::followSerial=UINT32_MAX;Check(!Call(522,100).code&&dw::followSerial==1,"follow serial wraps and skips zero");
    DiscoveryWorldReset(Context());Check(!Call(522,50,4294967295.0).code&&dw::followNonce==UINT32_MAX,"optional follow nonce preserves exact uint32 high bits");
    FollowUpdate();DiscoveryWorldSnapshot(Context());Check(fixture.values[543]==UINT32_MAX&&fixture.values[534]==2,"follow result retains nonce through completion");
    Check(Call(522,50,-1).code&&Call(522,50,0.5).code&&Call(522,50,4294967296.0).code,"invalid follow nonce rejected before queuing");
    Check(!Call(522,75).code&&dw::followNonce==0,"manual follow retains compatible zero nonce");
    ++g_gameThread;DiscoveryWorldTick(Context());DiscoveryWorldReset(Context());FollowUpdate();Check(dw::follow.pending,"foreign thread including callback does not cancel pending follow state");g_gameThread=GetCurrentThreadId();
    for(unsigned change=0;change<7;++change) {
        Setup();Check(!Call(522,75).code,"queued follow fixture");
        switch(change){case 0:Advance(1501);break;case 1:At<float>(camera_extra::Controller+216)=600;break;case 2:At<BYTE>(camera_extra::Controller+65)=1;break;case 3:At<BYTE>(0x717008)^=1;break;case 4:fixture.hostHeartbeat=0;break;case 5:world_features::freeCamera=true;break;case 6:At<BYTE>(0x165110)^=1;break;}
        FollowUpdate();Check(dw::follow.state==3&&!dw::follow.pending&&At<float>(camera_extra::Controller+88)==300&&followCalls==1,"stale follow never writes but preserves one normal callback");
    }
}
void NativeComboLeaves() {
    Setup();DWORD old=0;
    Check(VirtualProtect(reinterpret_cast<void*>(g_base+0x3F9000),0x2000,PAGE_EXECUTE_READWRITE,&old)!=FALSE,"private pinned leaves executable");
    FlushInstructionCache(GetCurrentProcess(),reinterpret_cast<void*>(g_base+0x3F9000),0x2000);
    dw::testComboAdd=reinterpret_cast<dw::ComboAddFn>(g_base+0x3FA790);dw::testComboReset=reinterpret_cast<dw::ComboResetFn>(g_base+0x3FA860);
    At<int>(Combo+40)=25;
    Check(!Call(531,20).code&&At<int>(Combo+56)==30&&At<int>(Combo+80)==30&&At<int>(Combo+40)==30&&(At<unsigned>(Combo+24)&8)&&At<float>(Combo+84)==60,"real pinned native addition preserves allowance and runs threshold callback");
    Check(!Call(530).code&&At<int>(Combo+56)==0&&At<int>(Combo+80)==30&&At<float>(Combo+84)==0&&!(At<unsigned>(Combo+24)&8),"real pinned reset clears current allowance and latch but preserves record");
    At<int>(Combo+80)=200;Check(!Call(531,5,12).code&&At<int>(Combo+80)==200&&At<float>(Combo+84)==12,"native record above maximum is preserved");
    At<int>(Combo+80)=0;At<int>(Combo+56)=50;Check(!Call(531,1).code&&At<int>(Combo+80)==51,"native peak below current is accepted and updated");
}
void ComboTests() {
    Setup();Check(!Call(531,5).code&&comboCalls==1&&At<float>(Combo+84)==60,"default combo addition keeps active allowance");
    Check(Call(531,999).code&&comboCalls==1,"combo overflow rejected without native call");
    At<int>(Combo+40)=17;At<int>(Combo+80)=0;At<uintptr_t>(Combo+64)=1;
    Check(Call(531,1).code==0&&comboCalls==2,"unreached threshold does not dereference unrelated HUD");
    Check(Call(531,1).code&&comboCalls==2,"reached threshold validates HUD before callback");
    for(unsigned gate=0;gate<7;++gate) {
        Setup();switch(gate){case 0:fixture.hostHeartbeat=0;break;case 1:At<int>(mission_features::kStorage+1048)=0;break;case 2:At<int>(mission_features::kStorage+1072)=2;break;case 3:At<uintptr_t>(Combo)=0;break;case 4:At<uintptr_t>(0x5C9DF8+32)=1;break;case 5:At<float>(Combo+84)=std::numeric_limits<float>::quiet_NaN();break;case 6:At<int>(Status)=0;break;}
        Check(Call(531,1).code&&Call(530).code&&!comboCalls,"combo admission rejects invalid scene registry state and values");
    }
    Setup();dw::testComboAdd=ComboSceneChange;
    Check(Call(531,5).code==4&&comboCalls==1&&At<int>(Combo+56)==15,"changed post-call scene returns unconfirmed once without retry or stale restoration");
    NativeComboLeaves();
}
void SoundReady(bool existing=false) {
    Setup();At<unsigned>(Combo+24)=5;At<int>(Combo+40)=15;At<int>(Combo+80)=0;At<unsigned>(Combo+52)=1001;
    At<int>(0xAD9390)=existing?79:80;At<int>(0x2B0D920)=-2;At<unsigned>(0x728450)=1;
    for(unsigned i=0;i<80;++i)At<int>(0xAD9250+4*i)=i;
    At<int>(0x7282F0)=7;At<int>(0x7282F0+4)=1;At<int>(0x7282F0+8)=1;
    if(existing){At<uintptr_t>(0xAD93B0)=At<uintptr_t>(0xAD93B8)=g_base+0xAD80D0+56*79;Encode(g_base+0xAD80D0);}
}
void SoundTests() {
    SoundReady();Check(dw::ComboSoundReady(1001)&&!Call(531,5).code,"initialized pool permits ordinary combo threshold sound");
    SoundReady(true);Check(dw::ComboSoundReady(1001)&&!Call(531,5).code,"active bounded list and distinct free records permit append");
    for(unsigned change=0;change<12;++change) {
        SoundReady(true);switch(change){
        case 0:At<int>(0xAD9250+78*4)=80;break;
        case 1:At<int>(0xAD9250+78*4)=-1;break;
        case 2:At<int>(0xAD9250+78*4)=77;break;
        case 3:At<int>(0xAD9250+78*4)=79;break;
        case 4:At<uintptr_t>(0xAD93B8)+=56;break;
        case 5:At<uint32_t>(0xAD80D0+56*79+32)=Encode(g_base+0xAD80D0+56*79);break;
        case 6:At<uintptr_t>(0xAD93A0)=At<uintptr_t>(0xAD93A8)=At<uintptr_t>(0xAD93B0);break;
        case 7:At<int>(0x2B0D920)=0;break;
        case 8:At<int>(0xAC1838)=2;break;
        case 9:At<unsigned>(0x728450)=0;break;
        case 10:for(unsigned i=0;i<64;++i)At<uintptr_t>(0x2B0D720+8*i)=0;break;
        case 11:At<float>(0xAC1020+72)=std::numeric_limits<float>::quiet_NaN();break;
        }
        Check(Call(531,5).code&&!comboCalls&&At<int>(Combo+56)==10,"unsafe sound allocation or list rejected before combo changes");
    }
    for(unsigned gate=0;gate<3;++gate) {
        SoundReady();At<int>(0xAD9250+79*4)=-1;
        if(gate==0)At<BYTE>(0xAD93C0)=1;else if(gate==1)At<int>(0xAD9390)=16;else At<int>(0xAD93C4)=25;
        Check(!Call(531,5).code,"native admission gate safely skips unavailable sound without blocking combo");
    }
    for(bool missingBank:{false,true}) {
        SoundReady();DWORD old=0;
        for(const auto& pin:discovery_world_pins::Pins)if(pin.group==4||pin.group==16)
            Check(VirtualProtect(reinterpret_cast<void*>((g_base+pin.rva)&~uintptr_t(4095)),(pin.rva%4096)+pin.size,PAGE_EXECUTE_READWRITE,&old)!=FALSE,"private sound dependency executable");
        FlushInstructionCache(GetCurrentProcess(),reinterpret_cast<void*>(g_base),kImageSize);
        if(missingBank)At<int>(0x7282F0+8)=0;
        dw::testComboAdd=reinterpret_cast<dw::ComboAddFn>(g_base+0x3FA790);
        Check(!Call(531,5).code,"real pinned combo callback reaches real sound producer on private pool");
        const uintptr_t record=0xAD80D0+56*79;
        Check(At<int>(0xAD9390)==79&&At<int>(0xAD93C4)==1&&At<uintptr_t>(0xAD93B0)==g_base+record&&At<uintptr_t>(0xAD93B8)==g_base+record,"native allocator reserves once and appends correct record");
        Check(At<int>(record+16)==1&&At<int>(record+20)==1&&At<uintptr_t>(record+24)==(missingBank?UINTPTR_MAX:7)&&At<BYTE>(record+52)==(missingBank?3:1)&&At<BYTE>(record+53)==1,"native sound request preserves bank lookup and unavailable-bank behavior");
        Check(!memcmp(reinterpret_cast<void*>(g_base+record),reinterpret_cast<void*>(g_base+0xAC1020+72),16),"native sound copies current primary bank eye through verified CL1 contract");
    }
}
void ShipReady() {
    Setup();At<uintptr_t>(gummi::ModuleRva)=g_base+gummi::ModuleVtableRva;At<uintptr_t>(gummi::ModuleRva+8)=g_base+0x90000;
    At<int>(gummi::ModuleRva+36)=1;At<uintptr_t>(gummi::ModeListRva)=g_base+gummi::ModuleRva;
    At<uintptr_t>(gummi::HeapRva)=At<uintptr_t>(gummi::ModuleHeapRva)=g_base+0xA0000;At<uintptr_t>(gummi::SchedulerRva)=g_base+0x90000;
    At<int>(gummi::MissionPhaseRva)=8;At<uintptr_t>(gummi::PlayerRva)=g_base+Ship;
    At<uintptr_t>(gummi::DescriptorRva)=g_base+gummi::DescriptorVtableRva;At<uint32_t>(Ship)=Encode(g_base+gummi::DescriptorRva);
    At<uintptr_t>(Ship+0x550)=g_base+Ship+0x570;At<uintptr_t>(Ship+0x570)=g_base+gummi::StateVtableRva;
    At<float>(Ship+0x578)=42;At<int>(Ship+0x57C)=120;At<int>(Ship+0x5D8)=2;
    At<uintptr_t>(Ship+1376)=g_base+Tuning;At<uintptr_t>(0xAEF508)=g_base+Tuning-8;At<int>(Tuning-4)=1;
    for(unsigned offset:{4u,8u,12u,16u,20u,24u,64u,68u,72u})At<float>(Tuning+offset)=1;
    At<float>(Tuning+28)=4;At<float>(Tuning+32)=30;At<float>(Tuning+36)=10;At<dw::Vec>(Ship+1128)={0,0,1,0};
}
void GummiTests() {
    for(unsigned direction=0;direction<4;++direction) {
        ShipReady();BYTE expected[0x1410];memcpy(expected,reinterpret_cast<void*>(g_base+Ship),sizeof(expected));
        auto f=[&](unsigned off,float v){memcpy(expected+off,&v,4);};
        f(1112,direction==0?-1.f:direction==1?1.f:0.f);f(1116,direction==2?1.f:direction==3?-1.f:0.f);
        f(1120,0);f(1124,0);f(1504,2);f(1508,30);f(1512,30);f(1144,0);f(1148,0);f(1152,1);f(1156,0);
        f(1488,10*0.017453292519943295f*0.5f*((direction==0||direction==3)?-1.f:1.f));f(1492,0);
        unsigned flags=0x6400;memcpy(expected+5132,&flags,4);
        Check(!Call(540,direction,50).code,"each turbulence direction accepted");
        Check(!memcmp(expected,reinterpret_cast<void*>(g_base+Ship),sizeof(expected)),"turbulence changes exactly native reaction fields, no HP score save or shared tuning");
        Check(Call(540,direction,50).code,"active native impulse is never replaced");
    }
    for(unsigned change=0;change<10;++change) {
        ShipReady();switch(change){case 0:At<int>(gummi::MissionPhaseRva)=7;break;case 1:At<float>(Ship+0x578)=0;break;case 2:At<unsigned>(Ship+5132)=0x80;break;case 3:At<float>(Ship+1512)=1;break;case 4:At<float>(Tuning+32)=0;break;case 5:At<float>(Tuning+36)=100;break;case 6:At<dw::Vec>(Ship+1128)={};break;case 7:fixture.hostHeartbeat=0;break;case 8:At<uintptr_t>(Ship+1376)+=128;break;case 9:At<float>(Ship+1488)=std::numeric_limits<float>::infinity();break;}
        BYTE before[0x1410];memcpy(before,reinterpret_cast<void*>(g_base+Ship),sizeof(before));
        Check(Call(540,0,50).code&&!memcmp(before,reinterpret_cast<void*>(g_base+Ship),sizeof(before)),"unsafe turbulence rejected without any ship mutation");
    }
    ShipReady();DWORD old=0,unused=0;BYTE before[0x1410];memcpy(before,reinterpret_cast<void*>(g_base+Ship),sizeof(before));
    Check(VirtualProtect(reinterpret_cast<void*>(g_base+Ship),4096,PAGE_READONLY,&old)!=FALSE,"private ship page readonly");
    Check(Call(540,0,50).code&&!memcmp(before,reinterpret_cast<void*>(g_base+Ship),sizeof(before)),"unwritable reaction fields reject atomically");
    VirtualProtect(reinterpret_cast<void*>(g_base+Ship),4096,old,&unused);
}
void PinsAndArguments() {
    for(const auto& p:discovery_world_pins::Pins) {
        if(p.group==8)ShipReady();else if(p.group==16)SoundReady();else Setup();
        At<BYTE>(p.rva+p.size-1)^=1;
        Check(p.group==1?Orbit().code!=0:p.group==2?Call(522,50).code!=0:p.group==4?Call(531,1).code!=0:p.group==16?Call(531,5).code!=0:Call(540,0,50).code!=0,"every complete original byte pin rejects a last-byte mutation");
    }
    for(unsigned slot:{520u,521u,522u,523u,524u,530u,531u,540u}) {
        Setup();double args[8]{};args[7]=1;TrainerResult r{};
        DiscoveryWorldHandle(Context(),slot,args,r);Check(r.code!=0,"nonzero unused command tail rejected");
        args[7]=0;args[0]=std::numeric_limits<double>::quiet_NaN();DiscoveryWorldHandle(Context(),slot,args,r);Check(r.code!=0,"NaN rejected");
    }
    Setup();DiscoveryWorldCapabilities();DiscoveryWorldSnapshot(Context());
    for(unsigned s=520;s<=539;++s)Check((fixture.supportedCapabilities[s/64]&(uint64_t(1)<<(s%64)))!=0,"camera and combo capabilities include high protocol bank");
    Check(fixture.values[539]==0&&fixture.values[538]==0&&fixture.values[536]==uint32_t(command_challenge::bridge),"idle snapshot serial reason and bridge nonce");
}
void Wire(unsigned command,const double* args) {
    fixture.commandId=command;fixture.commandIssuedAt=fakeNow;memcpy(fixture.arguments,args,sizeof(fixture.arguments));
    InterlockedIncrement(&fixture.requestSequence);TrainerFrame();
    Check(fixture.responseSequence==fixture.requestSequence,"actual TrainerFrame acknowledges expanded protocol command");
}
void WireTests() {
    Setup();double args[8]={30,2};Wire(1523,args);
    Check(!fixture.resultCode&&fixture.values[525]==1&&fixture.values[529]==1,"actual wire dispatch publishes manual orbit ownership");
    const auto sequence=fixture.snapshotSequence;
    for(unsigned i=0;i<10;++i){Advance(1);TrainerFrame();}
    Check(fixture.snapshotSequence==sequence,"new feature snapshots retain100ms cadence between commands");
    ZeroMemory(args,sizeof(args));Wire(1114,args);
    Check(!dw::orbit.active&&!world_features::freeCamera&&fixture.values[538]==5,"actual global reset clears owned orbit");
    args[0]=80;Wire(1522,args);Check(!fixture.resultCode&&fixture.values[534]==1&&fixture.values[539]==1,"wire publishes queued follow with serial");
    FollowUpdate();Advance(100);TrainerFrame();Check(fixture.values[534]==2&&fixture.values[539]==1,"next snapshot confirms matching request completion");
    Setup();args[0]=30;args[1]=2;Wire(1523,args);fixture.hostHeartbeat=0;TrainerFrame();
    Check(g_hostExpired&&!dw::orbit.active&&!world_features::beforeHeldCameraFrame&&fixture.values[538]==2,"actual expired frame releases orbit without a live host");
    Setup();ZeroMemory(args,sizeof(args));args[0]=5;Wire(1531,args);
    Check(!fixture.resultCode&&comboCalls==1&&fixture.values[479]==15,"actual combo wire reaches one native call and existing current-combo readout");
    ShipReady();args[0]=2;args[1]=50;Wire(1540,args);
    Check(!fixture.resultCode&&At<float>(Ship+1512)==30&&fixture.values[541]==0&&fixture.values[542]==30,"actual turbulence wire publishes native remaining impulse");
}
}
int main() {
    g_base=reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr,kImageSize,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE));if(!g_base)return 2;
    CameraTests();FollowTests();ComboTests();SoundTests();GummiTests();PinsAndArguments();WireTests();
    printf("Discovery world tests: %u checks, %u failures. Private memory only; pinned combo leaves executed on synthetic objects.\n",checks,failures);
    VirtualFree(reinterpret_cast<void*>(g_base),0,MEM_RELEASE);return failures?1:0;
}
