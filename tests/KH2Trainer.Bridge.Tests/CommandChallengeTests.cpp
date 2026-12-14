#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <limits>
namespace { DWORD fakeNow=100000; DWORD WINAPI TestNow() {return fakeNow;} }
#define GetTickCount TestNow
#define KH2DEV_PAYLOAD_TESTS
#define KH2_ACTOR_LIFETIME_TESTS
#define KH2_COMMAND_CHALLENGE_TESTS
#include "../../src/KH2Trainer.Bridge/TrainerBridge.cpp"
#undef GetTickCount

// Private allocated memory and a synthetic control observation only. Native
// command rows, validation, CAS, wire dispatch and cleanup are production code.
namespace {
namespace cc=command_challenge;
namespace rl=drive_features::revert_lock;
SharedState fixture{};
unsigned checks=0,failures=0;
constexpr uintptr_t barRva=0x2A30000,tableRva=barRva+0x100;
constexpr uint64_t owner=0xFEDCBA9876543210ULL;
gameplay_state::State scene{};
void Check(bool good,const char* text) {++checks;if(!good){++failures;printf("FAIL: %s\n",text);}}
gameplay_state::State Scene(const TrainerContext&) {return scene;}
uint32_t Encode(uintptr_t address) {
    const uintptr_t region=address&~uintptr_t(0x1ffffff);
    for(unsigned i=1;i<64;++i) {
        auto& cell=At<uintptr_t>(0x2B0D720+8*i);
        if(!cell || cell==region) {cell=region;return 0x80000000u|(i<<25)|static_cast<uint32_t>(address&0x1ffffff);}
    }
    abort();
}
uintptr_t Row(unsigned id) {return tableRva+8+48*(id==5?3:id-1);}
uint16_t& Mask(unsigned id) {return At<uint16_t>(Row(id)+44);}
TrainerContext Context() {return MakeTrainerContext();}
void Setup(uint16_t prior=0) {
    ZeroMemory(reinterpret_cast<void*>(g_base),kImageSize);ZeroMemory(&fixture,sizeof(fixture));
    g_shared=&fixture;g_gameThread=GetCurrentThreadId();g_disabled=0;g_hostExpired=false;g_snapshotSchedule={};
    actor_lifetime::observerStatus=actor_lifetime::Fault;
    fakeNow=100000;fixture.hostHeartbeat=fakeNow;
    drive_features::queue={};rl::lease={};
    cc::Forget();cc::bridge=0;cc::bridgeBase=0;cc::randomAttempted=false;
    cc::testRandom=true;cc::testEvidenceReady=true;cc::testScene=Scene;cc::testScans=0;
    scene={};scene.known=true;scene.controllable=true;scene.role=player_role::Sora;
    scene.form=0;scene.blockers=0;scene.characterId=1;scene.fieldState=1;
    At<BYTE>(kSceneReadyRva)=1;At<uintptr_t>(kItemTableRva)=g_base+0x200000;
    At<uintptr_t>(kGameSchedulerRva)=g_base+0x201000;At<int>(0x716884)=1;
    At<uintptr_t>(0x2AE5E50)=g_base+barRva;At<uintptr_t>(0x2A161E8)=g_base+tableRva;
    At<unsigned>(barRva-16)=0x1000;At<unsigned>(barRva-12)=0x23234141;At<unsigned>(barRva-8)=1;
    At<unsigned>(barRva)=0x01524142;At<int>(barRva+4)=1;At<uint32_t>(barRva+8)=Encode(g_base+barRva);
    At<uint16_t>(barRva+16)=2;At<unsigned>(barRva+20)=0x00646D63;
    At<uint32_t>(barRva+24)=Encode(g_base+tableRva);At<unsigned>(barRva+28)=8+4*48;
    At<int>(tableRva+4)=4;
    for(unsigned id:{1u,2u,3u,5u}) {At<uint16_t>(Row(id))=At<uint16_t>(Row(id)+2)=static_cast<uint16_t>(id);Mask(id)=prior;}
    for(const auto& p:rl::kPins)memcpy(reinterpret_cast<void*>(g_base+p.rva),p.bytes,p.size);
    for(const auto& p:cc::kPins)memcpy(reinterpret_cast<void*>(g_base+p.rva),p.bytes,p.size);
    for(unsigned i=0;i<_countof(cc::kVtableRvas);++i)At<uintptr_t>(0x5C4C68+8*i)=g_base+cc::kVtableRvas[i];
    Check(cc::Identity(Context()),"private bridge identity initialized");
}
TrainerResult Call(unsigned slot,const double* args,const TrainerContext* c=nullptr) {
    TrainerResult result{};Check(CommandChallengeHandle(c?*c:Context(),slot,args,result),"challenge slot routed");return result;
}
TrainerResult Manual(unsigned mode) {double args[8]={double(mode)};return Call(501,args);}
TrainerResult Owned(unsigned operation=1,unsigned mode=1,uint64_t token=owner,uint64_t instance=0) {
    if(!instance)instance=cc::bridge;
    double args[8]={double(operation),double(mode),double(uint32_t(token)),double(uint32_t(token>>32)),double(uint32_t(instance)),double(uint32_t(instance>>32))};
    return Call(502,args);
}
void Snapshot() {CommandChallengeSnapshot(Context());}
void Wire(unsigned command,const double* args) {
    fixture.commandId=command;fixture.commandIssuedAt=fakeNow;memcpy(fixture.arguments,args,sizeof(fixture.arguments));
    InterlockedIncrement(&fixture.requestSequence);TrainerFrame();
    Check(fixture.responseSequence==fixture.requestSequence,"actual TrainerFrame acknowledges request");
}
void SelectionAndOwnership() {
    for(unsigned mode=1;mode<=3;++mode)for(uint16_t prior:{uint16_t(0),uint16_t(0x8000),uint16_t(0x7E),uint16_t(0xFFFF)}) {
        Setup(prior);BYTE expected[0x1000];memcpy(expected,reinterpret_cast<void*>(g_base+barRva),sizeof(expected));
        if(prior&1) {
            Check(Manual(mode).code&&cc::lease.state==cc::Idle&&!memcmp(expected,reinterpret_cast<void*>(g_base+barRva),sizeof(expected)),"already restricted command is rejected without owning or clearing its bit");
            continue;
        }
        const uint16_t changed=prior|1;memcpy(expected+Row(mode)+44-barRva,&changed,2);
        Check(!Manual(mode).code,"each manual mode acquires");
        Check(!memcmp(expected,reinterpret_cast<void*>(g_base+barRva),sizeof(expected)),"only selected root WORD44 bit0 changes");
        Check(!cc::effective,"acquire ACK alone does not claim observed effectiveness");Snapshot();
        Check(fixture.values[501]==mode && fixture.values[502]==1 && fixture.values[503]==1 && fixture.values[504]==0 && fixture.values[505]==0 && fixture.values[508]==1 && fixture.values[509]==0,"manual snapshot has exact selection source and effective observation");
        Check(!Manual(mode).code,"same manual mode is idempotent");
        Check(!Manual(0).code && cc::lease.state==cc::Idle && Mask(mode)==prior,"manual off preserves original bits");
    }
    Setup(0x8000);Check(!Manual(1).code&&!Manual(2).code,"manual choice can change");
    Check(Mask(1)==0x8000&&Mask(2)==0x8001&&Mask(3)==0x8000&&Mask(5)==0x8000,"manual change leaves exactly one root restricted");
    Mask(3)|=1;Check(Manual(3).code&&cc::lease.mode==cc::Magic&&Mask(2)==0x8001&&Mask(3)==0x8001,"switch to an already restricted root preserves the previous manual choice and foreign bit");
    Check(Owned().code && !Manual(0).code,"Twitch cannot steal manual choice");
    Check(!Owned().code && Owned(1,1,owner+1).code,"one Twitch owner admitted");
    Check(Manual(0).code&&Manual(2).code&&cc::lease.owner==owner,"manual off and switch do not take over Twitch lease");
    Check(Owned(1,2).code&&cc::lease.mode==cc::Attack,"same Twitch owner cannot silently change modes");
    Check(!Owned().code,"same owner same selection is idempotent");Snapshot();
    Check(fixture.values[504]==uint32_t(owner&UINT32_MAX)&&fixture.values[505]==uint32_t(owner>>32)&&fixture.values[506]==uint32_t(cc::bridge)&&fixture.values[507]==uint32_t(cc::bridge>>32),"wire identity halves preserve all64 bits");
    Check(!Owned(0,1,owner+1).code&&!Owned(0,2).code&&cc::lease.owner==owner,"foreign token and wrong mode releases preserve owner");
    Check(Owned(0,1,owner,cc::bridge+1).code&&cc::lease.owner==owner,"foreign bridge release rejected");
    Check(!Owned(0).code&&!Owned(0).code&&cc::lease.state==cc::Idle,"owned release is idempotent");
}
void ObservationAndAdmission() {
    Setup();Check(!Owned().code,"observation fixture acquired");
    for(int form=1;form<=6;++form) {
        scene.form=form;Snapshot();
        Check(cc::lease.state==cc::Active&&fixture.values[508]==0&&fixture.values[509]==6&&Mask(1)==1,"Drive form retains ownership but is neither restricted nor effective");
        Check((Mask(1)&(1u<<form))==0,"no Drive-form bit is introduced");
    }
    scene.form=0;Snapshot();Check(fixture.values[508]==1,"base form resumes observed effectiveness");
    scene.controllable=false;Snapshot();Check(cc::lease.state==cc::Active&&fixture.values[508]==0&&fixture.values[509]==4,"menu/input gap pauses effectiveness only");
    scene.controllable=true;scene.role=player_role::Mickey;Snapshot();Check(fixture.values[508]==0&&cc::lease.state==cc::Idle&&Mask(1)==0,"switch to Mickey ends ownership and removes the global bit");
    scene.role=player_role::Sora;Check(!Owned().code,"new explicit base-Sora acquisition after ended lease");
    scene.role=player_role::Sora;scene.known=false;Snapshot();Check(fixture.values[508]==0&&fixture.values[509]==4,"unknown scene never claims effectiveness");
    for(auto role:{player_role::Roxas,player_role::Mickey,player_role::Other}) {
        Setup(0x8000);Check(!Owned().code,"unsupported-player cleanup fixture acquired");
        scene.role=role;scene.known=role!=player_role::Other;Snapshot();
        Check(cc::lease.state==cc::Idle&&fixture.values[501]==0&&fixture.values[504]==0&&fixture.values[508]==0&&Mask(1)==0x8000,"recognized unsupported actor ends ownership even when another gameplay check is unknown");
        scene.role=player_role::Sora;scene.known=true;Snapshot();
        Check(cc::lease.state==cc::Idle&&Mask(1)==0x8000,"returning to Sora never reacquires a terminated challenge");
        Setup(0x8000);Check(!Owned().code,"unsupported-player readonly fixture acquired");
        DWORD old=0,unused=0;Check(VirtualProtect(reinterpret_cast<void*>(g_base+tableRva),4096,PAGE_READONLY,&old)!=FALSE,"private role-change table readonly");
        scene.role=role;Snapshot();
        Check(cc::lease.state==cc::CleanupPending&&fixture.values[502]==2&&fixture.values[508]==0&&Mask(1)==0x8001,"unsupported actor retains only pending cleanup while table is readonly");
        Check(VirtualProtect(reinterpret_cast<void*>(g_base+tableRva),4096,old,&unused)!=FALSE,"private role-change table writable again");
        CommandChallengeTick(Context());Check(cc::lease.state==cc::Idle&&Mask(1)==0x8000,"next update removes only the owned bit after role-change cleanup recovers");
    }
    for(unsigned gate=0;gate<9;++gate) {
        Setup();
        switch(gate) {
        case 0:scene.form=1;break;case 1:scene.role=player_role::Roxas;break;
        case 2:scene.controllable=false;break;case 3:scene.known=false;break;
        case 4:fixture.hostHeartbeat=fakeNow-5001;break;case 5:++g_gameThread;break;
        case 6:drive_features::queue.phase=drive_features::WaitingForBase;break;
        case 7:rl::lease.state=1;break;case 8:cc::testScene=nullptr;break;
        }
        Check(Manual(1).code&&cc::lease.state==cc::Idle&&Mask(1)==0,"readiness and pending Drive gates reject without writing");
    }
    Setup();cc::testEvidenceReady=false;CommandChallengeCapabilities();Snapshot();
    Check((fixture.supportedCapabilities[501/64]&(uint64_t(1)<<(501%64)))==0&&Manual(1).code,"unadmitted evidence exposes no production capability or acquisition");
    Setup();cc::bridge=0;cc::randomAttempted=false;cc::testRandom=false;Snapshot();
    Check(fixture.values[506]==0&&fixture.values[507]==0&&fixture.values[509]==11&&Manual(1).code,"nonce failure closes admission");
}
void BindingAndCleanup() {
    for(unsigned mutation=0;mutation<10;++mutation) {
        Setup();
        switch(mutation) {
        case 0:At<int>(tableRva+4)=0;break;case 1:At<int>(tableRva+4)=5;break;
        case 2:At<uint16_t>(Row(2))=1;break;case 3:At<uint16_t>(Row(1)+2)=2;break;
        case 4:At<unsigned>(barRva-12)=0;break;case 5:At<uint32_t>(barRva+8)=0;break;
        case 6:At<unsigned>(barRva+28)=8+4*48-1;break;case 7:At<uintptr_t>(0x2A161E8)=0;break;
        case 8:At<uint16_t>(Row(1))=0;break;case 9:At<uintptr_t>(0x2AE5E50)=g_base+0x10000;break;
        }
        Check(Manual(1).code&&Mask(1)==0,"malformed or rebound command binding rejected");
    }
    for(const auto& p:cc::kPins) {Setup();At<BYTE>(p.rva)^=1;Check(Manual(1).code&&Mask(1)==0,"each complete menu shortcut body is pinned");}
    for(unsigned i=0;i<_countof(cc::kVtableRvas);++i) {Setup();At<uintptr_t>(0x5C4C68+8*i)^=8;Check(Manual(1).code&&Mask(1)==0,"relocated vtable pointer is pinned");}
    for(unsigned field:{12u,44u}) {
        Setup();Check(!Owned().code,"foreign change fixture acquired");At<uint16_t>(Row(1)+field)^=0x8000;
        BYTE row[48];memcpy(row,reinterpret_cast<void*>(g_base+Row(1)),48);Snapshot();CommandChallengeReset(Context());
        Check(cc::lease.state==cc::Idle&&cc::reason==cc::ForeignChange&&!memcmp(row,reinterpret_cast<void*>(g_base+Row(1)),48),"foreign row or mask change is never overwritten");
    }
    Setup();Check(!Owned().code,"changed table fixture acquired");
    memcpy(reinterpret_cast<void*>(g_base+tableRva+0x400),reinterpret_cast<void*>(g_base+tableRva),200);
    At<uintptr_t>(0x2A161E8)=g_base+tableRva+0x400;At<uint32_t>(barRva+24)=Encode(g_base+tableRva+0x400);
    At<uint16_t>(Row(1)+0x400+44)=0x4000;CommandChallengeReset(Context());
    Check(cc::lease.state==cc::Idle&&Mask(1)==1&&At<uint16_t>(Row(1)+0x400+44)==0x4000,"table replacement never restores through either retained or new row");
    Setup();Check(!Owned().code,"missing binding fixture acquired");At<uintptr_t>(0x2A161E8)=0;
    CommandChallengeReset(Context());Check(cc::lease.state==cc::CleanupPending,"missing current binding preserves pending owner");
    At<uintptr_t>(0x2A161E8)=g_base+tableRva;fixture.hostHeartbeat=0;CommandChallengeTick(Context());
    Check(cc::lease.state==cc::Idle&&Mask(1)==0,"cleanup recovers without a fresh host");
    Setup();Check(!Owned().code,"changed code fixture acquired");At<BYTE>(cc::kPins[0].rva)^=1;Snapshot();
    Check(cc::lease.state==cc::CleanupPending&&!cc::effective&&cc::reason==cc::CodeMismatch,"changed native code stops effectiveness");
    CommandChallengeTick(Context());Check(cc::lease.state==cc::Idle&&Mask(1)==0,"owned data cleanup remains possible after code mismatch");
}
void WireAndCadence() {
    Setup();double args[8]={1};Wire(1501,args);
    Check(fixture.resultCode==0&&fixture.values[501]==1&&fixture.values[508]==1,"actual manual wire publishes acquired effective state");
    const unsigned scans=cc::testScans;const LONG seq=fixture.snapshotSequence;
    for(unsigned i=0;i<20;++i) {++fakeNow;fixture.hostHeartbeat=fakeNow;TrainerFrame();}
    Check(fixture.snapshotSequence==seq&&cc::testScans==scans,"between publications no table or control scans are added");
    fakeNow+=100;fixture.hostHeartbeat=fakeNow;TrainerFrame();
    Check(cc::testScans==scans+1,"one active binding check per publication");
    ZeroMemory(args,sizeof(args));Wire(1114,args);Check(Mask(1)==0&&cc::lease.state==cc::Idle,"global reset releases manual challenge");
    const unsigned idleScans=cc::testScans;
    for(unsigned i=0;i<4;++i) {fakeNow+=100;fixture.hostHeartbeat=fakeNow;TrainerFrame();}
    Check(cc::testScans==idleScans,"idle publications do not scan command table");
    args[0]=1;args[1]=3;args[2]=uint32_t(owner&UINT32_MAX);args[3]=uint32_t(owner>>32);args[4]=uint32_t(cc::bridge);args[5]=uint32_t(cc::bridge>>32);
    Wire(1502,args);Check(fixture.resultCode==0&&fixture.values[501]==3&&fixture.values[503]==2,"actual owned wire remains distinct from manual selection");
    DWORD old=0,unused=0;Check(VirtualProtect(reinterpret_cast<void*>(g_base+tableRva),4096,PAGE_READONLY,&old)!=FALSE,"private table made readonly");
    fixture.hostHeartbeat=0;At<BYTE>(kSceneReadyRva)=0;TrainerFrame();
    Check(g_hostExpired&&cc::lease.state==cc::CleanupPending&&fixture.values[502]==2&&fixture.values[508]==0&&Mask(3)==1,"expired actual frame retains readonly cleanup without player");
    Check(VirtualProtect(reinterpret_cast<void*>(g_base+tableRva),4096,old,&unused)!=FALSE,"private table made writable again");
    TrainerFrame();Check(cc::lease.state==cc::Idle&&Mask(3)==0,"later expired frame retries and completes cleanup");
    Setup();Check(!Owned().code,"failure cleanup acquired");BestEffortTrainerFailureReset();
    Check(cc::lease.state==cc::Idle&&Mask(1)==0,"production failure reset reaches command cleanup");
}
void BadArgumentsAndCoexistence() {
    Setup();for(double bad:{-1.,4.,0.5,std::numeric_limits<double>::infinity(),std::numeric_limits<double>::quiet_NaN()}) {
        double args[8]={bad};Check(Call(501,args).code&&Mask(1)==0,"manual selector must be exact finite0..3");
    }
    for(unsigned index=0;index<8;++index) {
        double args[8]={1,1,double(uint32_t(owner&UINT32_MAX)),double(uint32_t(owner>>32)),double(uint32_t(cc::bridge)),double(uint32_t(cc::bridge>>32))};
        args[index]=index==0?2:index==1?0:index<6?4294967296.:1;
        Check(Call(502,args).code&&Mask(1)==0,"owned operation mode halves and tail are validated");
    }
    double empty[8]{};Check(Call(502,empty).code&&Call(501,nullptr).code,"zero owned identity and missing arguments rejected");
    for(unsigned slot=503;slot<=509;++slot)Check(Call(slot,empty).code,"diagnostic slots cannot write");
    Setup();Check(!Owned().code,"coexistence challenge acquired");rl::Binding revert{};Check(rl::ReadBinding(revert),"unchanged Revert reader still resolves root5");
    rl::bridge=0x1234;rl::bridgeBase=g_base;rl::randomAttempted=true;rl::lease={1,0x55,revert,0x7E,0x7E};Mask(5)=0x7E;
    CommandChallengeReset(Context());Check(Mask(1)==0&&Mask(5)==0x7E&&rl::lease.state==1,"challenge cleanup leaves Revert lease untouched");
    rl::Cleanup(Context());Check(Mask(5)==0,"Revert cleanup remains independently correct");
}
}
int main() {
    g_base=reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr,kImageSize,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE));
    if(!g_base)return 2;
    SelectionAndOwnership();ObservationAndAdmission();BindingAndCleanup();WireAndCadence();BadArgumentsAndCoexistence();
    printf("Command challenge tests: %u checks, %u failures. Private memory only; no game code called.\n",checks,failures);
    VirtualFree(reinterpret_cast<void*>(g_base),0,MEM_RELEASE);return failures?1:0;
}
