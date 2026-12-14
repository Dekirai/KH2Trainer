// Scoped screen-compositor draw. Native singleton controls are borrowed only
// inside their own75000 task and restored before that callback returns.
#pragma once
namespace screen_spin {
using combat::Field;
#include "ScreenSpinPins.inl"
constexpr uintptr_t Quad=0xABC690,Controls=0xABC660,NativeOwner=0x2AE7C88;
constexpr unsigned StartSlot=650,StopSlot=651,LastSlot=661;
using TaskFn=void(__fastcall*)(void*);
enum EndReason : unsigned { None,Deadline,ContextChanged,NativeTakeover,Stopped,Reset };
struct Context {
    uintptr_t base=0,player=0,status=0,manager=0,heap=0;
    int generation=0,width=0,height=0;BYTE room[10]{};
};
struct Lease { bool active=false;uint64_t owner=0;DWORD started=0,duration=0;double speed=0;Context context{}; } lease;
uintptr_t hookManager=0,hookBase=0;
unsigned cleanupAttempts=0;DWORD cleanupAt=0;
unsigned ended=None;uint32_t draws=0;
#ifdef KH2_SCREEN_SPIN_TESTS
gameplay_state::State (*testScene)(const TrainerContext&)=nullptr;
TaskFn testDraw=nullptr;unsigned testScans=0;
bool testIdentity=true;
#endif
void __fastcall DrawFrame(void* task);
bool Thread(){return g_base&&g_gameThread&&g_gameThread==GetCurrentThreadId();}
bool Range(uintptr_t p,SIZE_T n){return p&&n<=UINTPTR_MAX-p&&Readable(reinterpret_cast<void*>(p),n);}
bool Host(){return Thread()&&combat::HostFresh();}
bool CodeReady(){if(!g_base)return false;for(const auto& p:kPins)if(!Range(g_base+p.rva,p.size)||
    memcmp(reinterpret_cast<void*>(g_base+p.rva),p.bytes,p.size))return false;return true;}
bool Identity(const TrainerContext& c){
#ifdef KH2_SCREEN_SPIN_TESTS
    if(!testIdentity)return false;
#endif
    return command_challenge::Identity(c);
}
bool Capture(const TrainerContext& c,Context& out){
    out={};if(!Host()||c.base!=g_base||!c.sceneReady||!c.player||!c.status)return false;
#ifdef KH2_SCREEN_SPIN_TESTS
    const auto state=testScene?testScene(c):gameplay_state::Inspect(c);
#else
    const auto state=gameplay_state::Inspect(c);
#endif
    if(!state.known||!state.controllable||!player_role::AllocatedStatus(c.status)||!Range(c.player,3588)||
        At<uintptr_t>(0x2A105D0)!=c.player||Field<uintptr_t>(c.player,1472)!=c.status||
        DecodePacked(Field<uint32_t>(c.status,616))!=c.player)return false;
    const uintptr_t manager=At<uintptr_t>(0x716868),heap=At<uintptr_t>(0x9BA920);
    const int width=At<int>(0x716608),height=At<int>(0x71660C);
    if(!Range(manager,72)||!Range(heap,8)||width<32||width>8192||height<32||height>8192)return false;
    out={g_base,c.player,c.status,manager,heap,Field<int>(c.status,612),width,height,{}};
    memcpy(out.room,reinterpret_cast<void*>(g_base+0x717008),10);return true;
}
bool Same(const Context& a,const Context& b){return a.base==b.base&&a.player==b.player&&a.status==b.status&&
    a.generation==b.generation&&a.manager==b.manager&&a.heap==b.heap&&a.width==b.width&&a.height==b.height&&!memcmp(a.room,b.room,10);}
bool QuadReady(){
    if(!Range(g_base+Quad,284)||At<uintptr_t>(Quad)!=g_base+QuadVtable||
        !Writable(reinterpret_cast<void*>(g_base+Controls),14)||!Writable(reinterpret_cast<void*>(g_base+Quad+8),8)||
        !Writable(reinterpret_cast<void*>(g_base+Quad+23),1)||!Writable(reinterpret_cast<void*>(g_base+Quad+272),4)||
        !Writable(reinterpret_cast<void*>(g_base+0x718460),1))return false;
    // Fixed Ft4 packet tags from16D2B0. Texture/CLAMP values are packed GPU
    // state, not heap pointers; their native setters remain in the draw path.
    const unsigned offsets[]={72,88,104,120,136,152,168,184};
    const uint64_t tags[]={76,78,6,20,71,66,8,0x5353535310ULL};
    for(unsigned i=0;i<_countof(offsets);++i)if(At<uint64_t>(Quad+offsets[i])!=tags[i])return false;
    return At<BYTE>(Quad+20)==128&&At<BYTE>(Quad+21)==128&&At<BYTE>(Quad+22)==128&&
        At<uint64_t>(Quad+192)==340&&At<int>(Quad+276)==0&&At<int>(Quad+280)==0&&
        isfinite(At<float>(Quad+272))&&isfinite(At<float>(Controls))&&isfinite(At<float>(Controls+8))&&
        At<BYTE>(Controls+12)<=1&&At<BYTE>(Controls+13)<=1&&At<BYTE>(0x718460)<=1;
}
bool NativeIdle(){return !At<BYTE>(Controls+12)&&!(At<unsigned>(NativeOwner)&1);}
// Fresh complete scheduler traversal. Previous links, ordering and a strict
// count bound detect cycles without retaining/dereferencing a retired task.
struct TaskScan { bool complete=false;uintptr_t candidate=0;unsigned matches=0; };
TaskScan ScanTasks(uintptr_t manager){
    if(!Range(manager,72)||Field<uintptr_t>(manager,32))return {};
#ifdef KH2_SCREEN_SPIN_TESTS
    ++testScans;
#endif
    uintptr_t node=Field<uintptr_t>(manager,16),previous=0,candidate=0;unsigned count=0,matches=0;int priority=INT_MIN;
    while(node){if(++count>2048||!Range(node,152)||Field<uintptr_t>(node,88)!=manager||Field<uintptr_t>(node,128)!=previous||
        Field<int>(node,100)<priority)return {};
        priority=Field<int>(node,100);
        if(priority==75000){candidate=node;++matches;}
        previous=node;node=Field<uintptr_t>(node,120);}
    return {previous==Field<uintptr_t>(manager,24),candidate,matches};
}
bool TaskShape(uintptr_t task){return task&&!Field<unsigned>(task,96)&&!Field<uintptr_t>(task,112)&&Field<BYTE>(task,24)==1;}
uintptr_t FindTask(uintptr_t manager){
    const auto scan=ScanTasks(manager);if(!scan.complete||scan.matches!=1||!TaskShape(scan.candidate))return 0;
    const auto fn=Field<uintptr_t>(scan.candidate,0);
    return fn==g_base+0x15F030||fn==reinterpret_cast<uintptr_t>(DrawFrame)?scan.candidate:0;
}
void ForgetHook(){hookBase=hookManager=0;cleanupAttempts=0;cleanupAt=0;
}
bool ChangeHook(uintptr_t manager,bool install){
    if(!Thread()||At<uintptr_t>(0x716868)!=manager)return false;
    const uintptr_t task=FindTask(manager),wrapper=reinterpret_cast<uintptr_t>(DrawFrame);
    if(!task||!Writable(reinterpret_cast<void*>(task),8))return false;
    const uintptr_t current=Field<uintptr_t>(task,0);
    if(install&&current==wrapper)return hookBase==g_base&&hookManager==manager;
    if(!install&&current!=wrapper){ForgetHook();return true;}
    const uintptr_t expected=install?g_base+0x15F030:wrapper;
    if(current!=expected)return false;
    const bool changed=InterlockedCompareExchangePointer(reinterpret_cast<void* volatile*>(task),
        reinterpret_cast<void*>(install?wrapper:g_base+0x15F030),reinterpret_cast<void*>(expected))==reinterpret_cast<void*>(expected);
    if(changed){hookBase=install?g_base:0;hookManager=install?manager:0;cleanupAttempts=0;cleanupAt=0;}return changed;
}
void Cleanup(bool explicitRequest=false){
    if(!Thread()||!hookBase)return;
    if(hookBase!=g_base||hookManager!=At<uintptr_t>(0x716868)){ForgetHook();return;}
    // A malformed/ambiguous scheduler cannot justify a write. Retry at most
    // four times, no faster than250ms; a later explicit request may recheck.
    if(explicitRequest){cleanupAttempts=0;cleanupAt=0;}
    if(cleanupAttempts>=4||(cleanupAttempts&&DWORD(GetTickCount()-cleanupAt)<250))return;
    ++cleanupAttempts;cleanupAt=GetTickCount();
    const auto scan=ScanTasks(hookManager);
    if(!scan.complete||scan.matches>1)return;
    if(!scan.matches||Field<uintptr_t>(scan.candidate,0)!=reinterpret_cast<uintptr_t>(DrawFrame)){ForgetHook();return;}
    if(!TaskShape(scan.candidate)||!Writable(reinterpret_cast<void*>(scan.candidate),8))return;
    const auto wrapper=reinterpret_cast<void*>(DrawFrame);
    if(InterlockedCompareExchangePointer(reinterpret_cast<void* volatile*>(scan.candidate),
        reinterpret_cast<void*>(g_base+0x15F030),wrapper)==wrapper)ForgetHook();
}
void End(unsigned reason){if(lease.active)ended=reason;lease={};}
bool CurrentTask(uintptr_t task){return hookBase==g_base&&hookManager==At<uintptr_t>(0x716868)&&Range(task,152)&&
    Field<uintptr_t>(task,88)==hookManager&&Field<uintptr_t>(hookManager,32)==task&&
    Field<uintptr_t>(task,0)==reinterpret_cast<uintptr_t>(DrawFrame)&&Field<unsigned>(task,96)==0&&
    Field<int>(task,100)==75000&&!Field<uintptr_t>(task,112)&&Field<BYTE>(task,24)==1;}
bool ActiveContext(const TrainerContext& c){
    if(!lease.active)return false;
    if(!Host()){End(Reset);return false;}
    if(DWORD(GetTickCount()-lease.started)>=lease.duration){End(Deadline);return false;}
    Context fresh{};if(!Capture(c,fresh)||!Same(fresh,lease.context)||!CodeReady()||!QuadReady()){End(ContextChanged);return false;}
    if(!NativeIdle()){End(NativeTakeover);return false;}return true;
}
struct DrawScope {
    bool borrowed=false;BYTE previous[14]{},expected[14]{};
    uint32_t size=0,desiredSize=0,angle=0,desiredAngle=0;BYTE alpha=0;
    unsigned nativeOwner=0;
};
bool Prepare(uintptr_t task,DrawScope& scope){
    if(!Thread()||!lease.active)return false;
    if(!CurrentTask(task)){End(ContextChanged);return false;}
    if(!ActiveContext(MakeTrainerContext()))return false;
    const double radians=lease.speed*double(DWORD(GetTickCount()-lease.started))/1000.0*(3.14159265358979323846/180.0);
    const float angle=static_cast<float>(remainder(radians,6.28318530717958647692));
    if(!isfinite(angle)){End(ContextChanged);return false;}
    memcpy(scope.previous,reinterpret_cast<void*>(g_base+Controls),14);
    scope.size=At<uint32_t>(Quad+8);scope.alpha=At<BYTE>(Quad+23);scope.angle=At<uint32_t>(Quad+272);
    scope.nativeOwner=At<unsigned>(NativeOwner);
    scope.desiredSize=uint32_t(lease.context.width)|(uint32_t(lease.context.height)<<16);
    memcpy(&scope.desiredAngle,&angle,sizeof(angle));
    // Nonzero rate with elapsed==duration makes15F250 preserve this explicit
    // angle. A zero rate would reset its angle to zero on every native draw.
    const float rate=1,elapsed=1;const unsigned duration=1;
    memcpy(scope.expected,&rate,4);memcpy(scope.expected+4,&duration,4);memcpy(scope.expected+8,&elapsed,4);
    scope.expected[12]=1;scope.expected[13]=0;
    scope.borrowed=true;
    At<uint32_t>(Quad+8)=scope.desiredSize;At<BYTE>(Quad+23)=112;At<uint32_t>(Quad+272)=scope.desiredAngle;
    memcpy(reinterpret_cast<void*>(g_base+Controls),scope.expected,14);
    return true;
}
bool Restore(const DrawScope& scope){
    if(!scope.borrowed)return true;
    // The native renderer changes its packet/UV outputs. Only the input fields
    // borrowed here are restored, and only while every ownership marker agrees.
    if(memcmp(reinterpret_cast<void*>(g_base+Controls),scope.expected,14)||
        At<uint32_t>(Quad+8)!=scope.desiredSize||At<BYTE>(Quad+23)!=112||At<uint32_t>(Quad+272)!=scope.desiredAngle||
        At<unsigned>(NativeOwner)!=scope.nativeOwner||At<uintptr_t>(Quad)!=g_base+QuadVtable){End(NativeTakeover);return false;}
    At<uint32_t>(Quad+8)=scope.size;At<BYTE>(Quad+23)=scope.alpha;At<uint32_t>(Quad+272)=scope.angle;
    memcpy(reinterpret_cast<void*>(g_base+Controls),scope.previous,14);
    // This is the ordinary inactive15F250 branch's frame-copy bookkeeping.
    // It permits a later native capture-mode effect to acquire a fresh frame.
    At<BYTE>(0x718460)=1;return true;
}
void __fastcall DrawFrame(void* task){
    TaskFn original=reinterpret_cast<TaskFn>(g_base+0x15F030);
#ifdef KH2_SCREEN_SPIN_TESTS
    original=testDraw;
#endif
    DrawScope scope{};bool prepared=false,returned=false;
    __try{prepared=Prepare(reinterpret_cast<uintptr_t>(task),scope);}
    __except(EXCEPTION_EXECUTE_HANDLER){End(ContextChanged);}
    // Engine faults propagate after scoped cleanup; they are never swallowed
    // or turned into a successful draw receipt.
    __try{original(task);returned=true;}
    __finally{
        if(scope.borrowed){const bool restored=Restore(scope);if(prepared&&returned&&restored&&lease.active&&draws<UINT32_MAX)++draws;}
    }
}
bool Ready(const TrainerContext& c,Context& context){
    if(lease.active||hookBase||!Capture(c,context)||!CodeReady()||!QuadReady()||!NativeIdle())return false;
    const uintptr_t task=FindTask(context.manager);return task&&Field<uintptr_t>(task,0)==g_base+0x15F030;
}
bool Token(double low,double high,uint64_t& value){if(!IsInteger(low,0,4294967295.0)||!IsInteger(high,0,4294967295.0))return false;
    value=uint32_t(low)|(uint64_t(uint32_t(high))<<32);return true;}
bool Handle(const TrainerContext& c,unsigned slot,const double args[8],TrainerResult& result){
    if(slot<StartSlot||slot>LastSlot)return false;result={1,L"This screen effect observation is read-only."};if(slot>StopSlot)return true;
    result={2,L"Invalid screen spin arguments."};if(!args)return true;uint64_t owner=0,instance=0;
    const unsigned used=slot==StartSlot?6:4;
    for(unsigned i=used;i<8;++i)if(args[i]!=0)return true;
    if(!Token(args[used-4],args[used-3],owner)||!Token(args[used-2],args[used-1],instance))return true;
    if(!Thread()||!Identity(c)){result={3,L"Screen spin needs an identified bridge and the update thread."};return true;}
    if((owner||instance)&&(!owner||instance!=command_challenge::bridge)){result={3,L"This screen request belongs to another bridge instance."};return true;}
    if(slot==StopSlot){if(lease.active&&lease.owner==owner){End(Stopped);Cleanup();}result={0,L"The matching screen spin was stopped if active."};return true;}
    if(!isfinite(args[0])||fabs(args[0])<1||fabs(args[0])>90||!isfinite(args[1])||args[1]<1||args[1]>30)return true;
    if(lease.active){result={3,L"A screen spin is already owned by another active request."};return true;}
    Cleanup(true);Context context{};
    if(!Ready(c,context)||!ChangeHook(context.manager,true)){result={3,L"Wait for normal gameplay with no native screen transition."};return true;}
    lease={true,owner,GetTickCount(),DWORD(args[1]*1000),args[0],context};draws=0;ended=None;
    result={0,L"Screen spin started. Native transitions take priority; rendered frames are reported separately."};return true;
}
void Tick(const TrainerContext& c){
    if(!Thread())return;
    if(lease.active&&ActiveContext(c)){
        const uintptr_t task=FindTask(lease.context.manager);
        if(!task||Field<uintptr_t>(task,0)!=reinterpret_cast<uintptr_t>(DrawFrame)||hookBase!=g_base)End(NativeTakeover);
    }
    if(!lease.active)Cleanup();
}
void Snapshot(const TrainerContext& c){
    Context context{};const bool ready=Ready(c,context);
    const DWORD age=GetTickCount()-lease.started;
    SnapshotValue(652,lease.active?1:0);SnapshotValue(653,lease.active&&age<lease.duration?(lease.duration-age)/1000.0:0);
    SnapshotValue(654,uint32_t(lease.owner));SnapshotValue(655,uint32_t(lease.owner>>32));
    SnapshotValue(656,lease.active?(lease.owner?2:1):0);SnapshotValue(657,ended);SnapshotValue(658,ready?1:0);SnapshotValue(659,draws);
    const uint64_t instance=Identity(c)?command_challenge::bridge:0;
    SnapshotValue(660,uint32_t(instance));SnapshotValue(661,uint32_t(instance>>32));
}
}
bool ScreenSpinHandle(const TrainerContext& c,unsigned slot,const double args[8],TrainerResult& result){return screen_spin::Handle(c,slot,args,result);}
void ScreenSpinTick(const TrainerContext& c){screen_spin::Tick(c);}
void ScreenSpinReset(const TrainerContext&){if(screen_spin::Thread()){screen_spin::End(screen_spin::Reset);screen_spin::Cleanup();}}
void ScreenSpinSnapshot(const TrainerContext& c){screen_spin::Snapshot(c);}
void ScreenSpinCapabilities(){for(unsigned slot=650;slot<=661;++slot)SupportCapability(slot);}
