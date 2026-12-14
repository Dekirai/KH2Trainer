// Included inside script_expansion. This is the native one-update extra-motion
// channel, not the persistent desired-motion vector at Actor+16.
constexpr unsigned PushSlot=631,PullSlot=632,ImpulseReadySlot=633,ImpulseSerialSlot=634,ImpulseOutcomeSlot=635,ImpulseCancelSlot=640;
constexpr uintptr_t EnemyDescriptor=0x7528E8,EnemyVtable=0x5D2D68,EnemyPreSlot=EnemyVtable+40,EnemyPre=0x419B20;
struct Vector {float x=0,y=0,z=0,w=0;};
using PrePhysicsFn=intptr_t (__fastcall*)(uintptr_t,uintptr_t);
using ImpulseFn=void (__fastcall*)(uintptr_t,const Vector*,float);
PrePhysicsFn originalPrePhysics=nullptr;
bool impulseHookInstalled=false,impulseHookFault=false;
bool impulseProtectionPending=false;DWORD impulseOriginalProtect=0,lastImpulseCleanup=0;
unsigned updateDepth=0;
uint64_t updateEpoch=0,completedUpdateEpoch=0;
bool updateEpochValid=false;
struct ImpulseRequest {
    unsigned stage=0;Scene scene{};uintptr_t actor=0,status=0,object=0;
    uint64_t targetGeneration=0,playerGeneration=0,issuedEpoch=0;
    DWORD queued=0;float strength=0;bool pull=false;
} impulse{};
Receipt impulseReceipt{};
#ifdef KH2_SCRIPT_EXPANSION_TESTS
PrePhysicsFn testPrePhysics=nullptr;ImpulseFn testImpulse=nullptr;
uintptr_t testPreCaller=0;
uint64_t testTargetGeneration=1,testPlayerGeneration=2;
bool testGenerationAvailable=true,testPinModule=true,testHookProtect=true;
DWORD testHookMemoryType=MEM_IMAGE;
bool testHookForeignAllocation=false;
int testProtectFailure=-1,testProtectCalls=0;
uint64_t testProtectFailureMask=0;
bool testForeignSwap=false;
#endif
__declspec(noinline) intptr_t __fastcall PrePhysicsHook(uintptr_t,uintptr_t);
bool ImpulseVectorZero(uintptr_t actor) {
    return Range(actor+2648,16) && Field<uint64_t>(actor,2648)==0 && Field<uint64_t>(actor,2656)==0;
}
bool ImpulseType(const TrainerContext& c,combat::Target& t,bool requireEmpty) {
    if(!Controlled(c) || !combat::GetTarget(c,t,true) || !Range(t.actor,3408) ||
       DecodePacked(Field<uint32_t>(t.actor))!=g_base+EnemyDescriptor ||
       DecodePacked(Field<uint32_t>(t.actor,4))!=t.actor || At<uintptr_t>(EnemyDescriptor)!=g_base+EnemyVtable ||
       (Field<unsigned>(t.actor,288)&0x10080103u) || (Field<unsigned>(t.actor,292)&0x400040u) ||
       (Field<unsigned>(t.actor,396)&0x40u) || Field<uint32_t>(t.actor,1696) ||
       !(Field<unsigned>(t.actor,2488)&1) || (Field<unsigned>(t.actor,2488)&0x5184u) ||
       (At<unsigned>(0x2A11400)&0x20) || !Range(At<uintptr_t>(0xABD448),248) ||
       !isfinite(At<float>(0x717480)) || At<float>(0x717480)<=0 || At<float>(0x717480)>2 ||
       !WRange(t.actor+2648,16) || (requireEmpty && !ImpulseVectorZero(t.actor)))return false;
    const uintptr_t object=DecodePacked(Field<uint32_t>(t.actor,8));
    if(!Range(object,96) || Field<BYTE>(object,4)!=4)return false;
    const uintptr_t stops=At<uintptr_t>(0xBF2AC8);
    if(stops) {
        if(!Range(stops,112))return false;
        for(unsigned i=0;i<4;++i)if(Field<uintptr_t>(stops,80+8*i))return false;
    }
    // Body separation consumes actor-specific shape buffers; validate their
    // native owner/count before admitting the ordinary physics path.
    const uintptr_t bodies=Field<uintptr_t>(t.actor,2560),resource=Field<uintptr_t>(t.actor,2744);
    if(!Range(bodies,24) || Field<uintptr_t>(bodies,8)!=t.actor || Field<unsigned>(bodies,16)!=1 || !Range(resource,64))return false;
    const int capacity=Field<int>(resource),count=Field<int>(bodies);
    if(capacity<1 || capacity>4096 || count<1 || count>capacity ||
       !Range(resource,64+size_t(capacity)*20) || !Range(bodies,24+size_t(count)*40))return false;
    int bodyCapacity=0;
    for(int i=0;i<capacity;++i)if(Field<BYTE>(resource,64+size_t(i)*20+4)==1)++bodyCapacity;
    if(count>bodyCapacity)return false;
    for(uintptr_t actor:{c.player,t.actor})for(unsigned offset:{1648u,1652u,1656u})
        if(!isfinite(Field<float>(actor,offset)) || fabsf(Field<float>(actor,offset))>1000000)return false;
    const double dx=double(Field<float>(t.actor,1648))-Field<float>(c.player,1648),
                 dz=double(Field<float>(t.actor,1656))-Field<float>(c.player,1656);
    const double length=dx*dx+dz*dz;
    return length>=1 && length<=25000000;
}
uint64_t ObserveEnemyGeneration(uintptr_t actor) {
#ifdef KH2_SCRIPT_EXPANSION_TESTS
    (void)actor;return testGenerationAvailable?testTargetGeneration:0;
#else
    // The existing common constructor observer invalidates every watched Actor
    // address on rebirth. A live-list check remains necessary at every use;
    // the token is metadata ownership, not a lock against a native destructor.
    AcquireSRWLockExclusive(&actor_lifetime::lock);
    uint64_t generation=0;
    __try {
        if(!actor_lifetime::IntegrityLocked())__leave;
        for(auto& watch:actor_lifetime::watches)
            if(watch.generation && watch.alive && watch.actor==actor) {generation=watch.generation;__leave;}
        actor_lifetime::Watch* empty=nullptr;
        for(auto& watch:actor_lifetime::watches)if(!watch.generation) {empty=&watch;break;}
        if(!empty)for(auto& watch:actor_lifetime::watches)if(!watch.pins) {empty=&watch;break;}
        if(!empty || actor_lifetime::nextSerial==UINT64_MAX)__leave;
        *empty={actor,++actor_lifetime::nextSerial,0,true};generation=empty->generation;
    } __finally {ReleaseSRWLockExclusive(&actor_lifetime::lock);}
    return generation;
#endif
}
uint64_t ObserveImpulsePlayer(const TrainerContext& c) {
#ifdef KH2_SCRIPT_EXPANSION_TESTS
    (void)c;return testGenerationAvailable?testPlayerGeneration:0;
#else
    return actor_lifetime::ObserveCurrent(c);
#endif
}
bool PinImpulseGeneration(uint64_t generation) {
#ifdef KH2_SCRIPT_EXPANSION_TESTS
    return testGenerationAvailable && generation!=0;
#else
    return actor_lifetime::Pin(generation);
#endif
}
void UnpinImpulseGeneration(uint64_t generation) {
#ifdef KH2_SCRIPT_EXPANSION_TESTS
    (void)generation;
#else
    actor_lifetime::Unpin(generation);
#endif
}
bool ImpulseGenerationMatches(const TrainerContext& c) {
#ifdef KH2_SCRIPT_EXPANSION_TESTS
    (void)c;return testGenerationAvailable && impulse.targetGeneration==testTargetGeneration && impulse.playerGeneration==testPlayerGeneration;
#else
    return actor_lifetime::Resolve(impulse.targetGeneration)==impulse.actor &&
        actor_lifetime::Resolve(impulse.playerGeneration)==c.player &&
        actor_lifetime::ObserveCurrent(c)==impulse.playerGeneration;
#endif
}
bool UninstallImpulseHook();
void FinishImpulse(Outcome result) {
    UnpinImpulseGeneration(impulse.targetGeneration);UnpinImpulseGeneration(impulse.playerGeneration);
    impulse={};impulseReceipt.outcome=result;
    if(!UninstallImpulseHook())impulseReceipt.outcome=Changed;
}
bool ImpulseSlotMemory(MEMORY_BASIC_INFORMATION& m) {
    const uintptr_t address=g_base+EnemyPreSlot;
    if(!g_base || !VirtualQuery(reinterpret_cast<void*>(address),&m,sizeof(m)))return false;
#ifdef KH2_SCRIPT_EXPANSION_TESTS
    m.Type=testHookMemoryType;if(testHookForeignAllocation)m.AllocationBase=reinterpret_cast<void*>(g_base+4096);
#endif
    const uintptr_t region=reinterpret_cast<uintptr_t>(m.BaseAddress);
    return m.State==MEM_COMMIT && m.Type==MEM_IMAGE && m.AllocationBase==reinterpret_cast<void*>(g_base) &&
        !(address&7) && region<=address && m.RegionSize<=UINTPTR_MAX-region && address+8<=region+m.RegionSize;
}
bool ImpulseProtect(DWORD protection,DWORD& previous) {
#ifdef KH2_SCRIPT_EXPANSION_TESTS
    if(!testHookProtect)return false;
    const int call=testProtectCalls++;
    if(call==testProtectFailure || (call<64 && (testProtectFailureMask&(uint64_t(1)<<call))))return false;
#endif
    const bool okay=VirtualProtect(reinterpret_cast<void*>(g_base+EnemyPreSlot),8,protection,&previous)!=FALSE;
#ifdef KH2_SCRIPT_EXPANSION_TESTS
    if(okay && testForeignSwap && protection==PAGE_READWRITE) {At<uintptr_t>(EnemyPreSlot)=g_base+0x123456;testForeignSwap=false;}
#endif
    return okay;
}
bool UninstallImpulseHook() {
    if(!impulseHookInstalled && !impulseProtectionPending)return true;
    if(!OnThread())return false;
    MEMORY_BASIC_INFORMATION memory{};
    if(!ImpulseSlotMemory(memory) || !Range(g_base+EnemyPreSlot,8)) {impulseHookFault=true;return false;}
    if(!impulseHookInstalled && impulseProtectionPending) {
        DWORD ignored=0;
        if(memory.Protect!=PAGE_READWRITE || ImpulseProtect(impulseOriginalProtect,ignored)) {
            impulseProtectionPending=false;return true;
        }
        return false;
    }
    const uintptr_t ours=reinterpret_cast<uintptr_t>(&PrePhysicsHook);
    if(At<uintptr_t>(EnemyPreSlot)!=ours) {
        impulseHookInstalled=false;impulseHookFault=true;return true; // preserve a foreign replacement
    }
    DWORD previous=memory.Protect,ignored=0;
    if(!ImpulseProtect(PAGE_READWRITE,ignored)) {impulseHookFault=true;return false;}
    if(!impulseProtectionPending)impulseOriginalProtect=previous;
    impulseProtectionPending=true;
    InterlockedCompareExchangePointer(reinterpret_cast<void* volatile*>(g_base+EnemyPreSlot),
        reinterpret_cast<void*>(g_base+EnemyPre),reinterpret_cast<void*>(ours));
    const bool restored=ImpulseProtect(impulseOriginalProtect,ignored);
    if(restored)impulseProtectionPending=false;
    impulseHookInstalled=At<uintptr_t>(EnemyPreSlot)==ours;
    if(impulseHookInstalled || !restored) {impulseHookFault=true;return false;}
    // Module and original target remain resident/immutable for callbacks which
    // were dispatched before the slot was restored. Idle enemies pay no hook.
    return true;
}
bool ImpulseHookReady(bool allowUninstalled) {
    MEMORY_BASIC_INFORMATION memory{};
    if(impulseHookFault || !Code(ImpulsePins,_countof(ImpulsePins)) || !ImpulseSlotMemory(memory) ||
       !Range(g_base+EnemyDescriptor,8) || At<uintptr_t>(EnemyDescriptor)!=g_base+EnemyVtable)return false;
    return At<uintptr_t>(EnemyPreSlot)==(impulseHookInstalled?reinterpret_cast<uintptr_t>(&PrePhysicsHook):
        allowUninstalled?g_base+EnemyPre:0);
}
bool InstallImpulseHook() {
    if(!OnThread() || !ImpulseHookReady(true))return false;
    if(impulseHookInstalled)return true;
#ifdef KH2_SCRIPT_EXPANSION_TESTS
    if(!testPinModule)return false;
    originalPrePhysics=testPrePhysics;
#else
    HMODULE module=nullptr;
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
        reinterpret_cast<LPCWSTR>(&PrePhysicsHook),&module))return false;
    originalPrePhysics=reinterpret_cast<PrePhysicsFn>(g_base+EnemyPre);
#endif
    if(!originalPrePhysics)return false;
    MEMORY_BASIC_INFORMATION memory{};if(!ImpulseSlotMemory(memory))return false;
    DWORD previous=memory.Protect,ignored=0;
    if(!ImpulseProtect(PAGE_READWRITE,ignored))return false;
    impulseOriginalProtect=previous;impulseProtectionPending=true;
    const bool changed=InterlockedCompareExchangePointer(reinterpret_cast<void* volatile*>(g_base+EnemyPreSlot),
        reinterpret_cast<void*>(&PrePhysicsHook),reinterpret_cast<void*>(g_base+EnemyPre))==reinterpret_cast<void*>(g_base+EnemyPre);
    // Publication is ownership even if a later protection/rollback API fails.
    // Keep it pending until a guarded observation proves the slot is no longer
    // ours; otherwise cleanup could restore only the page and forget the hook.
    impulseHookInstalled=changed;
    const bool restored=ImpulseProtect(previous,ignored);
    if(restored)impulseProtectionPending=false;
    if(!changed || !restored) {
        // Only roll back our own slot. A foreign replacement is never changed.
        if(ImpulseProtect(PAGE_READWRITE,ignored)) {
            InterlockedCompareExchangePointer(reinterpret_cast<void* volatile*>(g_base+EnemyPreSlot),
                reinterpret_cast<void*>(g_base+EnemyPre),reinterpret_cast<void*>(&PrePhysicsHook));
            if(ImpulseProtect(previous,ignored))impulseProtectionPending=false;
        }
        __try {
            MEMORY_BASIC_INFORMATION current{};
            if(ImpulseSlotMemory(current) && Range(g_base+EnemyPreSlot,8))
                impulseHookInstalled=At<uintptr_t>(EnemyPreSlot)==reinterpret_cast<uintptr_t>(&PrePhysicsHook);
        } __except(EXCEPTION_EXECUTE_HANDLER) { /* retain possible published ownership */ }
        impulseHookFault=true;return false;
    }
    impulseHookInstalled=true;return true;
}
bool StartImpulse(const TrainerContext& c,bool pull,float strength,uint32_t nonce) {
    combat::Target target{};
    if(impulse.stage || !isfinite(strength) || strength<1 || strength>60 || !ImpulseType(c,target,true) || !ImpulseHookReady(true))return false;
    const uint64_t targetGeneration=ObserveEnemyGeneration(target.actor),playerGeneration=ObserveImpulsePlayer(c);
    if(!targetGeneration || !playerGeneration || !PinImpulseGeneration(targetGeneration))return false;
    if(!PinImpulseGeneration(playerGeneration)) {UnpinImpulseGeneration(targetGeneration);return false;}
    if(!InstallImpulseHook()) {UnpinImpulseGeneration(targetGeneration);UnpinImpulseGeneration(playerGeneration);return false;}
    impulse={1,Capture(c),target.actor,target.status,DecodePacked(Field<uint32_t>(target.actor,8)),targetGeneration,playerGeneration,0,Now(),strength,pull};
    Next(impulseReceipt,nonce);return true;
}
void DispatchImpulse(uintptr_t descriptor,uintptr_t actor,uintptr_t caller) {
    if(!OnThread() || !impulse.stage || impulse.stage!=1 || descriptor!=g_base+EnemyDescriptor || actor!=impulse.actor ||
       caller!=g_base+0x3BFEFE || updateDepth!=1 || !updateEpochValid)return;
    const TrainerContext c=MakeTrainerContext();combat::Target target{};
    if(!Same(impulse.scene,c) || !ImpulseGenerationMatches(c) || !ImpulseHookReady(false) ||
       !ImpulseType(c,target,true) || target.actor!=actor || target.status!=impulse.status ||
       DecodePacked(Field<uint32_t>(actor,8))!=impulse.object || static_cast<DWORD>(Now()-impulse.queued)>1500) {
        FinishImpulse(Changed);return;
    }
    Vector direction{Field<float>(actor,1648)-Field<float>(c.player,1648),0,
        Field<float>(actor,1656)-Field<float>(c.player,1656),0};
    if(impulse.pull) {direction.x=-direction.x;direction.z=-direction.z;}
    auto fn=reinterpret_cast<ImpulseFn>(g_base+0x3B9A70);
#ifdef KH2_SCRIPT_EXPANSION_TESTS
    fn=testImpulse;
#endif
    if(!fn) {FinishImpulse(Rejected);return;}
    fn(actor,&direction,impulse.strength);
    const float x=Field<float>(actor,2648),y=Field<float>(actor,2652),z=Field<float>(actor,2656),w=Field<float>(actor,2660);
    const double length=double(x)*x+double(y)*y+double(z)*z;
    if(!isfinite(length) || length<0.999 || length>1.001 || y!=0 || w!=impulse.strength) {FinishImpulse(Changed);return;}
    impulse.stage=2;impulse.issuedEpoch=updateEpoch;
}
__declspec(noinline) intptr_t __fastcall PrePhysicsHook(uintptr_t descriptor,uintptr_t actor) {
    uintptr_t caller=reinterpret_cast<uintptr_t>(_ReturnAddress());
#ifdef KH2_SCRIPT_EXPANSION_TESTS
    caller=testPreCaller;
#endif
    const intptr_t result=originalPrePhysics(descriptor,actor); // exactly once, native exceptions propagate
    // Other threads forward only and never read the update-thread request.
    if(OnThread()) {
        __try {DispatchImpulse(descriptor,actor,caller);}
        __except(EXCEPTION_EXECUTE_HANDLER) {impulseHookFault=true;FinishImpulse(Changed);}
    }
    return result;
}
void PollImpulse(const TrainerContext& c) {
    if(!OnThread())return;
    if(!impulse.stage) {
        if((impulseHookInstalled || impulseProtectionPending) && static_cast<DWORD>(Now()-lastImpulseCleanup)>=500) {
            lastImpulseCleanup=Now();UninstallImpulseHook();
        }
        return;
    }
    if(!c.sceneReady || !Same(impulse.scene,c) || !ImpulseGenerationMatches(c)) {FinishImpulse(SceneEnded);return;}
    if(impulse.stage==2 && completedUpdateEpoch==impulse.issuedEpoch) {
        combat::Target target{};
        if(!combat::ObserveTarget(c,target,true) || target.actor!=impulse.actor || target.status!=impulse.status) {FinishImpulse(SceneEnded);return;}
        // Exact caller3BFEFE is followed unconditionally by3C73C0 and3B89A0.
        // The own original-Update epoch returned normally. Zero alone is never
        // evidence: require both boundaries, same generation and pinned code.
        FinishImpulse(ImpulseHookReady(false) && ImpulseVectorZero(target.actor)?Completed:Changed);return;
    }
    // Host expiry can cancel a request that has not committed. It must not
    // turn an already completed native update into a false failed receipt.
    if(!HostFresh()) {FinishImpulse(Changed);return;}
    if(!ImpulseHookReady(false)) {FinishImpulse(Changed);return;}
    if(static_cast<DWORD>(Now()-impulse.queued)>1500)FinishImpulse(TimedOut);
}
void CancelImpulse(uint32_t nonce) {
    if(OnThread() && impulse.stage && impulseReceipt.nonce==nonce)FinishImpulse(Changed);
    // Before dispatch no Actor field has changed. After dispatch the engine
    // owns its one-update vector; never restore over a later native writer.
}
