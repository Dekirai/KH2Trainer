// Original medal-counter transitions and one native Drain-release request.
// Include after GummiFeatures and CommandChallengeFeatures. No running hooks.
#pragma once
#include <intrin.h>
namespace gummi_mechanics {
constexpr unsigned First=850,Last=865;
constexpr uintptr_t MedalRva=0x72B2C0,DrainVtable=0x5B60C0,ShipVtable=0x5B5238;
enum Outcome:unsigned { Never,Accepted,Completed,Changed,SceneEnded,TimedOut,Rejected };
enum Kind:unsigned { NoKind,MedalBoost,MedalPenalty,DrainRelease };
#include "GummiMechanicsPins.inl"
struct alignas(16) Medal { int progress=0,level=0,best=0;unsigned flags=0; };
static_assert(sizeof(Medal)==16,"one aligned native medal block");
struct Drain { uintptr_t address=0,ship=0;int phase=0,level=-1,points=0;float timer=0,ratio=0; };
struct Receipt { unsigned serial=0,outcome=0,kind=0,nonce=0,before=0,after=0;uint64_t bridge=0; } receipt;
struct ContextKey { uint64_t value[22]{}; };
struct Cache { bool known=false,drainKnown=false;DWORD at=0;unsigned ready=0;Drain drain{};ContextKey key{}; } cache;
using DrainFn=void(__fastcall*)(uintptr_t);
#ifdef KH2_GUMMI_MECHANICS_TESTS
DWORD testMemoryType=MEM_IMAGE;bool testForeignAllocation=false,testCasAvailable=true;
void(*testBeforeCas)()=nullptr;DrainFn testDrain=nullptr;unsigned testContextReads=0,testCasCalls=0,testDrainCalls=0;
#endif
template<class T>T& Field(uintptr_t p,SIZE_T n=0){return *reinterpret_cast<T*>(p+n);}
bool Range(uintptr_t p,SIZE_T n){return p&&n<=UINTPTR_MAX-p&&Readable(reinterpret_cast<void*>(p),n);}
bool CodeReady(){if(!g_base)return false;for(const auto& p:kPins)
    if(!Range(g_base+p.rva,p.size)||memcmp(reinterpret_cast<void*>(g_base+p.rva),p.bytes,p.size))return false;return true;}
bool CpuReady(){
#ifdef KH2_GUMMI_MECHANICS_TESTS
    if(!testCasAvailable)return false;
#endif
    return IsProcessorFeaturePresent(PF_COMPARE_EXCHANGE128)!=FALSE;
}
bool MedalMemory(){
    if(!g_base||g_base>UINTPTR_MAX-MedalRva-16)return false;const uintptr_t p=g_base+MedalRva;
    MEMORY_BASIC_INFORMATION m{};if((p&15)||!VirtualQuery(reinterpret_cast<void*>(p),&m,sizeof(m)))return false;
#ifdef KH2_GUMMI_MECHANICS_TESTS
    m.Type=testMemoryType;if(testForeignAllocation)m.AllocationBase=reinterpret_cast<void*>(g_base+4096);
#endif
    return m.State==MEM_COMMIT&&m.Type==MEM_IMAGE&&m.AllocationBase==reinterpret_cast<void*>(g_base)&&
        Range(p,16)&&Writable(reinterpret_cast<void*>(p),16);
}
bool Equal(const Medal& a,const Medal& b){return !memcmp(&a,&b,sizeof(a));}
bool ReadMedal(Medal& out){
    if(!Range(g_base+MedalRva,16))return false;Medal a{},b{};
    memcpy(&a,reinterpret_cast<void*>(g_base+MedalRva),16);memcpy(&b,reinterpret_cast<void*>(g_base+MedalRva),16);
    if(!Equal(a,b)||a.level<0||a.level>30||a.progress<0||a.progress>9||a.best<a.level||a.best>30||
       (!a.level&&a.progress)||((a.flags&1)&&(a.level!=30||a.progress!=9)))return false;
    out=a;return true;
}
Medal Boost(Medal m,unsigned units){
    for(unsigned i=0;i<units&&!(m.flags&1);++i){
        if(m.level<=0&&m.progress<=0)m.level=1;
        if(++m.progress>=10){++m.level;m.progress=0;m.flags=(m.flags&~4u)|2u;}
        if(m.level>=30){m.flags|=1;m.level=30;m.progress=9;}
        if(m.best<m.level)m.best=m.level;
    }return m;
}
Medal Penalty(Medal m,unsigned variant){
    const int delta=(m.flags&1)?int(5*(variant?variant:1)):1;
    m.level=m.level>delta?m.level-delta:0;m.progress=0;m.flags=(m.flags&~3u)|4u;return m;
}
bool Commit(const Medal& before,const Medal& desired){
    if(!CpuReady()||!MedalMemory())return false;
    alignas(16) LONG64 expected[2]{},next[2]{};memcpy(expected,&before,16);memcpy(next,&desired,16);
#ifdef KH2_GUMMI_MECHANICS_TESTS
    ++testCasCalls;if(testBeforeCas)testBeforeCas();
#endif
    return _InterlockedCompareExchange128(reinterpret_cast<volatile LONG64*>(g_base+MedalRva),next[1],next[0],expected)!=0;
}
bool ReadDrain(const gummi::Context& c,Drain& out){
    out={};const uintptr_t d=c.player+4944,s=c.player+1160;
    if(!Range(d,32)||!Range(s,208)||Field<uintptr_t>(d)!=g_base+DrainVtable||Field<uintptr_t>(d,8)!=s||
       Field<uintptr_t>(s)!=g_base+ShipVtable||Field<uintptr_t>(s,200)!=c.state)return false;
    Drain v{d,s,Field<int>(d,16),Field<int>(d,24),Field<int>(d,20),Field<float>(d,28),0};
    if(v.phase<1||v.phase>6||v.level< -1||v.level>2||v.points<0||v.points>140||!isfinite(v.timer)||v.timer<0||v.timer>1000000)return false;
    const int prefix=v.level<0?0:v.level==0?10:40;
    v.ratio=v.level>=2?1.0f:float(prefix+v.points)/140.0f;
    // Native updates can briefly overshoot a level threshold. Such samples are
    // not advertised as a settled charge percentage or writable request state.
    if(!isfinite(v.ratio)||v.ratio<0||v.ratio>1)return false;
    out=v;return true;
}
bool Context(const TrainerContext& host,gummi::Context& c){
#ifdef KH2_GUMMI_MECHANICS_TESTS
    ++testContextReads;
#endif
    return host.base==g_base&&command_challenge::Identity(host)&&gummi::BuildContext(c)&&gummi::ActionReady(c);
}
bool SameDrain(const Drain& a,const Drain& b){return a.address==b.address&&a.ship==b.ship&&a.phase==b.phase&&a.level==b.level&&a.points==b.points&&a.timer==b.timer;}
bool CheapKey(const TrainerContext& host,ContextKey& key){
    key={};if(host.base!=g_base||!g_base)return false;
    const uintptr_t player=At<uintptr_t>(gummi::PlayerRva);
    key.value[0]=g_base;key.value[1]=player;key.value[2]=At<uintptr_t>(gummi::HeapRva);
    key.value[3]=At<uintptr_t>(gummi::SchedulerRva);key.value[4]=At<uintptr_t>(gummi::ModuleHeapRva);
    key.value[5]=At<uintptr_t>(gummi::ModuleRva+8);key.value[6]=At<unsigned>(gummi::ModuleRva+36);
    key.value[7]=At<unsigned>(gummi::MissionPhaseRva);key.value[8]=At<unsigned>(0x9A8788);
    key.value[9]=At<unsigned>(0x716C04);key.value[10]=At<uintptr_t>(gummi::ModuleRva);key.value[11]=host.sceneReady?1:0;
    if(!key.value[2]||!key.value[3]||!Range(player,0x1410))return false;
    key.value[12]=uint64_t(Field<unsigned>(player,1496))|(uint64_t(Field<unsigned>(player,5132)&0x40010)<<32);
    const float hp=Field<float>(player,1400);
    key.value[13]=Field<unsigned>(player,4944+16)|(uint64_t(isfinite(hp)&&hp>0)<<32);
    key.value[14]=Field<unsigned>(player);key.value[15]=Field<uintptr_t>(player,1360);
    key.value[16]=Field<uintptr_t>(player,1392);key.value[17]=Field<uintptr_t>(player,1160);
    key.value[18]=At<uintptr_t>(gummi::DescriptorRva);key.value[19]=Field<uintptr_t>(player,4944);
    key.value[20]=Field<uintptr_t>(player,4952);key.value[21]=At<uintptr_t>(gummi::ModeListRva);
    return true;
}
void Next(unsigned kind,unsigned nonce,unsigned before){if(++receipt.serial==0)++receipt.serial;
    receipt.outcome=Accepted;receipt.kind=kind;receipt.nonce=nonce;receipt.before=before;receipt.after=before;receipt.bridge=command_challenge::bridge;cache.known=false;}
bool Replay(unsigned kind,unsigned nonce,TrainerResult& r){
    if(!nonce||receipt.nonce!=nonce||receipt.bridge!=command_challenge::bridge)return false;
    const bool okay=receipt.kind==kind&&receipt.outcome==Completed;
    r={okay?0:3,okay?L"This exact Gummi request was already confirmed; it was not applied again.":L"This Gummi request nonce was already used; no action was repeated."};return true;
}
bool HandleRequest(const TrainerContext& host,unsigned slot,const double args[8],TrainerResult& r){
    if(slot<First||slot>Last)return false;r={1,L"Gummi mechanics observations are read-only."};if(slot>852)return true;
    const unsigned kind=slot-849,index=slot==850?1:0;r={2,L"Use whole medal units1..30 and an unsigned request nonce."};
    if(!args||!IsInteger(args[index],0,4294967295.))return true;
    for(unsigned i=index+1;i<8;++i)if(args[i]!=0)return true;
    if(slot==850&&!IsInteger(args[0],1,30))return true;const unsigned nonce=unsigned(args[index]);
    gummi::Context c{},fresh{};r={3,L"Use an active unpaused Gummi mission with a living ship and a matching native state."};
    if(!Context(host,c)||!CodeReady())return true;if(Replay(kind,nonce,r))return true;
    if(slot<852){Medal before{},now{};
        if(!CpuReady()||!MedalMemory()||!ReadMedal(before)||c.variant>3||
           (kind==MedalBoost?(before.flags&1)!=0:before.level<=0))return true;
        const Medal desired=kind==MedalBoost?Boost(before,unsigned(args[0])):Penalty(before,c.variant);
        if(Equal(before,desired)||!Context(host,fresh)||!gummi::SameLifetime(c,fresh)||fresh.variant!=c.variant||
           !ReadMedal(now)||!Equal(before,now))return true;
        Next(kind,nonce,unsigned(before.level));
        if(!Commit(before,desired)){receipt.outcome=Changed;r={3,L"The medal state changed before the atomic update; nothing was overwritten."};return true;}
        Medal after{};
        if(!ReadMedal(after)||!Equal(after,desired)){receipt.outcome=Changed;r={3,L"The atomic medal update was followed by another change; no success receipt was issued."};return true;}
        receipt.outcome=Completed;receipt.after=unsigned(after.level);
        r={0,kind==MedalBoost?L"Medal progress changed with the original counter rules. Pickup points and pickup audio were not generated.":L"The normal mission-variant medal penalty was applied without HP damage. The best medal level was preserved."};return true;
    }
    Drain before{},now{};
    if(!ReadDrain(c,before)||before.phase!=4||before.level<0||!Writable(reinterpret_cast<void*>(before.address+16),4)||
       !Context(host,fresh)||!gummi::SameLifetime(c,fresh)||!ReadDrain(fresh,now)||!SameDrain(before,now))return true;
    Next(kind,nonce,4);DrainFn fn=reinterpret_cast<DrainFn>(g_base+0x2317B0);
#ifdef KH2_GUMMI_MECHANICS_TESTS
    ++testDrainCalls;if(testDrain)fn=testDrain;
#endif
    fn(now.address);
    gummi::Context afterContext{};Drain after{};
    if(!Context(host,afterContext)||!gummi::SameLifetime(c,afterContext)){receipt.outcome=SceneEnded;return true;}
    if(!ReadDrain(afterContext,after)||after.address!=before.address||after.ship!=before.ship||after.phase!=5||
       after.level!=before.level||after.points!=before.points||after.timer!=before.timer){receipt.outcome=Changed;return true;}
    receipt.outcome=Completed;receipt.after=5;r={0,L"Drain changed from absorption to the native release phase. The normal ship update handles its effects; this does not guarantee a hit."};return true;
}
bool Handle(const TrainerContext& host,unsigned slot,const double args[8],TrainerResult& r){
    const unsigned previous=receipt.serial;
    __try{return HandleRequest(host,slot,args,r);}
    __finally{
        // A native/access fault can occur after admission. Preserve the original
        // exception and any native mutation, but never leave an eternal pending
        // receipt that blocks subsequent requests or permits a same-nonce retry.
        if(receipt.serial!=previous&&receipt.outcome==Accepted)receipt.outcome=Changed;
    }
}
void Snapshot(const TrainerContext& host){
    const bool identity=host.base==g_base&&gummi::HostAndThreadReady()&&command_challenge::Identity(host);
    const uint64_t bridge=identity?command_challenge::bridge:0;
    if(bridge&&receipt.bridge&&receipt.bridge!=bridge){receipt={};cache={};}
    if(!identity)cache={};
    ContextKey key{};const bool keyValid=identity&&CheapKey(host,key);
    const DWORD now=GetTickCount();
    if(!cache.known||memcmp(&key,&cache.key,sizeof(key))||DWORD(now-cache.at)>=500){cache={};cache.known=true;cache.at=now;cache.key=key;
        gummi::Context c{};if(keyValid&&gummi::BuildContext(c)){
#ifdef KH2_GUMMI_MECHANICS_TESTS
            ++testContextReads;
#endif
            if(gummi::ActionReady(c)&&CodeReady()){
                cache.drainKnown=ReadDrain(c,cache.drain);
                Medal m{};if(CpuReady()&&MedalMemory()&&ReadMedal(m)&&c.variant<=3){if(!(m.flags&1))cache.ready|=1;if(m.level>0)cache.ready|=2;}
                if(cache.drainKnown&&cache.drain.phase==4&&cache.drain.level>=0&&Writable(reinterpret_cast<void*>(cache.drain.address+16),4))cache.ready|=4;
            }
        }}
    SnapshotValue(853,identity?cache.ready:0);
    if(identity&&cache.drainKnown){SnapshotValue(854,cache.drain.phase);SnapshotValue(855,cache.drain.level);SnapshotValue(856,cache.drain.points);SnapshotValue(857,cache.drain.ratio);}
    SnapshotValue(858,receipt.serial);SnapshotValue(859,receipt.outcome);SnapshotValue(860,receipt.kind);SnapshotValue(861,receipt.nonce);
    SnapshotValue(862,receipt.before);SnapshotValue(863,receipt.after);SnapshotValue(864,uint32_t(bridge));SnapshotValue(865,uint32_t(bridge>>32));
}
}
bool GummiMechanicsHandle(const TrainerContext& c,unsigned s,const double a[8],TrainerResult& r){return gummi_mechanics::Handle(c,s,a,r);}
void GummiMechanicsTick(const TrainerContext&){/* No live lease, cached-pointer dereference or idle scan. */}
void GummiMechanicsReset(const TrainerContext&){gummi_mechanics::cache={};/* Accepted one-shots are not rolled back. */}
void GummiMechanicsSnapshot(const TrainerContext& c){gummi_mechanics::Snapshot(c);}
void GummiMechanicsCapabilities(){for(unsigned i=850;i<=865;++i)SupportCapability(i);}
