// Native one-shot screen pulses, sound audition and current-action replay.
// Included after GameplayStateSupport, CombatFeatures and AudioFeatures.
// Evidence: artifacts/rea-implementation-20261101/scripts and the preceding REA study.
// These actions never accept process pointers, script text, or arbitrary native addresses.
namespace script_expansion {
#include "ScriptExpansionPins.inl"
constexpr unsigned WhiteSlot=600,BlackSlot=601,SoundSlot=602,ReplaySlot=603;
constexpr unsigned FadeReadySlot=604,SoundCountSlot=605,ReplayReadySlot=606,QueueSlot=607;
constexpr unsigned FadeSerialSlot=608,FadeOutcomeSlot=609,SoundSerialSlot=610,SoundOutcomeSlot=611;
constexpr unsigned ReplaySerialSlot=612,ReplayOutcomeSlot=613,SoundStopSlot=614;
constexpr unsigned ActionNameFirst=615,ActionNameWords=16;
constexpr unsigned FadeNonceSlot=636,SoundNonceSlot=637,ActionNonceSlot=638,ImpulseNonceSlot=639;
constexpr uintptr_t Overlay=0xABB3B0,SoundLock=0x2B81278,BankLock=0x2B81BD0;
enum Outcome : unsigned { Never=0,Accepted=1,Completed=2,Changed=3,SceneEnded=4,TimedOut=5,Rejected=6 };
struct Receipt { uint32_t serial=0; Outcome outcome=Never;uint32_t nonce=0; };
Receipt fadeReceipt{},soundReceipt{},actionReceipt{};
struct Scene { uintptr_t player=0,status=0,heap=0,scheduler=0; BYTE room[10]{}; };
struct FadeObservation { bool active=false; Scene scene{}; DWORD started=0; BYTE color=0;float rate=0,remaining=0; } fade{};
struct SoundLease { bool active=false; unsigned id=0,number=0; uintptr_t system=0;DWORD started=0;Scene scene{}; } sound{};
struct ActionObservation { bool active=false; Scene scene{}; uintptr_t actor=0,status=0,table=0,entry=0; int readIndex=0;DWORD started=0; } action{};
uint32_t nextSoundId=0;
DWORD lastSoundPoll=0,lastActionPoll=0;
using FadeFn=void (__fastcall*)(uintptr_t,int,BYTE);
using SoundFn=void (__fastcall*)(unsigned,unsigned);
using StopSoundFn=void (__fastcall*)(int,int,int,float,unsigned);
using QueueFn=void (__fastcall*)(uintptr_t,const char*);
#ifdef KH2_SCRIPT_EXPANSION_TESTS
DWORD testNow=100000;
FadeFn testFade=nullptr;SoundFn testSound=nullptr;StopSoundFn testStop=nullptr;QueueFn testQueue=nullptr;
bool testControllable=true;
#endif
DWORD Now() {
#ifdef KH2_SCRIPT_EXPANSION_TESTS
    return testNow;
#else
    return GetTickCount();
#endif
}
template<class T>T& Field(uintptr_t p,SIZE_T offset=0) { return *reinterpret_cast<T*>(p+offset); }
bool Range(uintptr_t p,SIZE_T n) { return p && n<=UINTPTR_MAX-p && Readable(reinterpret_cast<const void*>(p),n); }
bool WRange(uintptr_t p,SIZE_T n) { return Range(p,n) && Writable(reinterpret_cast<void*>(p),n); }
bool OnThread() { return g_base && g_gameThread && GetCurrentThreadId()==g_gameThread; }
bool HostFresh() { return OnThread() && !InterlockedCompareExchange(&g_disabled,0,0) && g_shared &&
    g_shared->hostHeartbeat && static_cast<DWORD>(Now()-g_shared->hostHeartbeat)<=5000; }
bool Controlled(const TrainerContext& c) {
    if(!HostFresh() || c.base!=g_base || !c.sceneReady || !combat::PlayerReady(c))return false;
#ifdef KH2_SCRIPT_EXPANSION_TESTS
    return testControllable;
#else
    return gameplay_state::Inspect(c).controllable;
#endif
}
bool Code(const Pin* pins,SIZE_T count) {
    for(SIZE_T i=0;i<count;++i)if(!Range(g_base+pins[i].rva,pins[i].count) ||
        memcmp(reinterpret_cast<const void*>(g_base+pins[i].rva),pins[i].bytes,pins[i].count))return false;
    return true;
}
Scene Capture(const TrainerContext& c) {
    Scene s{c.player,c.status,At<uintptr_t>(0x9BA920),At<uintptr_t>(0x716868),{}};
    memcpy(s.room,reinterpret_cast<const void*>(g_base+0x717008),10);return s;
}
bool Same(const Scene& s,const TrainerContext& c) {
    return s.player==c.player && s.status==c.status && s.heap==At<uintptr_t>(0x9BA920) &&
        s.scheduler==At<uintptr_t>(0x716868) && !memcmp(s.room,reinterpret_cast<const void*>(g_base+0x717008),10);
}
void Next(Receipt& r,uint32_t nonce=0) { if(++r.serial==0)++r.serial;r.outcome=Accepted;r.nonce=nonce; }
bool FadeObject() {
    if(!Range(g_base+Overlay,280) || At<uintptr_t>(Overlay)!=g_base+FadeVtable ||
       !Range(g_base+FadeVtable,16))return false;
    for(unsigned i=0;i<2;++i)if(At<uintptr_t>(FadeVtable+8*i)!=g_base+FadeVtableTargets[i])return false;
    return Range(g_base+FadeVtableTargets[0],sizeof(FadeVirtual0)) &&
        Range(g_base+FadeVtableTargets[1],sizeof(FadeVirtual1)) &&
        !memcmp(reinterpret_cast<void*>(g_base+FadeVtableTargets[0]),FadeVirtual0,sizeof(FadeVirtual0)) &&
        !memcmp(reinterpret_cast<void*>(g_base+FadeVtableTargets[1]),FadeVirtual1,sizeof(FadeVirtual1));
}
bool FadeReady(const TrainerContext& c) {
    return Controlled(c) && !fade.active && Code(FadePins,_countof(FadePins)) && FadeObject() &&
        At<int>(Overlay+264)==0 && At<BYTE>(Overlay+23)==0 && At<int>(Overlay+276)==0 &&
        !At<BYTE>(0xABB024) && isfinite(At<float>(0x717484)) &&
        At<float>(0x717484)>0 && At<float>(0x717484)<=6 && WRange(g_base+Overlay,280);
}
bool StartFade(const TrainerContext& c,bool white,unsigned amount,uint32_t nonce=0) {
    if(amount<1 || amount>90 || !FadeReady(c))return false;
    auto fn=reinterpret_cast<FadeFn>(g_base+0x156C90);
#ifdef KH2_SCRIPT_EXPANSION_TESTS
    fn=testFade;
#endif
    if(!fn)return false;
    Next(fadeReceipt,nonce);
    fn(g_base+Overlay,static_cast<int>(amount),white?1:0);
    if(At<int>(Overlay+264)!=1 || At<int>(Overlay+260)!=1 || At<BYTE>(Overlay+256)!=(white?1:0) ||
       At<float>(Overlay+268)!=2.0f*amount || At<float>(Overlay+272)!=128.0f/(2.0f*amount)) {
        fadeReceipt.outcome=Changed;return false;
    }
    fade={true,Capture(c),Now(),static_cast<BYTE>(white),At<float>(Overlay+272),At<float>(Overlay+268)};
    return true;
}
void ObserveFade(const TrainerContext& c) {
    if(!fade.active)return;
    if(!OnThread() || c.base!=g_base)return;
    if(!c.sceneReady || !Same(fade.scene,c)) {fade.active=false;fadeReceipt.outcome=SceneEnded;return;}
    if(!FadeObject()) {fade.active=false;fadeReceipt.outcome=Changed;return;}
    const int state=At<int>(Overlay+264);
    if(state==0) {fade.active=false;fadeReceipt.outcome=Completed;return;}
    const float remaining=At<float>(Overlay+268);
    if((state!=1 && state!=2) || At<BYTE>(Overlay+256)!=fade.color || At<float>(Overlay+272)!=fade.rate ||
       !isfinite(remaining) || remaining>fade.remaining || At<int>(Overlay+276) ||
       At<uintptr_t>(Overlay+144)!=(fade.color?72u:68u)) {
        fade.active=false;fadeReceipt.outcome=Changed;return;
    }
    fade.remaining=remaining;
    if(static_cast<DWORD>(Now()-fade.started)>15000) {fade.active=false;fadeReceipt.outcome=TimedOut;}
    // This is a native one-shot request. Never zero a possibly foreign global
    // fade on host loss/reset: state1->2->0 completes in the normal renderer.
}
bool SoundSystem();
bool TryAudioLocks() {
    if(!SoundSystem())return false;
    if(!Range(g_base+SoundLock,sizeof(CRITICAL_SECTION)) || !Range(g_base+BankLock,sizeof(CRITICAL_SECTION)))return false;
    if(!TryEnterCriticalSection(reinterpret_cast<CRITICAL_SECTION*>(g_base+SoundLock)))return false;
    if(!TryEnterCriticalSection(reinterpret_cast<CRITICAL_SECTION*>(g_base+BankLock))) {
        LeaveCriticalSection(reinterpret_cast<CRITICAL_SECTION*>(g_base+SoundLock));return false;
    }return true;
}
void LeaveAudioLocks() {
    LeaveCriticalSection(reinterpret_cast<CRITICAL_SECTION*>(g_base+BankLock));
    LeaveCriticalSection(reinterpret_cast<CRITICAL_SECTION*>(g_base+SoundLock));
}
bool SoundSystem() {
    return Range(g_base+0x8BBD08,8) && Range(At<uintptr_t>(0x8BBD08),8) &&
        Range(g_base+0x2B81DE0,8) && Range(At<uintptr_t>(0x2B81DE0),160) &&
        Field<uintptr_t>(At<uintptr_t>(0x2B81DE0))==g_base+audio_mix::DriverVtable &&
        Field<BYTE>(At<uintptr_t>(0x2B81DE0),52)!=0 &&
        Range(g_base+audio_mix::DriverVtable,152) &&
        At<uintptr_t>(audio_mix::DriverVtable+144)==g_base+0x093330;
}
bool BankCount(unsigned& count) {
    count=0;if(!SoundSystem())return false;
    uintptr_t nodes[256]{};unsigned n=0;uintptr_t selected=0;
    uintptr_t node=At<uintptr_t>(0x713450);
    while(node) {
        if(n==_countof(nodes) || !Range(node,112))return false;
        for(unsigned i=0;i<n;++i)if(nodes[i]==node)return false;
        nodes[n++]=node;
        if(!selected && Field<int>(node,72)==2 && Field<int>(node,76)>=0)selected=node;
        node=Field<uintptr_t>(node,8);
    }
    if(!selected)return false;
    // Pinned Driver::BankController factory 093330 copies this handle without
    // transforming it. Match the same generation/backlink checks as 07DE00.
    const unsigned handle=Field<unsigned>(selected,80),index=handle>>20;
    const uintptr_t pool=At<uintptr_t>(0x2B812B0),stride=At<uintptr_t>(0x2B812B8),link=At<uintptr_t>(0x2B81318);
    if(!handle || !pool || stride<160 || stride>0x100000 || link>stride-24 ||
       index>4095 || index>(UINTPTR_MAX-pool)/stride)return false;
    const uintptr_t bank=pool+index*stride;
    if(!Range(bank,stride) || Field<uintptr_t>(bank,link+16)!=g_base+0x2B81300 ||
       Field<unsigned>(bank,32)!=handle)return false;
    const uintptr_t vt=Field<uintptr_t>(bank);
    if(!Range(vt,72) || Field<uintptr_t>(vt,64)!=g_base+0x0A0380)return false;
    count=Field<uint16_t>(bank,152);
    return count>0 && count<=10000;
}
struct Playback { uintptr_t head=0; int count=0;unsigned matches=0;uintptr_t matching=0; };
bool PlaybackList(unsigned number,unsigned id,Playback& view) {
    view={};view.head=At<uintptr_t>(0x713470);
    if(!WRange(g_base+0x713470,20) || !Range(g_base+PlaybackVtable,8) ||
       At<uintptr_t>(PlaybackVtable)!=g_base+0x136340)return false;
    const int declared=At<int>(0x713480);
    if(declared<0 || declared>512)return false;
    uintptr_t seen[512]{},node=view.head,tail=0;
    while(node) {
        if(view.count==512 || !WRange(node,72))return false;
        for(int i=0;i<view.count;++i)if(seen[i]==node)return false;
        seen[view.count++]=node;tail=node;
        if(Field<int>(node,48)==2 && Field<unsigned>(node,52)==number && Field<unsigned>(node,56)==id) {
            if(Field<uint16_t>(node,62)!=2 || Field<uintptr_t>(node)!=g_base+PlaybackVtable)return false;
            ++view.matches;view.matching=node;
        }
        node=Field<uintptr_t>(node,8);
    }
    return view.count==declared && tail==At<uintptr_t>(0x713478);
}
bool StartSound(const TrainerContext& c,unsigned number,uint32_t nonce=0) {
    if(!Controlled(c) || sound.active || !Code(SoundPins,_countof(SoundPins)) || !TryAudioLocks())return false;
    bool success=false;
    __try {
        unsigned count=0;
        if(!BankCount(count) || number>=count || nextSoundId>=0x00ffffff)__leave;
        // IDs are never reused by this bridge. A bounded full-list check
        // protects even the initial candidate from an existing game/mod tuple.
        unsigned id=0;
        Playback before{};
        for(unsigned attempt=0;attempt<64;++attempt) {
            if(nextSoundId>=0x00ffffff)__leave;
            id=0x4B000000u|++nextSoundId;
            if(!PlaybackList(number,id,before))__leave;
            if(before.matches==0)break;
            id=0;
        }
        if(!id || before.count>=256)__leave;
        auto fn=reinterpret_cast<SoundFn>(g_base+0x1DD170);
#ifdef KH2_SCRIPT_EXPANSION_TESTS
        fn=testSound;
#endif
        if(!fn)__leave;
        Next(soundReceipt,nonce);
        sound={true,id,number,At<uintptr_t>(0x8BBD08),Now(),Capture(c)};lastSoundPoll=Now();
        fn(number,id);
        Playback after{};
        if(!PlaybackList(number,id,after) || after.matches!=1 || after.count!=before.count+1 ||
           after.head!=after.matching || Field<uintptr_t>(after.head,8)!=before.head) {
            // The native API returns zero both on success and failure. Keep
            // the exclusive tuple lease until a valid list proves absence;
            // an ambiguous admission must never orphan a possible loop.
            if(PlaybackList(number,id,after) && after.matches==0)sound={};
            soundReceipt.outcome=Rejected;__leave;
        }
        success=true;
    } __finally {LeaveAudioLocks();}
    return success;
}
void PollSound(const TrainerContext& c,bool stop) {
    if(!sound.active || !OnThread())return;
    const DWORD now=Now();
    if(!stop && static_cast<DWORD>(now-lastSoundPoll)<100)return;
    lastSoundPoll=now;
    if(!Range(g_base+0x8BBD08,8) || At<uintptr_t>(0x8BBD08)!=sound.system) {
        sound={};soundReceipt.outcome=SceneEnded;return;
    }
    if(!Code(SoundPins,_countof(SoundPins)) || !TryAudioLocks())return;
    __try {
        Playback current{};
        if(!PlaybackList(sound.number,sound.id,current))__leave;
        if(current.matches==0) {sound={};soundReceipt.outcome=Completed;__leave;}
        if(current.matches!=1) {sound={};soundReceipt.outcome=Changed;__leave;}
        if(stop || !HostFresh() || !c.sceneReady || c.base!=g_base || !Same(sound.scene,c) ||
           static_cast<DWORD>(now-sound.started)>=3000) {
            auto fn=reinterpret_cast<StopSoundFn>(g_base+0x139470);
#ifdef KH2_SCRIPT_EXPANSION_TESTS
            fn=testStop;
#endif
            if(!fn)__leave;
            fn(2,static_cast<int>(sound.number),static_cast<int>(sound.id),-1.0f,0);
            Playback after{};
            if(PlaybackList(sound.number,sound.id,after) && after.matches==0) {
                sound={};soundReceipt.outcome=Completed;
            }
        }
    } __finally {LeaveAudioLocks();}
}
struct ActionView { combat::Target target{};uintptr_t table=0,entry=0;int write=0,read=0;char name[64]{}; };
bool CopyName(uintptr_t p,char name[64]) {
    if(!Range(p,64))return false;
    for(unsigned i=0;i<64;++i) {
        const unsigned char ch=Field<unsigned char>(p,i);
        if(ch==0) {name[i]=0;return i!=0;}
        if(ch<32 || ch>126)return false;
        name[i]=static_cast<char>(ch);
    }return false;
}
bool CurrentAction(const TrainerContext& c,ActionView& v,bool full) {
    if(!Controlled(c) || !combat::GetTarget(c,v.target,true) || !Range(v.target.actor,1216))return false;
    const uintptr_t controller=v.target.actor+912;
    v.write=Field<int>(controller);v.read=Field<int>(controller,4);
    if(v.write<0 || v.write>15 || v.read<0 || v.read>15 || (full && v.write!=v.read) ||
       (Field<unsigned>(controller,300)&1))return false;
    v.table=Field<uintptr_t>(controller,272);v.entry=Field<uintptr_t>(controller,280);
    if(!Range(v.table,4096) || v.entry<v.table || v.entry-v.table>=4096 ||
       ((v.entry-v.table)%32)!=0 || !Field<uintptr_t>(controller,288))return false;
    const uintptr_t wrapper=Field<uintptr_t>(controller,264);
    const uintptr_t vm=Field<uintptr_t>(v.target.actor,1456);
    if(!Range(wrapper,8) || DecodePacked(Field<uint32_t>(wrapper,4))!=v.target.actor ||
       !Range(vm,64) || (Field<unsigned>(vm,56)&2) ||
       !CopyName(DecodePacked(Field<uint32_t>(v.entry)),v.name))return false;
    if(full) {
        // The native strcmp scan may inspect every preceding table entry.
        // Validate all encoded names, not only the chosen entry.
        for(unsigned i=0;i<128;++i) {
            const auto packed=Field<uint32_t>(v.table,32*i);
            char scratch[64]{};
            if(packed && !CopyName(DecodePacked(packed),scratch))return false;
            // Native lookup selects the first matching name. A duplicate name
            // must not redirect a replay to a different registered action.
            if(packed && !strcmp(scratch,v.name) && v.table+32*i!=v.entry)return false;
        }
    }
    return true;
}
bool Replay(const TrainerContext& c,uint32_t nonce=0) {
    ActionView view{};
    if(action.active || !Code(ActionPins,_countof(ActionPins)) || !CurrentAction(c,view,true) ||
       !WRange(view.target.actor+912,264))return false;
    auto fn=reinterpret_cast<QueueFn>(g_base+0x3CAB00);
#ifdef KH2_SCRIPT_EXPANSION_TESTS
    fn=testQueue;
#endif
    if(!fn)return false;
    Next(actionReceipt,nonce);
    fn(view.target.actor+912,view.name);
    const uintptr_t ctl=view.target.actor+912;
    if(Field<int>(ctl)!=(view.write+1)%16 || Field<int>(ctl,4)!=view.read ||
       Field<uintptr_t>(ctl,8+16*view.write)!=view.entry) {
        actionReceipt.outcome=Rejected;return false;
    }
    action={true,Capture(c),view.target.actor,view.target.status,view.table,view.entry,view.read,Now()};
    lastActionPoll=Now();return true;
}
void PollAction(const TrainerContext& c) {
    if(!action.active || !OnThread() || static_cast<DWORD>(Now()-lastActionPoll)<100)return;
    lastActionPoll=Now();
    combat::Target target{};
    if(!c.sceneReady || !Same(action.scene,c) || !combat::ObserveTarget(c,target,true) ||
       target.actor!=action.actor || target.status!=action.status) {
        action.active=false;actionReceipt.outcome=SceneEnded;return;
    }
    const uintptr_t ctl=target.actor+912;
    if(!Range(ctl,304) || Field<uintptr_t>(ctl,272)!=action.table) {
        action.active=false;actionReceipt.outcome=Changed;return;
    }
    if(Field<int>(ctl,4)!=action.readIndex) {
        action.active=false;actionReceipt.outcome=Completed;return;
    }
    if(static_cast<DWORD>(Now()-action.started)>15000) {
        action.active=false;actionReceipt.outcome=TimedOut;
    }
    // An accepted queued action belongs to the engine. Never remove ring entries
    // after scripts may have queued further work or the actor may have retired.
}
#include "ScriptExpansionImpulse.inl"
}
void ScriptExpansionBeginUpdate() {
    using namespace script_expansion;
    if(!OnThread())return;
    if(++updateDepth!=1) {updateEpochValid=false;return;}
    if(++updateEpoch==0)++updateEpoch;
    updateEpochValid=true;
}
void ScriptExpansionEndUpdate() {
    using namespace script_expansion;
    if(!OnThread() || !updateDepth)return;
    if(updateDepth==1 && updateEpochValid)completedUpdateEpoch=updateEpoch;
    --updateDepth;
}
bool ScriptExpansionHandle(const TrainerContext& c,unsigned slot,const double args[8],TrainerResult& r) {
    using namespace script_expansion;
    if(slot<WhiteSlot || slot>ImpulseCancelSlot)return false;
    r={1,L"This observation is read-only."};
    if(slot==ImpulseCancelSlot) {
        if(!IsInteger(args[0],0,4294967295.0)) {r={2,L"The request identity is invalid."};return true;}
        PollImpulse(c);CancelImpulse(static_cast<uint32_t>(args[0]));
        r={0,L"The matching pending nudge was cancelled. Other requests are preserved."};return true;
    }
    if(slot==PushSlot || slot==PullSlot) {
        if(!IsInteger(args[0],1,60) || !IsInteger(args[1],0,4294967295.0)) {r={2,L"Choose nudge strength from 1 to 60 with a valid request identity."};return true;}
        r=StartImpulse(c,slot==PullSlot,static_cast<float>(args[0]),static_cast<uint32_t>(args[1]))?
            TrainerResult{0,L"Target nudge queued for its next normal physics update. Native world collision remains active."}:
            TrainerResult{3,L"Manually target a supported ordinary enemy with normal collision and no pending extra movement."};return true;
    }
    if(slot==SoundStopSlot) {if(!OnThread())return true;PollSound(c,true);r={sound.active?3:0,sound.active?L"The sound is busy; its owned stop will retry.":L"The trainer sound has ended."};return true;}
    if(slot==WhiteSlot || slot==BlackSlot) {
        if(!IsInteger(args[1],0,4294967295.0)) {r={2,L"The request identity is invalid."};return true;}
        if(!IsInteger(args[0],1,90)) {r={2,L"Choose a screen pulse setting from 1 to 90."};return true;}
        r=StartFade(c,slot==WhiteSlot,static_cast<unsigned>(args[0]),static_cast<uint32_t>(args[1]))?TrainerResult{0,L"Screen pulse requested. The native renderer fades it out; later scene fades take priority."}:
            TrainerResult{3,L"A controllable scene with no active screen fade is required."};return true;
    }
    if(slot==SoundSlot) {
        if(!IsInteger(args[1],0,4294967295.0)) {r={2,L"The request identity is invalid."};return true;}
        if(!IsInteger(args[0],0,9999)) {r={2,L"Choose an available sound number."};return true;}
        r=StartSound(c,static_cast<unsigned>(args[0]),static_cast<uint32_t>(args[1]))?TrainerResult{0,L"Loaded game sound started. It ends naturally or is stopped after three seconds."}:
            TrainerResult{3,L"The requested sound is unavailable, busy, or was not admitted."};return true;
    }
    if(slot==ReplaySlot) {
        if(!IsInteger(args[0],0,4294967295.0)) {r={2,L"The request identity is invalid."};return true;}
        r=Replay(c,static_cast<uint32_t>(args[0]))?TrainerResult{0,L"The target's current registered action was queued once. The engine chooses when to consume it."}:
            TrainerResult{3,L"Manually target a living enemy with an active registered action and an empty action queue."};return true;
    }
    return true;
}
void ScriptExpansionTick(const TrainerContext& c) {
    if(!script_expansion::OnThread())return;
    script_expansion::ObserveFade(c);script_expansion::PollSound(c,false);script_expansion::PollAction(c);
    script_expansion::PollImpulse(c);
}
void ScriptExpansionReset(const TrainerContext& c) {
    if(!script_expansion::OnThread())return;
    script_expansion::PollSound(c,true);
    script_expansion::PollImpulse(c);
    if(script_expansion::impulse.stage)script_expansion::FinishImpulse(script_expansion::Changed);
    else script_expansion::UninstallImpulseHook();
    // Already accepted one-shot fade/actor actions finish in their native owners.
}
void ScriptExpansionCapabilities() {
    using namespace script_expansion;
    for(unsigned slot=WhiteSlot;slot<ActionNameFirst+ActionNameWords;++slot)SupportCapability(slot);
    SupportCapability(FadeNonceSlot);SupportCapability(SoundNonceSlot);SupportCapability(ActionNonceSlot);
    for(unsigned slot=PushSlot;slot<=ImpulseOutcomeSlot;++slot)SupportCapability(slot);
    SupportCapability(ImpulseNonceSlot);SupportCapability(ImpulseCancelSlot);
}
void ScriptExpansionSnapshot(const TrainerContext& c) {
    using namespace script_expansion;
    SnapshotValue(FadeSerialSlot,fadeReceipt.serial);SnapshotValue(FadeOutcomeSlot,fadeReceipt.outcome);
    SnapshotValue(SoundSerialSlot,soundReceipt.serial);SnapshotValue(SoundOutcomeSlot,soundReceipt.outcome);
    SnapshotValue(ReplaySerialSlot,actionReceipt.serial);SnapshotValue(ReplayOutcomeSlot,actionReceipt.outcome);
    SnapshotValue(FadeNonceSlot,fadeReceipt.nonce);SnapshotValue(SoundNonceSlot,soundReceipt.nonce);
    SnapshotValue(ActionNonceSlot,actionReceipt.nonce);
    SnapshotValue(ImpulseSerialSlot,impulseReceipt.serial);SnapshotValue(ImpulseOutcomeSlot,impulseReceipt.outcome);
    SnapshotValue(ImpulseNonceSlot,impulseReceipt.nonce);
    if(!HostFresh() || c.base!=g_base)return;
    combat::Target impulseTarget{};
    SnapshotValue(ImpulseReadySlot,!impulse.stage && ImpulseType(c,impulseTarget,true) && ImpulseHookReady(true)?1:0);
    SnapshotValue(FadeReadySlot,FadeReady(c)?1:0);
    if(Code(SoundPins,_countof(SoundPins)) && TryAudioLocks()) {
        __try {unsigned count=0;if(BankCount(count))SnapshotValue(SoundCountSlot,count);}
        __finally {LeaveAudioLocks();}
    }
    ActionView v{};
    if(CurrentAction(c,v,false)) {
        SnapshotValue(ReplayReadySlot,!action.active && v.write==v.read?1:0);
        SnapshotValue(QueueSlot,(v.write-v.read+16)%16);
        for(unsigned i=0;i<ActionNameWords;++i) {
            uint32_t word=0;memcpy(&word,v.name+4*i,4);SnapshotValue(ActionNameFirst+i,word);
        }
    }
}

