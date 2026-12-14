// Pause only the ordinary mission-gauge setter boundary. Registration, direct
// activation, threshold commands and non-mission gauges retain native behavior.
#pragma once
namespace mission_gauge_pause {
#include "MissionGaugePausePins.inl"
constexpr unsigned Mask=0x20000000u;constexpr uintptr_t CellRva=mission_features::kStorage+1696;
enum State:unsigned{Idle,Active,Cleanup};
enum EndReason:unsigned{None,Stopped,Expired,ContextChanged,OwnershipLost,HostLost,Fault,GaugeReconfigured};
template<class T>T& Field(uintptr_t p,SIZE_T n=0){return *reinterpret_cast<T*>(p+n);}
bool Range(uintptr_t p,SIZE_T n){return p&&n<=UINTPTR_MAX-p&&Readable(reinterpret_cast<void*>(p),n);}
bool Thread(){return g_base&&g_gameThread&&GetCurrentThreadId()==g_gameThread;}
bool Identity(const TrainerContext& c){return runtime_rules::Identity(c);}
#ifdef KH2_MISSION_GAUGE_PAUSE_TESTS
DWORD testMemoryType=MEM_IMAGE;bool testForeignAllocation=false;unsigned testViews=0,testPins=0,testCas=0;
void(*testBeforeAcquire)()=nullptr;void(*testAfterAcquire)()=nullptr;void(*testBeforeRelease)()=nullptr;
#endif
bool CodeReady(){
#ifdef KH2_MISSION_GAUGE_PAUSE_TESTS
    ++testPins;
#endif
    if(!g_base)return false;for(const auto& p:kPins)if(!Range(g_base+p.rva,p.size)||memcmp(reinterpret_cast<void*>(g_base+p.rva),p.bytes,p.size))return false;
    if(!Range(g_base+0x5C4288,sizeof(GaugeMethods)))return false;
    for(unsigned i=0;i<_countof(GaugeMethods);++i)if(At<uintptr_t>(0x5C4288+8*i)!=g_base+GaugeMethods[i])return false;
    return true;
}
// 0 means the original allocation no longer exists, 1 readable, 2 writable.
unsigned Cell(uintptr_t base){const uintptr_t p=base+CellRva;MEMORY_BASIC_INFORMATION m{};
    if(!base||p<base||(p&3)||!VirtualQuery(reinterpret_cast<void*>(p),&m,sizeof(m)))return 0;
#ifdef KH2_MISSION_GAUGE_PAUSE_TESTS
    m.Type=testMemoryType;if(testForeignAllocation)m.AllocationBase=reinterpret_cast<void*>(base+4096);
#endif
    if(m.State!=MEM_COMMIT||m.Type!=MEM_IMAGE||m.AllocationBase!=reinterpret_cast<void*>(base))return 0;
    if(!Range(p,4))return 1;return Writable(reinterpret_cast<void*>(p),4)?2:1;
}
struct Gauge {uintptr_t object=0,sequence=0,image=0,hud=0;unsigned flags=0,value=0;int initial=0,maximum=0,threshold=0;};
struct View {mission_features::View mission{};uintptr_t player=0,status=0;Gauge gauges[3]{};unsigned count=0,mask=0;};
bool Stable(const TrainerContext& c,const mission_features::View& v){return runtime_rules::mission_rules::Stable(c,v);}
bool Read(const TrainerContext& c,View& v){
#ifdef KH2_MISSION_GAUGE_PAUSE_TESTS
    ++testViews;
#endif
    v={};if(!Identity(c)||!mission_features::ReadView(c,v.mission)||!Stable(c,v.mission))return false;
    v.player=c.player;v.status=c.status;v.mask=Field<unsigned>(v.mission.mission,1696);
    for(unsigned i=0;i<3;++i){const uintptr_t object=v.mission.mission+592+72*i;bool registered=false;
        for(int j=0;j<v.mission.count;++j)registered|=v.mission.objects[j]==object;
        if(!registered)continue;
        if(!Range(object,72)||!mission_features::Object(v.mission,592+72*i,0x5C4288,int(i)))return false;
        const unsigned flags=Field<unsigned>(object,24);if(!(flags&4)||(flags&0x10))continue;
        const int initial=Field<int>(object,32),maximum=Field<int>(object,36),threshold=Field<int>(object,40);
        const float current=Field<float>(object,56);
        if(maximum<=0||maximum>2147483520||initial<0||initial>maximum||threshold<0||
           !isfinite(current)||current<0||current>float(maximum))return false;
        auto& g=v.gauges[i];g.object=object;g.flags=flags&~8u;g.initial=initial;g.maximum=maximum;g.threshold=threshold;
        g.value=Field<unsigned>(object,56);g.sequence=Field<uintptr_t>(object,8);g.image=Field<uintptr_t>(object,16);g.hud=Field<uintptr_t>(object,64);++v.count;
    }return v.count!=0;
}
bool SameContext(const View& a,const View& b){return a.player==b.player&&a.status==b.status&&mission_features::SameView(a.mission,b.mission);}
bool SameGauges(const View& a,const View& b){if(a.count!=b.count)return false;for(unsigned i=0;i<3;++i){const auto& x=a.gauges[i];const auto& y=b.gauges[i];
    if(x.object!=y.object||x.sequence!=y.sequence||x.image!=y.image||x.hud!=y.hud||x.flags!=y.flags||x.value!=y.value||x.initial!=y.initial||x.maximum!=y.maximum||x.threshold!=y.threshold)return false;}return true;}
struct Lease {State state=Idle;bool owned=false;uintptr_t base=0;uint64_t owner=0,bridge=0,generation=0;DWORD started=0,duration=0;View view{};}lease;
uint64_t nextGeneration=0;EndReason reason=None;
struct Cache {bool known=false,ready=false;DWORD at=0;uint64_t key[28]{};}cache;
void Forget(){lease={};cache={};}
void End(EndReason why){if(lease.state!=Idle){lease.state=Cleanup;if(reason==None)reason=why;cache={};}}
void ReleaseCore(){
    if(lease.state!=Cleanup||!Thread())return;
    if(!lease.owned){Forget();return;}
    const unsigned access=Cell(lease.base);if(!access){Forget();return;}
    const uintptr_t cell=lease.base+CellRva;if(!Range(cell,4))return;
    unsigned current=Field<unsigned>(cell);if(!(current&Mask)){Forget();return;}if(access!=2)return;
#ifdef KH2_MISSION_GAUGE_PAUSE_TESTS
    if(testBeforeRelease)testBeforeRelease();
#endif
    // Always preserve unrelated native/foreign owner bits, even if they change
    // between observation and CAS. Never reacquire a bit that disappeared.
    for(unsigned attempt=0;attempt<8;++attempt){if(!(current&Mask)){Forget();return;}
#ifdef KH2_MISSION_GAUGE_PAUSE_TESTS
        ++testCas;
#endif
        const unsigned observed=unsigned(InterlockedCompareExchange(reinterpret_cast<volatile LONG*>(cell),LONG(current&~Mask),LONG(current)));
        if(observed==current){Forget();return;}current=observed;
    }
}
void Release(){__try{ReleaseCore();}__except(EXCEPTION_EXECUTE_HANDLER){End(Fault);}}
void Poll(const TrainerContext& c){
    if(lease.state==Idle)return;if(!Thread())return;
    if(lease.state==Active){
        if(!Identity(c)||command_challenge::bridge!=lease.bridge){End(HostLost);}
        else if(g_base!=lease.base){End(ContextChanged);}
        else if(!Range(lease.base+CellRva,4)){End(Fault);}
        else if(!(Field<unsigned>(lease.base+CellRva)&Mask)){End(OwnershipLost);}
        else if(lease.duration&&DWORD(GetTickCount()-lease.started)>=lease.duration){End(Expired);}
        else {View current{};if(!Read(c,current)||!SameContext(lease.view,current))End(ContextChanged);
            else if(!SameGauges(lease.view,current))End(GaugeReconfigured);}
    }Release();
}
bool OwnerArgs(const double a[8],unsigned first,uint64_t& owner,uint64_t& bridge){if(!a)return false;
    for(unsigned i=first;i<first+4;++i)if(!IsInteger(a[i],0,4294967295.))return false;
    for(unsigned i=first+4;i<8;++i)if(a[i]!=0)return false;
    owner=uint32_t(a[first])|(uint64_t(uint32_t(a[first+1]))<<32);bridge=uint32_t(a[first+2])|(uint64_t(uint32_t(a[first+3]))<<32);
    return owner?bridge!=0:bridge==0;
}
bool Start(const TrainerContext& c,const double a[8],TrainerResult& r){r={2,L"Choose a duration from 0 to 120 seconds; Twitch ownership requires at least 1 second."};uint64_t owner=0,bridge=0;
    if(!OwnerArgs(a,1,owner,bridge)||!IsInteger(a[0],0,120)||(owner&&a[0]<1))return true;
    r={3,L"Use an active mission with a registered visible gauge and no existing gauge pause."};
    if(!Identity(c)||(owner&&bridge!=command_challenge::bridge))return true;
    Poll(c);if(lease.state!=Idle)return true;
    View before{},fresh{};if(!Read(c,before)||before.mask||!CodeReady()||Cell(g_base)!=2||!Read(c,fresh)||!SameContext(before,fresh)||!SameGauges(before,fresh)||fresh.mask)return true;
    if(++nextGeneration==0)++nextGeneration;reason=None;
    lease.state=Cleanup;lease.base=g_base;lease.owner=owner;lease.bridge=command_challenge::bridge;lease.generation=nextGeneration;
    lease.started=GetTickCount();lease.duration=DWORD(a[0])*1000;lease.view=before;
    __try{
#ifdef KH2_MISSION_GAUGE_PAUSE_TESTS
        if(testBeforeAcquire)testBeforeAcquire();
#endif
        if(!Read(c,fresh)||!SameContext(before,fresh)||!SameGauges(before,fresh)||fresh.mask||Cell(lease.base)!=2){reason=ContextChanged;return true;}
#ifdef KH2_MISSION_GAUGE_PAUSE_TESTS
        ++testCas;
#endif
        if(InterlockedCompareExchange(reinterpret_cast<volatile LONG*>(lease.base+CellRva),LONG(Mask),0)!=0){reason=OwnershipLost;return true;}
        lease.owned=true;
#ifdef KH2_MISSION_GAUGE_PAUSE_TESTS
        if(testAfterAcquire)testAfterAcquire();
#endif
        View after{};if(!Read(c,after)||!SameContext(before,after)||!SameGauges(before,after)||(after.mask&Mask)==0){reason=ContextChanged;return true;}
        lease.state=Active;cache={};r={0,L"Ordinary mission-gauge updates are paused. Direct resets, registration and separate script threshold actions remain possible."};return true;
    }__finally{if(lease.state==Cleanup){if(reason==None)reason=Fault;Release();}}
}
bool Stop(const TrainerContext& c,const double a[8],TrainerResult& r){uint64_t owner=0,bridge=0;r={2,L"Invalid pause ownership."};if(!OwnerArgs(a,0,owner,bridge))return true;
    if(lease.state==Idle||lease.owner!=owner||(owner&&lease.bridge!=bridge)){r={0,L"No pause belonging to this owner remains."};return true;}
    if(!Thread()||c.base!=g_base){r={3,L"Waiting for the native update thread to release this pause."};return true;}
    End(Stopped);Release();r={lease.state==Idle?0:3,lease.state==Idle?L"This mission-gauge pause was released; native pause owners are preserved.":L"Waiting to remove this pause's bit safely."};return true;
}
unsigned Observe(const TrainerContext& c){if(!Identity(c)||lease.state!=Idle)return 0;
    uint64_t key[28]{};key[0]=command_challenge::bridge;key[1]=c.sceneReady;key[2]=c.player;key[3]=c.status;
    key[4]=At<uintptr_t>(mission_features::kMission);key[5]=At<uintptr_t>(mission_features::kDescriptor);key[6]=At<uintptr_t>(0x716868);key[7]=At<unsigned>(0x716884);
    key[8]=At<uintptr_t>(0x9BA920);key[9]=At<uintptr_t>(0x9BA888);key[10]=At<uint64_t>(0x717008);key[11]=At<unsigned short>(0x717010);
    key[12]=At<unsigned>(0x2A10504);key[13]=At<unsigned>(0x2A11400);
    key[14]=At<BYTE>(0x9006B0)||At<uintptr_t>(0xAC0F48)||At<BYTE>(0xABAC58)||At<BYTE>(0xABAC59)||At<BYTE>(0xABADE0)||At<uintptr_t>(0x2A11478)||At<uintptr_t>(0x2AE8050)||At<uintptr_t>(0x2AE9FA8);
    if(key[4]==g_base+mission_features::kStorage){const uintptr_t m=uintptr_t(key[4]);key[15]=Field<uint64_t>(m);key[16]=Field<unsigned>(m,1072);key[17]=Field<unsigned>(m,1696);
        key[18]=Field<unsigned>(m,1048);for(unsigned i=0;i<3;++i)key[19+i]=Field<unsigned>(m,592+72*i+24);}
    if(Range(c.status,632)){key[22]=Field<uint64_t>(c.status);key[23]=Field<unsigned>(c.status,616);}
    if(Range(c.player,2492)){key[24]=Field<uintptr_t>(c.player,1472);key[25]=Field<unsigned>(c.player,2488);key[26]=Field<unsigned>(c.player,288);key[27]=Field<unsigned>(c.player,1736);}
    const DWORD now=GetTickCount();if(!cache.known||memcmp(cache.key,key,sizeof(key))||DWORD(now-cache.at)>=500){cache={};cache.known=true;cache.at=now;memcpy(cache.key,key,sizeof(key));
        View v{};cache.ready=Read(c,v)&&v.mask==0&&Cell(g_base)==2&&CodeReady();}
    return cache.ready?1:0;
}
}
bool MissionGaugePauseHandle(const TrainerContext& c,unsigned slot,const double a[8],TrainerResult& r){
    if(slot<910||slot>922)return false;r={1,L"Mission-gauge pause observations are read-only."};
    if(slot==910)return mission_gauge_pause::Start(c,a,r);if(slot==911)return mission_gauge_pause::Stop(c,a,r);return true;
}
void MissionGaugePauseCapabilities(){for(unsigned i=910;i<=922;++i)SupportCapability(i);}
void MissionGaugePauseTick(const TrainerContext& c){mission_gauge_pause::Poll(c);}
void MissionGaugePauseReset(const TrainerContext&){using namespace mission_gauge_pause;End(Stopped);Release();cache={};}
void MissionGaugePauseSnapshot(const TrainerContext& c){using namespace mission_gauge_pause;
    SnapshotValue(912,lease.state);SnapshotValue(913,Observe(c));const DWORD elapsed=DWORD(GetTickCount()-lease.started);
    SnapshotValue(914,lease.state==Active&&lease.duration&&elapsed<lease.duration?double(lease.duration-elapsed)/1000.:0);
    SnapshotValue(915,uint32_t(lease.owner));SnapshotValue(916,uint32_t(lease.owner>>32));const uint64_t bridge=Identity(c)?command_challenge::bridge:0;
    SnapshotValue(917,uint32_t(bridge));SnapshotValue(918,uint32_t(bridge>>32));SnapshotValue(919,uint32_t(lease.generation));SnapshotValue(920,uint32_t(lease.generation>>32));
    SnapshotValue(921,reason);SnapshotValue(922,lease.state==Idle?0:lease.view.count);
}
