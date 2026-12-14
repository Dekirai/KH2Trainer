// REA implementation: native camera geometry, mission COMBOCOUNTER and Gummi reactions.
// Included after existing camera/mission/Gummi/gameplay helpers. No idle list scans.
#pragma once
#include "DiscoveryWorldPins.inl"
namespace discovery_world {
using Vec=world_features::Vec4;
template<class T>T& Field(uintptr_t p,size_t offset) { return *reinterpret_cast<T*>(p+offset); }
bool Range(uintptr_t p,size_t n) { return p && Readable(reinterpret_cast<const void*>(p),n); }
bool Allowed() { return world_features::CallbackWritesAllowed() && g_base; }
bool Pins(unsigned group) {
    for(const auto& p:discovery_world_pins::Pins)
        if((p.group&group) && (!Range(g_base+p.rva,p.size) ||
           memcmp(reinterpret_cast<const void*>(g_base+p.rva),p.bytes,p.size))) return false;
    return true;
}
bool Args(const double* a,unsigned used) {
    if(!a) return false;
    for(unsigned i=0;i<8;++i) if(!isfinite(a[i]) || (i>=used && a[i]!=0)) return false;
    return true;
}
bool Token(double low,double high,uint64_t& value) {
    if(!IsInteger(low,0,4294967295.0) || !IsInteger(high,0,4294967295.0)) return false;
    value=static_cast<uint32_t>(low)|(uint64_t(static_cast<uint32_t>(high))<<32);
    return true;
}
bool SameVec(const Vec& a,const Vec& b) { return !memcmp(&a,&b,sizeof(a)); }
bool RotateEye(const Vec& eye,const Vec& target,const Vec& up,double degrees,Vec& result) {
    if(!world_features::VectorsValid(eye,target,up) || !isfinite(degrees) || fabs(degrees)>180) return false;
    const double r=degrees*0.017453292519943295,c=cos(r),s=sin(r);
    const double x=double(eye.x)-target.x,z=double(eye.z)-target.z;
    result={static_cast<float>(target.x+x*c+z*s),eye.y,static_cast<float>(target.z+z*c-x*s),eye.w};
    return world_features::VectorsValid(result,target,up);
}
bool DollyEye(const Vec& eye,const Vec& target,const Vec& up,double percent,Vec& result) {
    if(!world_features::VectorsValid(eye,target,up) || !isfinite(percent) || percent<-50 || percent>100) return false;
    const double factor=1+percent/100;
    result={static_cast<float>(target.x+(eye.x-target.x)*factor),
        static_cast<float>(target.y+(eye.y-target.y)*factor),
        static_cast<float>(target.z+(eye.z-target.z)*factor),eye.w};
    return world_features::VectorsValid(result,target,up) &&
        world_features::Length(world_features::Sub(result,target))>=10;
}
struct Orbit {
    bool active=false; uint64_t owner=0; DWORD started=0,last=0,duration=0;
    double degreesPerSecond=0;
    camera_extra::Lease scene{};
    Vec eye{},target{},up{}; float roll=0;
} orbit;
struct Follow {
    bool pending=false; unsigned state=0; DWORD started=0;
    float requested=0,minimum=0,maximum=0,curve=0;
    camera_extra::Lease scene{};
} follow;
uint32_t followSerial=0;
uint32_t followNonce=0;
unsigned orbitEndedReason=0; // 1 duration, 2 context, 3 foreign camera, 4 stop, 5 reset
bool OwnCamera() {
    using namespace world_features;
    return orbit.active && freeCamera && SameCameraScene() &&
        SameVec(eye,orbit.eye) && SameVec(target,orbit.target) && SameVec(up,orbit.up) && heldRoll==orbit.roll;
}
void EndOrbit(unsigned reason=4) {
    if(!g_gameThread || g_gameThread!=GetCurrentThreadId()) return;
    // Only trainer-owned memory is changed. Never restore an old native camera bank.
    if(OwnCamera()) {
        world_features::freeCamera=false;
        if(!world_features::fovEnabled) world_features::ClearCamera();
    }
    if(orbit.active)orbitEndedReason=reason;
    orbit={};
    world_features::beforeHeldCameraFrame=nullptr;
}
unsigned OrbitInvalidReason() {
    camera_extra::Lease fresh{};
    if(!Allowed()||!camera_extra::FreshLease(fresh)||!camera_extra::SameLease(fresh,orbit.scene))return 2;
    return OwnCamera()?0:3;
}
void OrbitFrame() {
    if(!orbit.active) return;
    const unsigned reason=OrbitInvalidReason();
    if(reason) { EndOrbit(reason); return; }
    const DWORD now=GetTickCount();
    if(static_cast<DWORD>(now-orbit.started)>=orbit.duration) { EndOrbit(1); return; }
    const DWORD elapsed=now-orbit.last;
    orbit.last=now;
    // A delayed render is not permission for a large jump through the scene.
    const double seconds=(elapsed>100?100:elapsed)/1000.0;
    Vec next{};
    if(!RotateEye(orbit.eye,orbit.target,orbit.up,orbit.degreesPerSecond*seconds,next)) { EndOrbit(3); return; }
    world_features::eye=orbit.eye=next;
}
bool FollowBounds(float& low,float& high,float& curve) {
    using namespace camera_extra;
    low=At<float>(Controller+212);high=At<float>(Controller+216);curve=At<float>(Controller+220);
    const float current=At<float>(Controller+88);
    if(!isfinite(low)||!isfinite(high)||!isfinite(curve)||!isfinite(current)||
       low<10||high<low||high>10000||current<low||current>high||curve<0||curve>10) return false;
    const double height=150-double(high-low)*double(high-low)*curve;
    return isfinite(height) && fabs(height)<=1000000 &&
        Writable(reinterpret_cast<void*>(g_base+Controller+88),sizeof(float));
}
bool FollowValid(camera_extra::Lease& fresh) {
    float low=0,high=0,curve=0;
    return follow.pending && Allowed() && !world_features::freeCamera &&
        static_cast<DWORD>(GetTickCount()-follow.started)<=1500 &&
        camera_extra::FreshLease(fresh) && camera_extra::SameLease(fresh,follow.scene) &&
        !camera_extra::pending.action && !At<BYTE>(camera_extra::Controller+64) &&
        !At<BYTE>(camera_extra::Controller+65) && FollowBounds(low,high,curve) &&
        low==follow.minimum && high==follow.maximum && curve==follow.curve;
}
void CancelFollow() {
    if(!camera_extra::ThreadReady())return;
    if(follow.pending)follow.state=3;
    follow.pending=false;camera_extra::extensionBeforeFollow=nullptr;
}
void BeforeFollow(void* task) {
    camera_extra::Lease fresh{};
    if(!FollowValid(fresh) || !camera_extra::CurrentTask(task,fresh) || !Pins(2)) {CancelFollow();return;}
    At<float>(camera_extra::Controller+88)=follow.requested;
    follow.pending=false;follow.state=2;camera_extra::extensionBeforeFollow=nullptr;
}
void CameraHandle(const TrainerContext& c,unsigned slot,const double* a,TrainerResult& result) {
    result={3,L"The normal playable camera is unavailable."};
    if(c.base!=g_base || !camera_extra::ThreadReady())return;
    if(slot==524) {
        uint64_t owner=0,instance=0;
        if(!Args(a,4)||!Token(a[0],a[1],owner)||!Token(a[2],a[3],instance)) {result={2,L"Invalid camera owner."};return;}
        if((owner || instance) && (!owner || !command_challenge::Identity(c) || instance!=command_challenge::bridge)) {
            result={3,L"This camera request belongs to a different bridge session."};return;
        }
        if(orbit.active && orbit.owner!=owner) {result={0,L"A different camera owner's orbit was left unchanged."};return;}
        EndOrbit();result={0,L"Owned camera orbit stopped."};return;
    }
    if(slot==520 || slot==521) {
        if(!Args(a,1)||!isfinite(a[0])) {result={2,L"Invalid camera adjustment."};return;}
        if(orbit.active) {result={3,L"End the current orbit before adjusting the held camera."};return;}
        Vec next{};
        if(!Allowed()||!Pins(1)||!WorldCameraExtraIsHeld()) {result={3,L"Hold the camera first."};return;}
        const bool valid=slot==520?RotateEye(world_features::eye,world_features::target,world_features::up,a[0],next):
            DollyEye(world_features::eye,world_features::target,world_features::up,a[0],next);
        if(!valid) {result={2,L"Use orbit -180..180 degrees or dolly -50..100 percent with a valid focus."};return;}
        world_features::eye=next;result={0,L"Held camera adjusted around its current focus."};return;
    }
    if(slot==522) {
        if(!Args(a,2)||a[0]<0||a[0]>100||!IsInteger(a[1],0,4294967295.0)) {result={2,L"Choose a following-camera distance from 0 to 100 percent with an optional request nonce."};return;}
        camera_extra::Lease scene{},fresh{};float low=0,high=0,curve=0;
        if(orbit.active||follow.pending||world_features::freeCamera||camera_extra::pending.action||
           At<BYTE>(camera_extra::Controller+64)||At<BYTE>(camera_extra::Controller+65)||
           !camera_extra::FreshLease(scene)||!FollowBounds(low,high,curve)||!Pins(2)||!camera_extra::CodeReady())return;
        if(!camera_extra::ChangeHook(scene.scheduler,true)||!camera_extra::FreshLease(fresh)||
           !camera_extra::SameLease(scene,fresh))return;
        follow={true,1,GetTickCount(),static_cast<float>(low+(high-low)*(a[0]/100)),low,high,curve,fresh};
        if(!++followSerial)++followSerial;
        followNonce=static_cast<uint32_t>(a[1]);
        camera_extra::extensionBeforeFollow=BeforeFollow;
        result={0,L"Following-camera distance queued once for its next normal update."};return;
    }
    if(slot==523) {
        uint64_t owner=0,instance=0;
        if(!Args(a,6)||fabs(a[0])<1||fabs(a[0])>90||a[1]<1||a[1]>120||!Token(a[2],a[3],owner)||!Token(a[4],a[5],instance)) {
            result={2,L"Orbit needs speed -90..90 degrees per second (not zero), duration 1..120 seconds and a valid owner."};return;
        }
        if((owner || instance) && (!owner || !command_challenge::Identity(c) || instance!=command_challenge::bridge)) {
            result={3,L"This camera request belongs to a different bridge session."};return;
        }
        if(orbit.active) {result={3,L"A camera orbit is already active."};return;}
        camera_extra::Lease scene{},fresh{};
        if(world_features::freeCamera||follow.pending||camera_extra::pending.action||
           At<BYTE>(camera_extra::Controller+64)||At<BYTE>(camera_extra::Controller+65)||
           !camera_extra::FreshLease(scene)||!Pins(1))return;
        if(!world_features::CaptureCamera())return;
        if(!camera_extra::FreshLease(fresh)||!camera_extra::SameLease(scene,fresh)) {
            world_features::freeCamera=false;return;
        }
        const DWORD now=GetTickCount();
        orbit={true,owner,now,now,static_cast<DWORD>(a[1]*1000),a[0],fresh,
            world_features::eye,world_features::target,world_features::up,world_features::heldRoll};
        orbitEndedReason=0;
        world_features::beforeHeldCameraFrame=OrbitFrame;
        result={0,L"Camera orbit started. The normal camera resumes when this owned orbit ends."};return;
    }
    result={1,L"This camera value is read-only."};
}
struct Combo {
    mission_features::View mission{};
    mission_features::ComboView value{};
    uintptr_t hud=0; unsigned sound=0; int threshold=0;
};
bool ComboReady(const TrainerContext& c,Combo& out) {
    if(!mission_features::ReadView(c,out.mission) ||
       !mission_event_features::Stable(c,out.mission) ||
       !mission_features::ReadCombo(out.mission,out.value))return false;
    const uintptr_t p=out.mission.mission+880,vt=g_base+0x5C9DF8;
    if(!Range(vt,48)||Field<uintptr_t>(vt,32)!=g_base+0x3FA4C0||
       Field<uintptr_t>(vt,40)!=g_base+0x3FA880||!Writable(reinterpret_cast<void*>(p+24),64))return false;
    out.hud=Field<uintptr_t>(p,64);out.sound=Field<unsigned>(p,52);out.threshold=Field<int>(p,40);
    return true;
}
bool SameCombo(const Combo& a,const Combo& b) {
    return mission_features::SameView(a.mission,b.mission)&&mission_features::SameCombo(a.value,b.value)&&
        a.hud==b.hud && a.sound==b.sound && a.threshold==b.threshold;
}
bool SoundPoolList(uintptr_t head,uintptr_t tail,bool (&used)[80]) {
    const uintptr_t pool=g_base+0xAD80D0;
    uintptr_t previous=0;
    for(unsigned count=0;head;++count) {
        if(count>=80 || head<pool || head>=pool+56*80 || (head-pool)%56)return false;
        const unsigned index=static_cast<unsigned>((head-pool)/56);
        if(used[index])return false;
        used[index]=true;previous=head;
        head=DecodePacked(Field<uint32_t>(head,32));
    }
    return previous==tail;
}
bool ComboSoundReady(unsigned sound) {
    if(!Pins(16))return false;
    // The producer immediately ignores nonpositive signed IDs. Its own inhibit,
    // reserve and per-frame gates likewise return before touching the pool.
    if(static_cast<int32_t>(sound)<=0)return true;
    audio_requests::Sample sample{};
    if(!audio_requests::ReadSample(sample))return false;
    if(audio_requests::Gates(sample))return true;
    if(!Writable(reinterpret_cast<void*>(g_base+0xAD80D0),56*80)||
       !Range(g_base+0xAD9250,80*4)||!Writable(reinterpret_cast<void*>(g_base+0xAD9390),56)||
       !Writable(reinterpret_cast<void*>(g_base+0x728450),4)||!At<unsigned>(0x728450)||!Range(g_base+0x7282F0,27*12)||
       !Range(g_base+0x2B0D720,64*8)||!Range(g_base+0x2B0D920,4)||At<int>(0x2B0D920)>=-1)return false;
    //1DEB50 explicitly passes CL=1 to19CE40. That selects AC1020+128*bank.
    const int bank=At<int>(0xAC1838);
    if(bank<0||bank>1||!Range(g_base+0xAC1020+128*bank+72,16)||
       !world_features::VFinite(At<Vec>(0xAC1020+128*bank+72)))return false;
    bool used[80]{};
    for(int i=0;i<sample.free;++i) {
        const int index=At<int>(0xAD9250+4*i);
        if(index<0||index>=80||used[index])return false;
        used[index]=true;
    }
    //1DD8D0 temporarily links retiring records through+36 in AD93A0/A8;
    // these overlap the active+32 list until its second pass removes them.
    // Require that pass complete. Free and active records must be disjoint.
    if(At<uintptr_t>(0xAD93A0)||At<uintptr_t>(0xAD93A8)||
       !SoundPoolList(At<uintptr_t>(0xAD93B0),At<uintptr_t>(0xAD93B8),used))return false;
    const uintptr_t selected=g_base+0xAD80D0+56*At<int>(0xAD9250+4*(sample.free-1));
    if(At<uintptr_t>(0xAD93B8)) {
        // Native encode must find an existing region or a writable empty slot.
        // Refuse a full table instead of its native wraparound encoding.
        bool encodable=false;
        const uintptr_t region=selected&~uintptr_t(0x1FFFFFF);
        for(unsigned i=0;i<64;++i) {
            const uintptr_t r=At<uintptr_t>(0x2B0D720+8*i);
            if(r==region){encodable=true;break;}
            if(r==UINTPTR_MAX){encodable=Writable(reinterpret_cast<void*>(g_base+0x2B0D720+8*i),8);break;}
        }
        if(!encodable)return false;
    }
    audio_requests::Sample fresh{};
    return audio_requests::ReadSample(fresh)&&audio_requests::Same(sample,fresh);
}
using ComboAddFn=void(__fastcall*)(uintptr_t,int,float);
using ComboResetFn=void(__fastcall*)(uintptr_t);
#ifdef KH2_DISCOVERY_WORLD_TESTS
ComboAddFn testComboAdd=nullptr;ComboResetFn testComboReset=nullptr;
#endif
void ComboHandle(const TrainerContext& c,unsigned slot,const double* a,TrainerResult& result) {
    result={3,L"A registered mission combo counter in active gameplay is required."};
    if(!Args(a,slot==530?0:2)|| (slot==531&&(!IsInteger(a[0],1,999)||a[1]<0||a[1]>3600))) {
        result={2,L"Choose a combo addition of 1..999 and an allowance of 0..3600 native ticks."};return;
    }
    Combo before{},fresh{};
    if(!ComboReady(c,before)||!Pins(4))return;
    int next=0;float allowance=0;
    if(slot==531) {
        allowance=a[1]==0?before.value.allowance:static_cast<float>(a[1]);
        const int64_t sum=int64_t(before.value.current)+static_cast<int>(a[0]);
        if(sum>before.value.maximum) {result={2,L"The combo addition would exceed this mission's maximum."};return;}
        next=static_cast<int>(sum);
        // Native3F9F20 only reaches the +32 callback on a new peak which meets
        // the direction-sensitive threshold, and only while flag8 is clear.
        const bool reaches=before.value.initial<=before.threshold?next>=before.threshold:next<=before.threshold;
        const bool callback=next>before.value.peak&&before.threshold>0&&reaches&&!(before.value.flags&8);
        if(callback && (!mission_event_features::HudReady(before.mission.mission+880,false)||
                        !mission_event_features::CodeReady())) {
            result={3,L"The combo threshold's display resources are unavailable."};return;
        }
        // A nonzero native sound ID uses the already active audio engine.
        // The sound path is separately pinned below before its callback can run.
        if(callback && (before.value.flags&4) && before.sound && !ComboSoundReady(before.sound)) {
            result={3,L"This combo threshold needs a native sound request which is not ready."};return;
        }
    }
    if(!ComboReady(c,fresh)||!SameCombo(before,fresh))return;
    const uintptr_t p=fresh.mission.mission+880;
    if(slot==530) {
#ifdef KH2_DISCOVERY_WORLD_TESTS
        if(testComboReset)testComboReset(p);
#else
        reinterpret_cast<ComboResetFn>(g_base+0x3FA860)(p);
#endif
    } else {
#ifdef KH2_DISCOVERY_WORLD_TESTS
        if(testComboAdd)testComboAdd(p,static_cast<int>(a[0]),allowance);
#else
        reinterpret_cast<ComboAddFn>(g_base+0x3FA790)(p,static_cast<int>(a[0]),allowance);
#endif
    }
    Combo after{};
    if(!ComboReady(c,after)||!mission_features::SameView(fresh.mission,after.mission)||
       after.value.current!=next||after.value.peak!=(slot==530?fresh.value.peak:(next>fresh.value.peak?next:fresh.value.peak))||
       after.value.allowance!=allowance||(slot==530&&(after.value.flags&8))) {
        result={4,L"The combo request was sent once, but its result could not be confirmed. Do not retry automatically."};return;
    }
    result={0,slot==530?L"Current mission combo reset; its record is preserved.":L"Mission combo increased once; normal threshold behavior remains enabled."};
}
struct Turbulence {
    gummi::Context ship{};uintptr_t tuning=0;
    float magnitude=0,duration=0,angle=0;uint32_t flags=0;Vec axis{};
};
bool TurbulenceReady(const TrainerContext& c,Turbulence& t) {
    if(c.base!=g_base||!gummi::BuildContext(t.ship)||!gummi::ActionReady(t.ship)||
       !gummi_extra::TuningReady(t.ship,t.tuning))return false;
    t.flags=Field<unsigned>(t.ship.player,5132);
    // Do not replace a collision reaction, roll, protection feedback or native spin.
    if(t.flags&0x7C80 || Field<float>(t.ship.player,1512)>0 ||
       !isfinite(Field<float>(t.ship.player,1512)))return false;
    t.magnitude=Field<float>(t.tuning,28);t.duration=Field<float>(t.tuning,32);
    t.angle=Field<float>(t.tuning,36);
    t.axis=Field<Vec>(t.ship.player,1128);
    const float axisLength=world_features::Length(t.axis);
    return isfinite(t.magnitude)&&t.magnitude>0&&t.magnitude<=1000&&
        isfinite(t.duration)&&t.duration>0&&t.duration<=600&&
        isfinite(t.angle)&&t.angle>=0&&t.angle<=90&&world_features::VFinite(t.axis)&&
        isfinite(axisLength)&&axisLength>=0.5f&&axisLength<=1.5f&&
        isfinite(Field<float>(t.ship.player,1480))&&isfinite(Field<float>(t.ship.player,1488))&&
        isfinite(Field<float>(t.ship.player,1492))&&
        Writable(reinterpret_cast<void*>(t.ship.player+1112),16)&&
        Writable(reinterpret_cast<void*>(t.ship.player+1144),16)&&
        Writable(reinterpret_cast<void*>(t.ship.player+1488),8)&&
        Writable(reinterpret_cast<void*>(t.ship.player+1504),12)&&
        Writable(reinterpret_cast<void*>(t.ship.player+5132),4);
}
void TurbulenceHandle(const TrainerContext& c,const double* a,TrainerResult& result) {
    result={3,L"Wait for an active Gummi ship without a current roll or collision reaction."};
    if(!Args(a,2)||!IsInteger(a[0],0,3)||!IsInteger(a[1],1,100)) {
        result={2,L"Choose left, right, up or down and strength 1..100."};return;
    }
    Turbulence before{},fresh{};
    if(!TurbulenceReady(c,before)||!Pins(8)||!TurbulenceReady(c,fresh)||
       !gummi::SameLifetime(before.ship,fresh.ship)||before.tuning!=fresh.tuning||
       before.flags!=fresh.flags||before.magnitude!=fresh.magnitude||before.duration!=fresh.duration||
       before.angle!=fresh.angle||!SameVec(before.axis,fresh.axis))return;
    const unsigned dir=static_cast<unsigned>(a[0]);const float scale=static_cast<float>(a[1]/100);
    const float x=dir==0?-1.0f:dir==1?1.0f:0.0f,y=dir==2?1.0f:dir==3?-1.0f:0.0f;
    const uintptr_t p=fresh.ship.player;
    Field<float>(p,1112)=x;Field<float>(p,1116)=y;Field<float>(p,1120)=0;
    Field<float>(p,1124)=0;Field<float>(p,1504)=fresh.magnitude*scale;
    Field<float>(p,1508)=fresh.duration;Field<float>(p,1512)=fresh.duration;
    const float length=world_features::Length(fresh.axis);
    Field<Vec>(p,1144)={fresh.axis.x/length,fresh.axis.y/length,fresh.axis.z/length,0};
    Field<float>(p,1488)=fresh.angle*0.017453292519943295f*scale*((dir==0||dir==3)?-1.0f:1.0f);
    Field<float>(p,1492)=0;
    Field<unsigned>(p,5132)|=0x6400;
    result={0,L"Gummi turbulence applied once; normal flight updates let the impulse fade."};
}
}
bool DiscoveryWorldHandle(const TrainerContext& c,unsigned slot,const double a[8],TrainerResult& result) {
    if(slot>=520&&slot<=529) {discovery_world::CameraHandle(c,slot,a,result);return true;}
    if(slot==530||slot==531) {discovery_world::ComboHandle(c,slot,a,result);return true;}
    if(slot==540) {discovery_world::TurbulenceHandle(c,a,result);return true;}
    if((slot>=532&&slot<=539)||(slot>=541&&slot<=543)) {result={1,L"This value is read-only."};return true;}
    return false;
}
void DiscoveryWorldTick(const TrainerContext&) {
    using namespace discovery_world;
    if(!camera_extra::ThreadReady())return;
    if(orbit.active) {
        const unsigned reason=OrbitInvalidReason();
        if(reason)EndOrbit(reason);
        else if(static_cast<DWORD>(GetTickCount()-orbit.started)>=orbit.duration)EndOrbit(1);
    }
    if(follow.pending) {camera_extra::Lease fresh{};if(!FollowValid(fresh))CancelFollow();}
}
void DiscoveryWorldReset(const TrainerContext&) {
    if(!camera_extra::ThreadReady())return;
    discovery_world::EndOrbit(discovery_world::Allowed()?5:2);discovery_world::CancelFollow();
}
void DiscoveryWorldCapabilities() {
    for(unsigned slot=520;slot<=539;++slot)SupportCapability(slot);
    for(unsigned slot=540;slot<=543;++slot)SupportCapability(slot);
}
void DiscoveryWorldSnapshot(const TrainerContext& c) {
    using namespace discovery_world;
    SnapshotValue(525,orbit.active?1:0);
    const DWORD age=GetTickCount()-orbit.started;
    SnapshotValue(526,orbit.active&&age<orbit.duration?(orbit.duration-age)/1000.0:0);
    SnapshotValue(527,static_cast<uint32_t>(orbit.owner));SnapshotValue(528,static_cast<uint32_t>(orbit.owner>>32));
    SnapshotValue(529,orbit.active?(orbit.owner?2:1):0);
    const uint64_t instance=command_challenge::Identity(c)?command_challenge::bridge:0;
    SnapshotValue(536,static_cast<uint32_t>(instance));SnapshotValue(537,static_cast<uint32_t>(instance>>32));
    SnapshotValue(534,follow.state);SnapshotValue(535,follow.requested);
    SnapshotValue(538,orbitEndedReason);SnapshotValue(539,followSerial);
    SnapshotValue(543,followNonce);
    Combo combo{};const bool ready=ComboReady(c,combo);
    SnapshotValue(532,ready?1:0);if(ready)SnapshotValue(533,combo.value.maximum);
    Turbulence t{};SnapshotValue(541,TurbulenceReady(c,t)?1:0);
    gummi::Context ship{};
    if(c.base==g_base&&gummi::BuildContext(ship)) {
        const float remaining=Field<float>(ship.player,1512);
        if(isfinite(remaining))SnapshotValue(542,remaining>0?remaining:0);
    }
}

