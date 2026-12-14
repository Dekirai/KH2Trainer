// One owned command restriction. No Actor, status, save or command code writes.
// Include after GameplayStateSupport and DriveFeatures in TrainerBridge.cpp.
namespace command_challenge {
constexpr unsigned FirstSlot=501,LastSlot=509,ManualCommand=1501,OwnedCommand=1502;
enum Mode : unsigned { Off=0,Attack=1,Magic=2,Items=3 };
enum State : unsigned { Idle=0,Active=1,CleanupPending=2 };
enum Source : unsigned { None=0,Manual=1,Twitch=2 };
enum Reason : unsigned {
    Ready=0,IdleReason=1,EvidenceUnavailable=2,HostUnavailable=3,
    SceneUnavailable=4,UnsupportedPlayer=5,FormUnavailable=6,
    BindingUnavailable=7,CodeMismatch=8,ForeignChange=9,
    CleanupPendingReason=10,BridgeUnavailable=11
};
constexpr uint16_t kRoots[]={0,1,2,3};
// Only base Sora is admitted. Form bits remain exactly as the game supplied them.
constexpr uint16_t kFormMask=0x0001;
using Binding=drive_features::revert_lock::Binding;
#include "CommandChallengePins.inl"
#ifdef KH2_COMMAND_CHALLENGE_TESTS
bool testEvidenceReady=true,testRandom=true;
uint64_t testBridge=0xD9EAF65412345678ULL;
unsigned testScans=0;
gameplay_state::State (*testScene)(const TrainerContext&)=nullptr;
#endif
bool EvidenceReady() {
#ifdef KH2_COMMAND_CHALLENGE_TESTS
    return testEvidenceReady;
#else
    return kContractReady;
#endif
}
bool CodeReady() {
    if(!EvidenceReady() || !drive_features::revert_lock::CodeReady())return false;
    for(const auto& p:kPins)
        if(!drive_features::Range(g_base+p.rva,p.size) || memcmp(reinterpret_cast<const void*>(g_base+p.rva),p.bytes,p.size))return false;
    if(!drive_features::Range(g_base+0x5C4C68,sizeof(kVtableRvas)))return false;
    for(unsigned i=0;i<_countof(kVtableRvas);++i) {
        const uintptr_t callback=At<uintptr_t>(0x5C4C68+sizeof(uintptr_t)*i);
        if(callback!=g_base+kVtableRvas[i] &&
            !(i==3 && gameplay_state::commandFrameHookOwned && gameplay_state::commandFrameHookOwned(callback)))return false;
    }
    return true;
}
bool Thread(const TrainerContext& c) {
    return g_base && c.base==g_base && g_gameThread && g_gameThread==GetCurrentThreadId();
}
bool HostReady() { return drive_features::AllowedThread(); }
uint64_t bridge=0;
uintptr_t bridgeBase=0;
bool randomAttempted=false;
bool Identity(const TrainerContext& c) {
    if(!Thread(c))return false;
    if(randomAttempted)return bridge && bridgeBase==g_base;
    randomAttempted=true;bridgeBase=g_base;
#ifdef KH2_COMMAND_CHALLENGE_TESTS
    if(testRandom)bridge=testBridge;
#else
    HMODULE module=LoadLibraryExW(L"bcrypt.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(module) {
        using RandomFn=LONG(WINAPI*)(void*,unsigned char*,ULONG,ULONG);
        auto random=reinterpret_cast<RandomFn>(GetProcAddress(module,"BCryptGenRandom"));
        uint64_t nonce=0;
        if(random && random(nullptr,reinterpret_cast<unsigned char*>(&nonce),sizeof(nonce),2)>=0)bridge=nonce;
        FreeLibrary(module);
    }
#endif
    return bridge!=0;
}
struct Lease {
    State state=Idle;Mode mode=Off;Source source=None;uint64_t owner=0;
    Binding binding{};uint16_t added=0,expected=0;
} lease{};
Reason reason=IdleReason;
bool effective=false;
bool ReadBinding(Mode mode,Binding& out) {
    if(mode<Attack || mode>Items)return false;
#ifdef KH2_COMMAND_CHALLENGE_TESTS
    ++testScans;
#endif
    return drive_features::revert_lock::ReadRootBinding(out,kRoots[mode]);
}
void Forget(Reason why=IdleReason) {lease={};effective=false;reason=why;}
void Cleanup(const TrainerContext& c) {
    if(lease.state==Idle)return;
    lease.state=CleanupPending;effective=false;reason=CleanupPendingReason;
    if(!Thread(c) || bridgeBase!=g_base)return;
    Binding current;
    if(!ReadBinding(lease.mode,current)) {reason=BindingUnavailable;return;}
    if(!drive_features::revert_lock::Same(current,lease.binding) ||
       drive_features::Field<uint16_t>(current.row,44)!=lease.expected) {Forget(ForeignChange);return;}
    if(!lease.added) {Forget();return;}
    if(!Writable(reinterpret_cast<void*>(current.row+44),2))return;
    const SHORT expected=static_cast<SHORT>(lease.expected);
    const SHORT desired=static_cast<SHORT>(lease.expected&~lease.added);
    const bool restored=InterlockedCompareExchange16(reinterpret_cast<volatile SHORT*>(current.row+44),desired,expected)==expected;
    Forget(restored?IdleReason:ForeignChange);
}
Reason SceneReason(const TrainerContext& c) {
    if(!Thread(c) || !HostReady())return HostUnavailable;
#ifdef KH2_COMMAND_CHALLENGE_TESTS
    const auto s=testScene?testScene(c):gameplay_state::Inspect(c);
#else
    const auto s=gameplay_state::Inspect(c);
#endif
    // A recognized other player must release the global base-form bit even if
    // another gameplay check is currently unknown. Roxas can also use form0.
    if(s.role!=player_role::Unknown && s.role!=player_role::Sora)return UnsupportedPlayer;
    if(!s.known || s.role==player_role::Unknown)return SceneUnavailable;
    if(s.form!=0)return FormUnavailable;
    if(!c.sceneReady || !s.controllable)return SceneUnavailable;
    return Ready;
}
// Only publication/admission inspect the full table and current player. Idle
// frames do no scans; maintenance never needs to repeatedly write the mask.
void Observe(const TrainerContext& c) {
    effective=false;
    if(lease.state!=Active)return;
    if(!Thread(c)) {reason=HostUnavailable;return;}
    if(!HostReady()) {Cleanup(c);return;}
    if(!CodeReady()) {lease.state=CleanupPending;reason=CodeMismatch;return;}
    Binding current;
    if(!ReadBinding(lease.mode,current)) {lease.state=CleanupPending;reason=BindingUnavailable;return;}
    if(!drive_features::revert_lock::Same(current,lease.binding) ||
       drive_features::Field<uint16_t>(current.row,44)!=lease.expected) {Forget(ForeignChange);return;}
    reason=SceneReason(c);
    if(reason==UnsupportedPlayer) {Cleanup(c);return;}
    effective=reason==Ready && (lease.expected&1)!=0;
}
TrainerResult Acquire(const TrainerContext& c,Mode mode,Source source,uint64_t owner) {
    if(!EvidenceReady())return {3,L"Command challenges are not admitted for this build yet."};
    if(!Identity(c))return {3,L"Command challenges need a valid bridge identity and the update thread."};
    if(drive_features::queue.phase!=drive_features::Idle || drive_features::revert_lock::lease.state!=0)
        return {3,L"Finish the pending Drive action or Drive reward before starting a command challenge."};
    if(!HostReady() || SceneReason(c)!=Ready || !CodeReady())
        return {3,L"A fresh connection and controllable base Sora are required for a command challenge."};
    if(lease.state!=Idle) {
        if(lease.source!=source || lease.owner!=owner)
            return {3,L"Another action owns the command challenge. Release it first."};
        Observe(c);
        if(lease.state!=Active)return {3,L"The previous command challenge is no longer effective or still needs cleanup."};
        if(lease.mode==mode)return {0,L"This action already owns the selected command challenge."};
        if(source!=Manual)return {3,L"An owned command challenge cannot change its selection."};
        // Preflight the new root before giving up the existing manual choice.
        Binding next;
        if(!ReadBinding(mode,next) || !Writable(reinterpret_cast<void*>(next.row+44),2))
            return {3,L"The requested command row is unavailable."};
        if(drive_features::Field<uint16_t>(next.row,44)&kFormMask)
            return {3,L"The requested command is already restricted by the game or another action."};
        Cleanup(c);
        if(lease.state!=Idle)return {3,L"The previous command challenge is still being released."};
        if(reason==ForeignChange)return {3,L"The previous command challenge was changed by another writer."};
    }
    Binding current;
    if(!ReadBinding(mode,current) || !Writable(reinterpret_cast<void*>(current.row+44),2))
        return {3,L"The requested command row is unavailable or not writable."};
    const uint16_t prior=drive_features::Field<uint16_t>(current.row,44),expected=prior|kFormMask;
    if(prior&kFormMask)return {3,L"The requested command is already restricted by the game or another action."};
    if(InterlockedCompareExchange16(reinterpret_cast<volatile SHORT*>(current.row+44),static_cast<SHORT>(expected),static_cast<SHORT>(prior))!=static_cast<SHORT>(prior))
        return {3,L"The command restriction changed before acquisition."};
    lease={Active,mode,source,owner,current,static_cast<uint16_t>(kFormMask&~prior),expected};
    effective=false;reason=IdleReason; // A command ACK is not an effectiveness observation.
    return {0,L"Command challenge acquired; waiting for a fresh effective observation."};
}
bool Handle(const TrainerContext& c,unsigned slot,const double args[8],TrainerResult& result) {
    if(slot<FirstSlot || slot>LastSlot)return false;
    result={2,L"Invalid command challenge arguments."};
    if(!args)return true;
    if(slot>502) {result={1,L"This command challenge value is read-only."};return true;}
    if(slot==501) {
        if(!IsInteger(args[0],0,3))return true;
        for(unsigned i=1;i<8;++i)if(args[i]!=0)return true;
        if(!Thread(c)) {result={3,L"Command challenges require the update thread."};return true;}
        if(lease.state!=Idle && lease.source!=Manual) {result={3,L"A Twitch reward owns the command challenge."};return true;}
        if(args[0]==0) {Cleanup(c);result={0,lease.state==Idle?L"Manual command challenge is off.":L"Manual command challenge cleanup is pending."};return true;}
        result=Acquire(c,static_cast<Mode>(static_cast<unsigned>(args[0])),Manual,0);
        return true;
    }
    if(!IsInteger(args[0],0,1) || !IsInteger(args[1],1,3))return true;
    for(unsigned i=2;i<6;++i)if(!IsInteger(args[i],0,4294967295.0))return true;
    if(args[6]!=0 || args[7]!=0)return true;
    const uint64_t owner=static_cast<uint32_t>(args[2])|(uint64_t(static_cast<uint32_t>(args[3]))<<32);
    const uint64_t requestedBridge=static_cast<uint32_t>(args[4])|(uint64_t(static_cast<uint32_t>(args[5]))<<32);
    if(!owner || !requestedBridge)return true;
    if(!Identity(c) || bridge!=requestedBridge) {result={3,L"The command challenge belongs to another bridge session or thread."};return true;}
    const Mode mode=static_cast<Mode>(static_cast<unsigned>(args[1]));
    if(args[0]==0) {
        if(lease.state!=Idle && (lease.source!=Twitch || lease.owner!=owner || lease.mode!=mode)) {
            result={0,L"This reward no longer owns the selected challenge; the current owner is unchanged."};return true;
        }
        Cleanup(c);result={0,lease.state==Idle?L"Owned command challenge released or already absent.":L"Owned command challenge cleanup is pending."};return true;
    }
    result=Acquire(c,mode,Twitch,owner);return true;
}
void Tick(const TrainerContext& c) {
    if(lease.state==CleanupPending || (lease.state==Active && !HostReady()))Cleanup(c);
}
void Snapshot(const TrainerContext& c) {
    if(!EvidenceReady())return;
    Identity(c);
    Observe(c);
    const uint64_t instance=bridgeBase==g_base?bridge:0;
    const Reason observedReason=instance?reason:BridgeUnavailable;
    SnapshotValue(501,lease.mode);SnapshotValue(502,lease.state);SnapshotValue(503,lease.source);
    SnapshotValue(504,static_cast<uint32_t>(lease.owner));SnapshotValue(505,static_cast<uint32_t>(lease.owner>>32));
    SnapshotValue(506,static_cast<uint32_t>(instance));SnapshotValue(507,static_cast<uint32_t>(instance>>32));
    SnapshotValue(508,effective?1:0);SnapshotValue(509,observedReason);
}
}
bool CommandChallengeHandle(const TrainerContext& c,unsigned slot,const double args[8],TrainerResult& result) {
    return command_challenge::Handle(c,slot,args,result);
}
void CommandChallengeTick(const TrainerContext& c) { command_challenge::Tick(c); }
void CommandChallengeReset(const TrainerContext& c) { command_challenge::Cleanup(c); }
void CommandChallengeSnapshot(const TrainerContext& c) { command_challenge::Snapshot(c); }
void CommandChallengeCapabilities() {
    if(command_challenge::EvidenceReady())
        for(unsigned slot=command_challenge::FirstSlot;slot<=command_challenge::LastSlot;++slot)SupportCapability(slot);
}
