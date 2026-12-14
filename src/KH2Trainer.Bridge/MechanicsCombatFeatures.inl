// Natural Enemy hit/contact callbacks only. Never changes shared atkp rows.
// Contract/evidence: mechanics-implementation-20261102/combat.
#pragma once
#include <intrin.h>
#include "MechanicsAttackTableSupport.inl"
namespace mechanics_combat {
using script_expansion::Field;
using script_expansion::Range;
using script_expansion::WRange;
constexpr uintptr_t Descriptor=0x7528E8,Vtable=0x5D2D68,MoveSlot=Vtable+200,ContactSlot=Vtable+208;
constexpr unsigned First=780,Last=819;
enum EndReason:unsigned { None,Deadline,ContextChanged,ForeignHook,Stopped,Reset,HostLost,Fault };
enum ContactResult:unsigned { NoContact,Observed,NotNativeAction,QueueBusy,Queued,QueueRefused };
using MoveFn=void(__fastcall*)(uintptr_t,uintptr_t,uintptr_t);
using ContactFn=void(__fastcall*)(uintptr_t,uintptr_t,uintptr_t*,uintptr_t*);
using QueueFn=void(__fastcall*)(uintptr_t,const char*);
#include "MechanicsCombatPins.inl"
struct Lease {
    unsigned mode=0;uint64_t owner=0,targetGeneration=0,playerGeneration=0,bridge=0;
    uintptr_t base=0,actor=0,status=0,object=0;int statusGeneration=0;
    DWORD started=0,duration=0;float horizontal=1,vertical=1,recoil=1;
    script_expansion::Scene scene{};
} lease;
struct Hook {uintptr_t base=0;DWORD protection=0;bool pendingProtection=false;};
Hook moveHook{},contactHook{};
MoveFn originalMove=nullptr;ContactFn originalContact=nullptr;
unsigned endReason=0,moved=0,queued=0,lastContact=0;
thread_local unsigned depth=0;
thread_local uint64_t invocation=0;
uint64_t retiredOwner=0;
DWORD lastCleanup=0,lastReadiness=0;unsigned cleanupAttempts=0;
bool readinessKnown=false,moveReady=false,contactReady=false,diagnosticKnown=false;
int raw12=0,raw14=0;unsigned originalReaction=0,effectiveReaction=0,effectiveClass=0,lastObject=0;
float nativeRecoil=0,nativeVertical=0,nativeHorizontal=0;char contactName[32]{};
#ifdef KH2_MECHANICS_COMBAT_TESTS
DWORD testNow=100000;bool testControlled=true,testGenerations=true,testPin=true;
uint64_t testTargetGeneration=11,testPlayerGeneration=12;
MoveFn testMove=nullptr;ContactFn testContact=nullptr;QueueFn testQueue=nullptr;
DWORD testMemoryType=MEM_IMAGE;bool testForeignAllocation=false;
int testProtectFail=-1,testProtectCalls=0;unsigned testActorVisits=0;
uintptr_t testCaller=0;
#endif
DWORD Now(){
#ifdef KH2_MECHANICS_COMBAT_TESTS
    return testNow;
#else
    return GetTickCount();
#endif
}
bool Thread(){return g_base&&g_gameThread==GetCurrentThreadId();}
bool Fresh(){return Thread()&&!InterlockedCompareExchange(&g_disabled,0,0)&&g_shared&&g_shared->hostHeartbeat&&DWORD(Now()-g_shared->hostHeartbeat)<=5000;}
bool Controlled(const TrainerContext& c){
    if(!Fresh()||c.base!=g_base||!combat::PlayerReady(c)||At<uintptr_t>(0x2A11478))return false;
#ifdef KH2_MECHANICS_COMBAT_TESTS
    return testControlled;
#else
    return gameplay_state::Inspect(c).controllable;
#endif
}
bool Identity(const TrainerContext& c){
#ifdef KH2_MECHANICS_COMBAT_TESTS
    return Thread()&&c.base==g_base&&command_challenge::bridge!=0;
#else
    return command_challenge::Identity(c);
#endif
}
bool GenerationReady(){
#ifdef KH2_MECHANICS_COMBAT_TESTS
    return testGenerations;
#else
    return actor_lifetime::Ready();
#endif
}
unsigned Class(unsigned c){if(c==1||c==12)return 1;if(c==3||c==6||c==8||c==10||c==13||c==16||c==18)return 3;
    if(c==4||c==7||c==9||c==11||c==15||c==17)return 4;return c;}
void __fastcall MoveCallback(uintptr_t,uintptr_t,uintptr_t);
void __fastcall ContactCallback(uintptr_t,uintptr_t,uintptr_t*,uintptr_t*);
bool CodeReady(){
    if(!g_base)return false;
    for(const auto& p:kPins)if(!Range(g_base+p.rva,p.size)||memcmp(reinterpret_cast<void*>(g_base+p.rva),p.bytes,p.size))return false;
    return Range(g_base+Descriptor,8)&&At<uintptr_t>(Descriptor)==g_base+Vtable;
}
bool Owned(const Hook& h,uintptr_t slot,uintptr_t callback){return h.base==g_base&&g_base&&Range(g_base+slot,8)&&At<uintptr_t>(slot)==callback;}
bool SlotMemory(uintptr_t slot,MEMORY_BASIC_INFORMATION& m){
    if(!g_base||slot>UINTPTR_MAX-g_base||g_base+slot>UINTPTR_MAX-8)return false;
    const uintptr_t p=g_base+slot;if(!VirtualQuery(reinterpret_cast<void*>(p),&m,sizeof(m)))return false;
#ifdef KH2_MECHANICS_COMBAT_TESTS
    m.Type=testMemoryType;if(testForeignAllocation)m.AllocationBase=reinterpret_cast<void*>(g_base+4096);
#endif
    const uintptr_t b=reinterpret_cast<uintptr_t>(m.BaseAddress);
    return m.State==MEM_COMMIT&&m.Type==MEM_IMAGE&&m.AllocationBase==reinterpret_cast<void*>(g_base)&&
        !(p&7)&&!(m.Protect&(PAGE_NOACCESS|PAGE_GUARD))&&b<=p&&m.RegionSize<=UINTPTR_MAX-b&&p+8<=b+m.RegionSize;
}
bool Protect(uintptr_t slot,DWORD p,DWORD& old){
#ifdef KH2_MECHANICS_COMBAT_TESTS
    if(testProtectCalls++==testProtectFail)return false;
#endif
    return VirtualProtect(reinterpret_cast<void*>(g_base+slot),8,p,&old)!=FALSE;
}
bool Swap(Hook& h,uintptr_t slot,uintptr_t native,uintptr_t callback,bool install){
    if(!Thread()||(h.base&&h.base!=g_base))return false;MEMORY_BASIC_INFORMATION m{};if(!SlotMemory(slot,m))return false;
    // Only PAGE_READWRITE was borrowed by us. A different current protection
    // belongs to another writer (or is already restored); never roll it back.
    if(h.pendingProtection&&m.Protect!=PAGE_READWRITE)h.pendingProtection=false;
    const uintptr_t current=At<uintptr_t>(slot);
    if(!install&&current!=callback){h.base=0;if(h.pendingProtection){DWORD unused=0;if(!Protect(slot,h.protection,unused))return false;h.pendingProtection=false;}return true;}
    if(install&&current==callback)return h.base==g_base&&!h.pendingProtection;
    if(current!=(install?native:callback))return false;
    DWORD old=m.Protect,unused=0;if(!Protect(slot,PAGE_READWRITE,old))return false;
    if(!h.pendingProtection)h.protection=old;h.pendingProtection=true;
    const bool changed=InterlockedCompareExchangePointer(reinterpret_cast<void* volatile*>(g_base+slot),
        reinterpret_cast<void*>(install?callback:native),reinterpret_cast<void*>(current))==reinterpret_cast<void*>(current);
    if(changed)h.base=install?g_base:0;
    const bool restored=Protect(slot,h.protection,unused);if(restored)h.pendingProtection=false;
    return changed&&restored;
}
void Cleanup(bool force=false){
    if(lease.mode||!Thread()||depth||(!moveHook.base&&!contactHook.base&&!moveHook.pendingProtection&&!contactHook.pendingProtection))return;
    const DWORD interval=cleanupAttempts<4?250:1000;
    if(!force&&DWORD(Now()-lastCleanup)<interval)return;
    lastCleanup=Now();if(cleanupAttempts<UINT_MAX)++cleanupAttempts;
    if(moveHook.base||moveHook.pendingProtection)Swap(moveHook,MoveSlot,g_base+0x419D80,reinterpret_cast<uintptr_t>(MoveCallback),false);
    if(contactHook.base||contactHook.pendingProtection)Swap(contactHook,ContactSlot,g_base+0x419D90,reinterpret_cast<uintptr_t>(ContactCallback),false);
}
bool PinModule(){
#ifdef KH2_MECHANICS_COMBAT_TESTS
    return testPin;
#else
    HMODULE module=nullptr;return GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
        reinterpret_cast<LPCWSTR>(MoveCallback),&module)!=FALSE;
#endif
}
uint64_t ObserveTarget(uintptr_t actor){
#ifdef KH2_MECHANICS_COMBAT_TESTS
    (void)actor;return testGenerations?testTargetGeneration:0;
#else
    return script_expansion::ObserveEnemyGeneration(actor);
#endif
}
uint64_t ObservePlayer(const TrainerContext& c){
#ifdef KH2_MECHANICS_COMBAT_TESTS
    (void)c;return testGenerations?testPlayerGeneration:0;
#else
    return actor_lifetime::ObserveCurrent(c);
#endif
}
bool PinGeneration(uint64_t g){
#ifdef KH2_MECHANICS_COMBAT_TESTS
    return testGenerations&&g!=0;
#else
    return actor_lifetime::Pin(g);
#endif
}
void Unpin(uint64_t g){
#ifndef KH2_MECHANICS_COMBAT_TESTS
    actor_lifetime::Unpin(g);
#else
    (void)g;
#endif
}
bool Generations(const TrainerContext& c){
#ifdef KH2_MECHANICS_COMBAT_TESTS
    (void)c;return testGenerations&&lease.targetGeneration==testTargetGeneration&&lease.playerGeneration==testPlayerGeneration;
#else
    return actor_lifetime::Resolve(lease.targetGeneration)==lease.actor&&actor_lifetime::Resolve(lease.playerGeneration)==c.player&&
        actor_lifetime::ObserveCurrent(c)==lease.playerGeneration;
#endif
}
void End(unsigned why){if(lease.mode){if(lease.owner)retiredOwner=lease.owner;Unpin(lease.targetGeneration);Unpin(lease.playerGeneration);lease={};endReason=why;}
    readinessKnown=false;cleanupAttempts=0;}
// Bounded linear validation. Called on explicit acquisition and matching native
// callbacks, never as an idle per-frame actor/attack-pool scan.
bool Listed(uintptr_t actor){
    uintptr_t n=At<uintptr_t>(0x2A171C8),anchor=n;unsigned power=1,length=0,count=0;bool found=false;
    while(n){if(++count>512||!Range(n,2708))return false;
#ifdef KH2_MECHANICS_COMBAT_TESTS
        ++testActorVisits;
#endif
        found|=n==actor;const unsigned packed=Field<unsigned>(n,2704);n=DecodePacked(packed);if(packed&&!n)return false;
        if(n&&n==anchor)return false;if(++length==power){anchor=n;power*=2;length=0;}}
    return found;
}
bool NativeActor(uintptr_t actor,uintptr_t& status,uintptr_t& object){
    status=object=0;
    if(!Range(actor,3408)||DecodePacked(Field<unsigned>(actor))!=g_base+Descriptor||DecodePacked(Field<unsigned>(actor,4))!=actor||
       (Field<unsigned>(actor,1736)&0x12)!=0x12||(Field<unsigned>(actor,288)&0x10080000)||
       (Field<unsigned>(actor,2488)&4))return false;
    status=Field<uintptr_t>(actor,1472);object=DecodePacked(Field<unsigned>(actor,8));
    return player_role::AllocatedStatus(status)&&Range(object,96)&&Field<BYTE>(object,4)==4&&
        DecodePacked(Field<unsigned>(status,616))==actor&&!Field<unsigned>(status,592)&&!Field<unsigned>(status,620)&&
        Field<int>(status)>0&&Field<int>(status)<=Field<int>(status,4)&&Field<int>(status,4)<=1000000;
}
bool Target(const TrainerContext& c,uintptr_t& actor,uintptr_t& status,uintptr_t& object){
    actor=status=object=0;if(!Controlled(c)||Field<uintptr_t>(c.player,3528)!=g_base+combat::LockRva||
       At<uintptr_t>(combat::LockRva+56)!=c.player||At<int>(combat::LockRva)!=2||At<unsigned>(combat::LockRva+12))return false;
    actor=DecodePacked(At<unsigned>(combat::LockRva+4));
    return actor&&actor!=c.player&&Listed(actor)&&NativeActor(actor,status,object);
}
bool Context(const TrainerContext& c){
    return lease.mode&&Fresh()&&DWORD(Now()-lease.started)<lease.duration&&command_challenge::bridge==lease.bridge&&
        c.base==lease.base&&combat::PlayerReady(c)&&!At<uintptr_t>(0x2A11478)&&
        script_expansion::Same(lease.scene,c)&&Generations(c)&&At<int>(combat::LockRva)==2&&
        !At<unsigned>(combat::LockRva+12)&&DecodePacked(At<unsigned>(combat::LockRva+4))==lease.actor;
}
bool Bound(const TrainerContext& c,uintptr_t actor){
    uintptr_t status=0,object=0;
    return Context(c)&&actor==lease.actor&&Listed(actor)&&NativeActor(actor,status,object)&&status==lease.status&&object==lease.object&&
        Field<int>(status,612)==lease.statusGeneration;
}
bool Hooks(){return (!(lease.mode&1)||Owned(moveHook,MoveSlot,reinterpret_cast<uintptr_t>(MoveCallback)))&&
    (!(lease.mode&2)||Owned(contactHook,ContactSlot,reinterpret_cast<uintptr_t>(ContactCallback)));}
struct Movement {bool admitted=false;unsigned current=0,original=0,kind=0;int first=0,second=0;float before[8]{},expectedA=0,expectedB=0,expectedStrength=0;};
bool Small(float v,float bound=10000){return isfinite(v)&&fabsf(v)<=bound;}
bool Close(float a,float b){return Small(a)&&Small(b)&&fabsf(a-b)<=.0005f*(1+fabsf(b));}
Movement BeforeMove(uintptr_t actor,uintptr_t hit){
    Movement m{};const TrainerContext c=MakeTrainerContext();mechanics_attack_table::Span span{};
    if(!(lease.mode&1)||!Bound(c,actor)||!Hooks()||!CodeReady()||!Range(hit,64)||
       (Field<unsigned>(hit,24)&1)||DecodePacked(Field<unsigned>(hit,20))!=actor||!mechanics_attack_table::ReadSpan(span))return m;
    const uintptr_t param=DecodePacked(Field<unsigned>(hit,32));if(!mechanics_attack_table::RowMember(span,param))return m;
    m.original=Field<BYTE>(hit,39);m.current=Field<BYTE>(hit,38);m.kind=Class(m.current);
    if(Field<BYTE>(param,10)!=m.original)return m;
    if(Class(m.original)!=m.kind||(m.kind!=1&&m.kind!=3&&m.kind!=4&&m.kind!=14))return m;
    m.first=Field<short>(param,12);m.second=Field<short>(param,14);
    const uintptr_t defaults=At<uintptr_t>(0x2AE5760);
    if(!Range(defaults,56)||!Small(Field<float>(lease.status,456)))return m;
    if(m.kind==4){m.expectedA=float(m.first);m.expectedB=float(m.second);
        if(!m.first&&!m.second){m.expectedA=Field<float>(defaults,36);m.expectedB=Field<float>(defaults,40);}
        if(!Small(m.expectedA,1000)||!Small(m.expectedB,1000))return m;
    }else{float scalar=m.first==32767?Field<float>(defaults,m.kind==3?52:48):float(m.first);
        if(m.current==12||m.current==13)scalar*=.5f;
        if(!Small(scalar))return m;m.expectedStrength=(fabsf(scalar)+Field<float>(lease.status,456))*.1f;
        if(!Small(m.expectedStrength)||m.expectedStrength<0)return m;}
    for(unsigned i=0;i<4;++i){m.before[i]=Field<float>(actor,32+4*i);m.before[4+i]=Field<float>(actor,3364+4*i);
        if(!Small(m.before[i])||!Small(m.before[4+i]))return m;}
    m.admitted=true;return m;
}
void AfterMove(uintptr_t actor,uintptr_t hit,const Movement& m){
    if(!m.admitted)return;const TrainerContext c=MakeTrainerContext();
    if(!Bound(c,actor)||!Hooks()||!Range(hit,64)||!(Field<unsigned>(hit,24)&1)||Field<BYTE>(hit,38)!=m.current||Field<BYTE>(hit,39)!=m.original)return;
    float v[4]{},r[4]{};for(unsigned i=0;i<4;++i){v[i]=Field<float>(actor,32+4*i);r[i]=Field<float>(actor,3364+4*i);if(!Small(v[i])||!Small(r[i]))return;}
    diagnosticKnown=true;raw12=m.first;raw14=m.second;originalReaction=m.original;effectiveReaction=m.current;effectiveClass=m.kind;
    nativeRecoil=r[3];nativeVertical=v[1];nativeHorizontal=sqrtf(v[0]*v[0]+v[2]*v[2]);
    if(m.kind==4){
        const unsigned motion=Field<unsigned>(actor,384);
        if(!memcmp(m.before,v,3*sizeof(float))||(motion!=16&&motion!=18)||!Close(v[1],-m.expectedA)||!Close(nativeHorizontal,fabsf(m.expectedB))||
           !WRange(actor+32,12))return;
        float x=v[0]*lease.horizontal,y=v[1]*lease.vertical,z=v[2]*lease.horizontal;
        if(!Small(x,200)||!Small(y,200)||!Small(z,200))return;
        if(x==v[0]&&y==v[1]&&z==v[2])return;
        Field<float>(actor,32)=x;Field<float>(actor,36)=y;Field<float>(actor,40)=z;++moved;
    }else{
        // A refused native recoil must not cause us to rescale a leftover old
        // impulse. Require a fresh changed contribution and the native formula.
        if(!memcmp(m.before+4,r,sizeof(r))||!Close(r[3],m.expectedStrength)||!WRange(actor+3376,4))return;
        const float strength=r[3]*lease.recoil;if(!Small(strength,100)||strength<0||strength==r[3])return;
        Field<float>(actor,3376)=strength;++moved;
    }
}
void __fastcall MoveCallback(uintptr_t descriptor,uintptr_t actor,uintptr_t hit){
    Movement m{};const uint64_t current=++invocation;
    uintptr_t caller=reinterpret_cast<uintptr_t>(_ReturnAddress());
#ifdef KH2_MECHANICS_COMBAT_TESTS
    caller=testCaller;
#endif
    __try{if(caller==g_base+0x411046&&!depth&&Thread()&&descriptor==g_base+Descriptor&&actor==lease.actor&&Owned(moveHook,MoveSlot,reinterpret_cast<uintptr_t>(MoveCallback)))m=BeforeMove(actor,hit);}
    __except(EXCEPTION_EXECUTE_HANDLER){End(Fault);}
    ++depth;
    __try{originalMove(descriptor,actor,hit);}
    __finally{--depth;if(AbnormalTermination())End(Fault);}
    __try{if(!depth&&current==invocation)AfterMove(actor,hit,m);}
    __except(EXCEPTION_EXECUTE_HANDLER){End(Fault);}
}
struct ContactObservation {bool admitted=false;uintptr_t attack=0,param=0,entry=0,child=0;char name[32]{};};
bool ActionName(const mechanics_attack_table::Span& span,uintptr_t row,char (&name)[32]){
    if(!mechanics_attack_table::RowMember(span,row))return false;const int delta=Field<int>(row,24);if(!delta)return false;
    const int64_t offset=int64_t(row-span.table)+delta;
    if(offset<int64_t(8+span.rows*48)||uint64_t(offset)>=span.bytes)return false;
    for(unsigned i=0;i<32;++i){if(uint64_t(offset)+i>=span.bytes)return false;const BYTE ch=Field<BYTE>(span.table,SIZE_T(offset)+i);
        if(!ch){name[i]=0;return i!=0;}if(ch<32||ch>126)return false;name[i]=char(ch);}return false;
}
ContactObservation BeforeContact(uintptr_t actor,uintptr_t* first,uintptr_t* second){
    ContactObservation o{};const TrainerContext c=MakeTrainerContext();mechanics_attack_table::Span span{};
    if(!(lease.mode&2)||!Bound(c,actor)||!Hooks()||!CodeReady()||!Range(reinterpret_cast<uintptr_t>(first),8)||
       !Range(reinterpret_cast<uintptr_t>(second),8)||!Range(*first,200)||!Range(*second,200)||!mechanics_attack_table::ReadSpan(span))return o;
    o.attack=*first;o.param=Field<uintptr_t>(o.attack,48);
    if((Field<unsigned>(o.attack,8)&0x140)||DecodePacked(Field<unsigned>(o.attack,16))!=actor||
       !mechanics_attack_table::RowMember(span,o.param)||Field<BYTE>(o.param,19)==2||!ActionName(span,o.param,o.name))return o;
    o.entry=Field<uintptr_t>(actor+912,280);o.child=Field<uintptr_t>(actor+912,288);o.admitted=true;return o;
}
bool CurrentNamedAction(uintptr_t actor,const char* name,uintptr_t& entry,int& write){
    const uintptr_t ctl=actor+912,table=Field<uintptr_t>(ctl,272),vm=Field<uintptr_t>(actor,1456),wrapper=Field<uintptr_t>(ctl,264);
    entry=Field<uintptr_t>(ctl,280);write=Field<int>(ctl);
    if(write<0||write>15||Field<int>(ctl,4)!=write||(Field<unsigned>(ctl,300)&1)||!Range(table,4096)||
       entry<table||entry-table>=4096||(entry-table)%32||!Field<uintptr_t>(ctl,288)||
       !Range(vm,64)||(Field<unsigned>(vm,56)&2)||!Range(wrapper,8)||DecodePacked(Field<unsigned>(wrapper,4))!=actor||!WRange(ctl,264))return false;
    uintptr_t match=0;
    for(unsigned i=0;i<128;++i){const unsigned packed=Field<unsigned>(table,32*i);char text[64]{};
        if(packed&&!script_expansion::CopyName(DecodePacked(packed),text))return false;
        if(packed&&!strcmp(text,name)){if(match)return false;match=table+32*i;}}
    return match&&match==entry;
}
void AfterContact(uintptr_t actor,const ContactObservation& o){
    if(!o.admitted)return;const TrainerContext c=MakeTrainerContext();
    if(!Bound(c,actor)||!Hooks())return;
    // Event19 can retire either contact object. Never dereference its pointers
    // after the original callback; replay only the new, currently live action.
    memcpy(contactName,o.name,sizeof(contactName));lastContact=Observed;
    if(Field<uintptr_t>(actor+912,280)==o.entry&&Field<uintptr_t>(actor+912,288)==o.child){lastContact=NotNativeAction;return;}
    uintptr_t entry=0;int write=0;
    if(!CurrentNamedAction(actor,o.name,entry,write)){lastContact=QueueBusy;return;}
    QueueFn fn=reinterpret_cast<QueueFn>(g_base+0x3CAB00);
#ifdef KH2_MECHANICS_COMBAT_TESTS
    fn=testQueue;
#endif
    if(!fn){lastContact=QueueRefused;return;}fn(actor+912,o.name);
    if(!Bound(c,actor)){End(ContextChanged);return;}
    const uintptr_t ctl=actor+912;
    if(Field<int>(ctl)==(write+1)%16&&Field<int>(ctl,4)==write&&Field<uintptr_t>(ctl,8+16*write)==entry){++queued;lastContact=Queued;}
    else lastContact=QueueRefused;
    // An acknowledged ring entry belongs to the native action system. Stop or
    // expiry never removes it or undoes an already generated hit movement.
}
void __fastcall ContactCallback(uintptr_t descriptor,uintptr_t actor,uintptr_t* first,uintptr_t* second){
    ContactObservation o{};const uint64_t current=++invocation;
    uintptr_t caller=reinterpret_cast<uintptr_t>(_ReturnAddress());
#ifdef KH2_MECHANICS_COMBAT_TESTS
    caller=testCaller;
#endif
    __try{if(caller==g_base+0x3D2219&&!depth&&Thread()&&descriptor==g_base+Descriptor&&actor==lease.actor&&Owned(contactHook,ContactSlot,reinterpret_cast<uintptr_t>(ContactCallback)))o=BeforeContact(actor,first,second);}
    __except(EXCEPTION_EXECUTE_HANDLER){End(Fault);}
    ++depth;__try{originalContact(descriptor,actor,first,second);}
    __finally{--depth;if(AbnormalTermination())End(Fault);}
    __try{if(!depth&&current==invocation)AfterContact(actor,o);}
    __except(EXCEPTION_EXECUTE_HANDLER){End(Fault);}
}
bool Start(const TrainerContext& c,unsigned mode,float horizontal,float vertical,float recoil,unsigned seconds,uint64_t owner){
    if(lease.mode||depth||(owner&&retiredOwner==owner)||seconds<1||seconds>30||mode<1||mode>3)return false;
    Cleanup(true);if(moveHook.base||contactHook.base||moveHook.pendingProtection||contactHook.pendingProtection)return false;
    uintptr_t actor=0,status=0,object=0;mechanics_attack_table::Span span{};
    if(!Target(c,actor,status,object)||!mechanics_attack_table::ReadSpan(span)||!CodeReady()||!PinModule())return false;
    const uint64_t tg=ObserveTarget(actor),pg=ObservePlayer(c);if(!tg||!pg||!PinGeneration(tg))return false;
    if(!PinGeneration(pg)){Unpin(tg);return false;}
    originalMove=reinterpret_cast<MoveFn>(g_base+0x419D80);originalContact=reinterpret_cast<ContactFn>(g_base+0x419D90);
#ifdef KH2_MECHANICS_COMBAT_TESTS
    originalMove=testMove;originalContact=testContact;
#endif
    if(!originalMove||!originalContact||
       ((mode&1)&&!Swap(moveHook,MoveSlot,g_base+0x419D80,reinterpret_cast<uintptr_t>(MoveCallback),true))||
       ((mode&2)&&!Swap(contactHook,ContactSlot,g_base+0x419D90,reinterpret_cast<uintptr_t>(ContactCallback),true))){
        Unpin(tg);Unpin(pg);Cleanup(true);return false;}
    lease={mode,owner,tg,pg,command_challenge::bridge,g_base,actor,status,object,Field<int>(status,612),Now(),seconds*1000,horizontal,vertical,recoil,script_expansion::Capture(c)};
    endReason=0;moved=queued=0;diagnosticKnown=false;lastContact=0;memset(contactName,0,sizeof(contactName));lastObject=Field<unsigned>(object);
    readinessKnown=false;cleanupAttempts=0;return true;
}
void Tick(const TrainerContext& c){
    if(!Thread())return;
    if(lease.mode){if(!Fresh())End(HostLost);else if(DWORD(Now()-lease.started)>=lease.duration)End(Deadline);
        else if(!Context(c))End(ContextChanged);else if(!Hooks())End(ForeignHook);else if(!CodeReady())End(Fault);}
    if(!lease.mode)Cleanup();
}
bool Token(double lo,double hi,uint64_t& value){if(!IsInteger(lo,0,4294967295.)||!IsInteger(hi,0,4294967295.))return false;
    value=uint32_t(lo)|(uint64_t(uint32_t(hi))<<32);return true;}
bool Handle(const TrainerContext& c,unsigned slot,const double args[8],TrainerResult& r){
    if(slot<First||slot>Last)return false;r={1,L"This combat mechanics observation is read-only."};if(slot>783)return true;
    r={2,L"Invalid combat mechanics arguments."};if(!args)return true;
    const unsigned prefix=slot==783?0:slot==781?1:4;uint64_t owner=0,instance=0;
    if(!Token(args[prefix],args[prefix+1],owner)||!Token(args[prefix+2],args[prefix+3],instance))return true;
    for(unsigned i=prefix+4;i<8;++i)if(args[i]!=0)return true;
    if(!Thread()||!Identity(c)||((owner||instance)&&(!owner||instance!=command_challenge::bridge))){
        r={3,L"Combat mechanics require this bridge instance and the native update thread."};return true;}
    if(slot==783){if(lease.mode&&lease.owner==owner)End(Stopped);Cleanup(true);r={0,L"The matching combat modifier was stopped. Native actions already accepted keep their normal lifetime."};return true;}
    float h=1,v=1,k=1;double duration=args[0];unsigned mode=2;
    if(slot!=781){for(unsigned i=0;i<3;++i)if(!combat::FiniteRange(args[i],0,3))return true;h=float(args[0]);v=float(args[1]);k=float(args[2]);duration=args[3];mode=slot==780?1:3;}
    if(!IsInteger(duration,1,30))return true;
    const bool ok=Start(c,mode,h,v,k,unsigned(duration),owner);
    r={ok?0:3,ok?L"Combat modifier armed for natural hits or contacts on this locked ordinary enemy.":
        L"Lock an eligible living ordinary enemy during gameplay. Another modifier or foreign callback cannot be replaced."};return true;
}
void Snapshot(const TrainerContext& c){
    if(!readinessKnown||DWORD(Now()-lastReadiness)>=500){lastReadiness=Now();readinessKnown=true;moveReady=contactReady=false;
        if(lease.mode){moveReady=(lease.mode&1)&&Context(c)&&Hooks();contactReady=(lease.mode&2)&&Context(c)&&Hooks();}
        else{uintptr_t a=0,s=0,o=0;mechanics_attack_table::Span span{};
            const bool ready=GenerationReady()&&Target(c,a,s,o)&&CodeReady()&&mechanics_attack_table::ReadSpan(span)&&!moveHook.pendingProtection&&!contactHook.pendingProtection;
            moveReady=ready&&At<uintptr_t>(MoveSlot)==g_base+0x419D80;contactReady=ready&&At<uintptr_t>(ContactSlot)==g_base+0x419D90;}}
    SnapshotValue(784,lease.mode);SnapshotValue(785,moveReady?1:0);SnapshotValue(786,contactReady?1:0);
    SnapshotValue(787,lease.mode?double(lease.duration-(DWORD(Now()-lease.started)<lease.duration?DWORD(Now()-lease.started):lease.duration))/1000:0);
    SnapshotValue(788,uint32_t(lease.owner));SnapshotValue(789,uint32_t(lease.owner>>32));
    const uint64_t bridge=Identity(c)?command_challenge::bridge:0;SnapshotValue(790,uint32_t(bridge));SnapshotValue(791,uint32_t(bridge>>32));
    SnapshotValue(792,endReason);SnapshotValue(793,moved);SnapshotValue(794,queued);
    SnapshotValue(795,lease.horizontal);SnapshotValue(796,lease.vertical);SnapshotValue(797,lease.recoil);
    if(lease.mode)SnapshotValue(815,lastObject);
    if(diagnosticKnown){SnapshotValue(798,raw12);SnapshotValue(799,raw14);SnapshotValue(800,originalReaction);SnapshotValue(801,effectiveReaction);
        SnapshotValue(802,effectiveClass);SnapshotValue(803,nativeRecoil);SnapshotValue(804,nativeVertical);SnapshotValue(805,nativeHorizontal);}
    if(lastContact){SnapshotValue(806,lastContact);for(unsigned i=0;i<8;++i){uint32_t word=0;memcpy(&word,contactName+4*i,4);SnapshotValue(807+i,word);}}
}
} // namespace mechanics_combat
bool MechanicsCombatHandle(const TrainerContext& c,unsigned s,const double a[8],TrainerResult& r){return mechanics_combat::Handle(c,s,a,r);}
void MechanicsCombatTick(const TrainerContext& c){mechanics_combat::Tick(c);}
void MechanicsCombatReset(const TrainerContext&){if(mechanics_combat::Thread()){mechanics_combat::End(mechanics_combat::Reset);mechanics_combat::Cleanup(true);}}
void MechanicsCombatSnapshot(const TrainerContext& c){mechanics_combat::Snapshot(c);}
void MechanicsCombatCapabilities(){for(unsigned s=780;s<=815;++s)SupportCapability(s);}
