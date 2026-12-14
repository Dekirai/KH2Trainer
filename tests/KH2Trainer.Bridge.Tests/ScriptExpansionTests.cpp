#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define KH2_SCRIPT_EXPANSION_TESTS
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include <limits>
#include <initializer_list>
#include <intrin.h>
namespace {
uintptr_t g_base=0;DWORD g_gameThread=0;volatile LONG g_disabled=0;
struct TrainerContext {uintptr_t base,player,status;bool sceneReady;};
struct TrainerResult {LONG code;const wchar_t* text;};
struct Shared {DWORD hostHeartbeat;double values[1024];uint64_t valid[16],supported[16];} shared{};
Shared* g_shared=&shared;
template<class T>T& At(uintptr_t rva) {return *reinterpret_cast<T*>(g_base+rva);}
bool Readable(const void* p,SIZE_T n) {
    uintptr_t pos=reinterpret_cast<uintptr_t>(p);if(!pos || n>UINTPTR_MAX-pos)return false;
    const uintptr_t end=pos+n;
    while(pos<end) {
        MEMORY_BASIC_INFORMATION info{};
        if(!VirtualQuery(reinterpret_cast<void*>(pos),&info,sizeof(info)) || info.State!=MEM_COMMIT ||
           (info.Protect&(PAGE_NOACCESS|PAGE_GUARD)))return false;
        const DWORD prot=info.Protect&0xff;
        if(prot!=PAGE_READONLY && prot!=PAGE_READWRITE && prot!=PAGE_WRITECOPY &&
           prot!=PAGE_EXECUTE_READ && prot!=PAGE_EXECUTE_READWRITE && prot!=PAGE_EXECUTE_WRITECOPY)return false;
        const uintptr_t next=reinterpret_cast<uintptr_t>(info.BaseAddress)+info.RegionSize;
        if(next<=pos)return false;pos=next;
    }return true;
}
bool Writable(const void* p,SIZE_T n) {
    if(!Readable(p,n))return false;
    uintptr_t pos=reinterpret_cast<uintptr_t>(p),end=pos+n;
    while(pos<end) {
        MEMORY_BASIC_INFORMATION info{};if(!VirtualQuery(reinterpret_cast<void*>(pos),&info,sizeof(info)))return false;
        DWORD prot=info.Protect&0xff;
        if(prot!=PAGE_READWRITE && prot!=PAGE_WRITECOPY && prot!=PAGE_EXECUTE_READWRITE && prot!=PAGE_EXECUTE_WRITECOPY)return false;
        pos=reinterpret_cast<uintptr_t>(info.BaseAddress)+info.RegionSize;
    }return true;
}
uintptr_t DecodePacked(uint32_t p) {return p?g_base+p:0;}
bool IsInteger(double n,double low,double high) {return isfinite(n) && floor(n)==n && n>=low && n<=high;}
void SnapshotValue(unsigned s,double v) {shared.values[s]=v;shared.valid[s/64]|=uint64_t(1)<<(s%64);}
void SupportCapability(unsigned s) {shared.supported[s/64]|=uint64_t(1)<<(s%64);}
constexpr uintptr_t Player=0x10000,Status=0x15000,Enemy=0x20000,EnemyStatus=0x25000,
    Table=0x30000,Wrapper=0x32000,Vm=0x33000,Name=0x34000,Driver=0x40000,System=0x41000,
    BankNode=0x42000,Pool=0x43000,BankVt=0x44000,Playback1=0x45000,Playback2=0x46000;
TrainerContext MakeTrainerContext() {return {g_base,g_base+Player,g_base+Status,true};}
bool playerReady=true,targetReady=true,targetObserved=true;
namespace combat {
struct Target {uintptr_t actor,status;int mode;bool revenge;};
bool PlayerReady(const TrainerContext& c) {return playerReady&&c.player==g_base+Player&&c.status==g_base+Status;}
bool ObserveTarget(const TrainerContext&,Target& t,bool) {t={g_base+Enemy,g_base+EnemyStatus,2,false};return targetObserved;}
bool GetTarget(const TrainerContext& c,Target& t,bool manual) {return targetReady&&ObserveTarget(c,t,manual);}
}
namespace audio_mix {constexpr uintptr_t DriverVtable=0x61B760;}
#include "../../src/KH2Trainer.Bridge/ScriptExpansionFeatures.inl"
using namespace script_expansion;
unsigned checks=0,failures=0,fadeCalls=0,soundCalls=0,stopCalls=0,queueCalls=0;
unsigned preCalls=0,impulseCalls=0;
bool admitSound=true,admitQueue=true,admitFade=true;
void Check(bool okay,const char* label) {++checks;if(!okay){++failures;printf("FAIL: %s\n",label);}}
TrainerContext Context() {return {g_base,g_base+Player,g_base+Status,true};}
void __fastcall NativeFade(uintptr_t object,int amount,BYTE white) {
    ++fadeCalls;if(!admitFade)return;
    Field<int>(object,264)=1;Field<int>(object,260)=1;Field<BYTE>(object,256)=white;
    Field<float>(object,268)=2.0f*amount;Field<float>(object,272)=128.0f/(2.0f*amount);
    Field<uintptr_t>(object,144)=white?72:68;
}
void __fastcall NativeSound(unsigned number,unsigned id) {
    ++soundCalls;if(!admitSound)return;
    At<uintptr_t>(Playback1)=g_base+PlaybackVtable;
    At<uintptr_t>(Playback1+8)=At<uintptr_t>(0x713470);
    At<int>(Playback1+48)=2;At<unsigned>(Playback1+52)=number;At<unsigned>(Playback1+56)=id;At<uint16_t>(Playback1+62)=2;
    At<uintptr_t>(0x713470)=g_base+Playback1;
    if(!At<uintptr_t>(0x713478))At<uintptr_t>(0x713478)=g_base+Playback1;
    ++At<int>(0x713480);
}
void __fastcall NativeStop(int bank,int number,int id,float gain,unsigned count) {
    ++stopCalls;Check(bank==2&&number==static_cast<int>(sound.number)&&id==static_cast<int>(sound.id)&&gain==-1&&count==0,
        "stop uses exact owned tuple with no broadcast");
    At<uintptr_t>(0x713470)=At<uintptr_t>(Playback1+8);
    if(!At<uintptr_t>(0x713470))At<uintptr_t>(0x713478)=0;
    --At<int>(0x713480);
}
void __fastcall NativeQueue(uintptr_t ctl,const char* name) {
    ++queueCalls;Check(!strcmp(name,"attack"),"replay only passes current registered name");
    if(!admitQueue)return;
    const int index=Field<int>(ctl);
    Field<uintptr_t>(ctl,8+index*16)=g_base+Table;Field<int>(ctl,16+index*16)=0;Field<int>(ctl)=(index+1)%16;
}
intptr_t __fastcall NativePre(uintptr_t,uintptr_t) {++preCalls;return 1234;}
void __fastcall NativeImpulse(uintptr_t actor,const Vector* direction,float strength) {
    ++impulseCalls;const float length=sqrtf(direction->x*direction->x+direction->z*direction->z);
    Field<float>(actor,2648)=direction->x/length;Field<float>(actor,2652)=0;
    Field<float>(actor,2656)=direction->z/length;Field<float>(actor,2660)=strength;
}
void InstallPins(const Pin* pins,size_t n) {for(size_t i=0;i<n;++i)memcpy(reinterpret_cast<void*>(g_base+pins[i].rva),pins[i].bytes,pins[i].count);}
bool initializedLocks=false;
void Ready() {
    if(initializedLocks) {
        DeleteCriticalSection(reinterpret_cast<CRITICAL_SECTION*>(g_base+SoundLock));
        DeleteCriticalSection(reinterpret_cast<CRITICAL_SECTION*>(g_base+BankLock));
    }
    memset(reinterpret_cast<void*>(g_base),0,0x2C00000);memset(&shared,0,sizeof(shared));
    InitializeCriticalSection(reinterpret_cast<CRITICAL_SECTION*>(g_base+SoundLock));
    InitializeCriticalSection(reinterpret_cast<CRITICAL_SECTION*>(g_base+BankLock));initializedLocks=true;
    g_gameThread=GetCurrentThreadId();g_disabled=0;g_shared=&shared;testNow=100000;shared.hostHeartbeat=testNow;
    playerReady=targetReady=targetObserved=testControllable=admitSound=admitQueue=admitFade=true;
    fade={};sound={};action={};fadeReceipt={};soundReceipt={};actionReceipt={};nextSoundId=lastSoundPoll=lastActionPoll=0;
    fadeCalls=soundCalls=stopCalls=queueCalls=0;testFade=NativeFade;testSound=NativeSound;testStop=NativeStop;testQueue=NativeQueue;
    preCalls=impulseCalls=0;testPrePhysics=NativePre;testImpulse=NativeImpulse;testPreCaller=g_base+0x3BFEFE;
    testTargetGeneration=1;testPlayerGeneration=2;testGenerationAvailable=testPinModule=testHookProtect=true;
    testHookMemoryType=MEM_IMAGE;testHookForeignAllocation=false;
    testProtectFailure=-1;testProtectCalls=0;testForeignSwap=false;
    testProtectFailureMask=0;
    impulse={};impulseReceipt={};impulseHookInstalled=impulseHookFault=false;originalPrePhysics=nullptr;
    impulseProtectionPending=false;impulseOriginalProtect=lastImpulseCleanup=0;
    updateDepth=0;updateEpoch=completedUpdateEpoch=0;updateEpochValid=false;
    InstallPins(FadePins,_countof(FadePins));InstallPins(SoundPins,_countof(SoundPins));InstallPins(ActionPins,_countof(ActionPins));
    InstallPins(ImpulsePins,_countof(ImpulsePins));
    At<uintptr_t>(Overlay)=g_base+FadeVtable;
    for(unsigned i=0;i<2;++i)At<uintptr_t>(FadeVtable+8*i)=g_base+FadeVtableTargets[i];
    memcpy(reinterpret_cast<void*>(g_base+FadeVtableTargets[0]),FadeVirtual0,sizeof(FadeVirtual0));
    memcpy(reinterpret_cast<void*>(g_base+FadeVtableTargets[1]),FadeVirtual1,sizeof(FadeVirtual1));
    At<float>(0x717484)=1;At<uintptr_t>(0x716868)=g_base+0x50000;At<uintptr_t>(0x9BA920)=g_base+0x60000;At<BYTE>(0x717008)=2;
    At<uintptr_t>(0x8BBD08)=g_base+System;At<uintptr_t>(0x2B81DE0)=g_base+Driver;At<uintptr_t>(Driver)=g_base+audio_mix::DriverVtable;
    At<uintptr_t>(audio_mix::DriverVtable+144)=g_base+0x093330;
    At<uintptr_t>(PlaybackVtable)=g_base+0x136340;
    At<BYTE>(Driver+52)=1;
    At<uintptr_t>(0x713450)=g_base+BankNode;At<int>(BankNode+72)=2;At<int>(BankNode+76)=0;At<unsigned>(BankNode+80)=1;
    At<uintptr_t>(0x2B812B0)=g_base+Pool;At<uintptr_t>(0x2B812B8)=256;At<uintptr_t>(0x2B81318)=48;
    At<uintptr_t>(Pool+64)=g_base+0x2B81300;At<unsigned>(Pool+32)=1;At<uintptr_t>(Pool)=g_base+BankVt;
    At<uintptr_t>(BankVt+64)=g_base+0xA0380;At<uint16_t>(Pool+152)=40;
    At<uintptr_t>(Enemy+912+272)=g_base+Table;At<uintptr_t>(Enemy+912+280)=g_base+Table;
    At<uintptr_t>(Enemy+912+288)=g_base+Vm+128;At<uintptr_t>(Enemy+912+264)=g_base+Wrapper;
    At<uint32_t>(Wrapper+4)=Enemy;At<uintptr_t>(Enemy+1456)=g_base+Vm;At<uint32_t>(Table)=Name;
    memcpy(reinterpret_cast<void*>(g_base+Name),"attack",7);
    At<uintptr_t>(EnemyDescriptor)=g_base+EnemyVtable;At<uintptr_t>(EnemyPreSlot)=g_base+EnemyPre;
    At<uint32_t>(Enemy)=static_cast<uint32_t>(EnemyDescriptor);At<uint32_t>(Enemy+4)=Enemy;At<uint32_t>(Enemy+8)=0x55000;
    At<BYTE>(0x55004)=4;At<unsigned>(Enemy+2488)=1;At<float>(0x717480)=1;
    At<float>(Enemy+1648)=100;At<uintptr_t>(0xABD448)=g_base+0x58000;
    At<uintptr_t>(Enemy+2560)=g_base+0x56000;At<uintptr_t>(Enemy+2744)=g_base+0x57000;
    At<int>(0x56000)=1;At<uintptr_t>(0x56008)=g_base+Enemy;At<unsigned>(0x56010)=1;
    At<int>(0x57000)=1;At<BYTE>(0x57044)=1;
}
TrainerResult Command(unsigned slot,double number=0) {
    double args[8]={number};TrainerResult r{};Check(ScriptExpansionHandle(Context(),slot,args,r),"command belongs to module");return r;
}
TrainerResult TaggedCommand(unsigned slot,double number,double nonce) {
    double args[8]={number,nonce};if(slot==603)args[0]=nonce;
    TrainerResult r{};Check(ScriptExpansionHandle(Context(),slot,args,r),"tagged command belongs to module");return r;
}
void Advance(unsigned ms,bool heartbeat=true) {testNow+=ms;if(heartbeat)shared.hostHeartbeat=testNow;ScriptExpansionTick(Context());}
void PhysicsFrame(bool consume=true,bool finish=true) {
    ScriptExpansionBeginUpdate();
    Check(PrePhysicsHook(g_base+EnemyDescriptor,g_base+Enemy)==1234,"native pre-physics result preserved");
    if(consume && impulse.stage==2) {
        At<float>(Enemy+1648)+=At<float>(Enemy+2648)*At<float>(Enemy+2660)*At<float>(0x717480);
        memset(reinterpret_cast<void*>(g_base+Enemy+2648),0,16);
    }
    if(finish)ScriptExpansionEndUpdate();ScriptExpansionTick(Context());
}
void CommonBad(unsigned kind) {
    switch(kind) {
    case 0:g_gameThread=0;break;case 1:shared.hostHeartbeat=0;break;case 2:shared.hostHeartbeat=testNow-5001;break;
    case 3:g_disabled=1;break;case 4:playerReady=false;break;case 5:testControllable=false;break;
    }
}
}
int main() {
    g_base=reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr,0x2C00000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));if(!g_base)return 2;
    for(unsigned slot:{600u,601u,602u,603u,631u,632u})for(unsigned kind=0;kind<6;++kind) {
        Ready();CommonBad(kind);Check(Command(slot,15).code!=0,"host/thread/player gates reject");
        Check(!fadeCalls&&!soundCalls&&!queueCalls&&!impulseCalls,"invalid command has no native call");
    }
    for(unsigned slot:{600u,602u,603u}) {
        Ready();Check(TaggedCommand(slot,15,4294967295.0).code==0,"maximum uint32 nonce accepted");
        const auto receipt=slot==600?fadeReceipt:slot==602?soundReceipt:actionReceipt;
        Check(receipt.nonce==0xffffffffu&&receipt.serial==1,"accepted receipt binds exact caller nonce");
        Check(TaggedCommand(slot,15,7).code!=0,"busy tagged command rejected");
        const auto preserved=slot==600?fadeReceipt:slot==602?soundReceipt:actionReceipt;
        Check(preserved.nonce==0xffffffffu&&preserved.serial==1,"rejected command cannot steal existing receipt nonce");
        Ready();Check(TaggedCommand(slot,15,4294967296.0).code==2,"overflow nonce rejected");
        Check(!fadeCalls&&!soundCalls&&!queueCalls,"bad nonce never dispatches native call");
    }
    for(unsigned slot:{600u,601u}) {
        Ready();Check(Command(slot,15).code==0&&fadeCalls==1&&fadeReceipt.serial==1&&fadeReceipt.outcome==Accepted,"native fade accepted exactly once");
        Check(Command(slot,15).code!=0&&fadeCalls==1,"active fade cannot restart");
        At<int>(Overlay+264)=2;At<float>(Overlay+268)=10;Advance(100);Check(fade.active,"matching native fade still observed");
        At<int>(Overlay+264)=0;Advance(100);Check(!fade.active&&fadeReceipt.outcome==Completed,"native idle completes fade receipt");
        for(double invalid:{0.0,91.0,1.5,std::numeric_limits<double>::quiet_NaN()}) {Ready();Check(Command(slot,invalid).code==2&&!fadeCalls,"bad fade arguments rejected");}
        for(unsigned mutation=0;mutation<9;++mutation) {
            Ready();if(mutation==0)At<int>(Overlay+264)=3;
            if(mutation==1)At<BYTE>(Overlay+23)=1;if(mutation==2)At<int>(Overlay+276)=1;
            if(mutation==3)At<BYTE>(0xABB024)=1;if(mutation==4)At<float>(0x717484)=0;
            if(mutation==5)At<float>(0x717484)=7;if(mutation==6)At<uintptr_t>(Overlay)=0;
            if(mutation==7)At<BYTE>(FadePins[0].rva)^=1;if(mutation==8)At<uintptr_t>(FadeVtable+8)=0;
            Check(Command(slot,15).code!=0&&!fadeCalls,"fade cannot override foreign or unsupported renderer");
        }
        Ready();Command(slot,15);At<int>(Overlay+264)=4;Advance(100);Check(!fade.active&&fadeReceipt.outcome==Changed&&At<int>(Overlay+264)==4,"foreign continuation fade preserved");
        Ready();Command(slot,15);At<BYTE>(0x717008)=3;Advance(100);Check(fadeReceipt.outcome==SceneEnded&&At<int>(Overlay+264)==1,"scene transition never writes stale overlay");
        Ready();Command(slot,15);Advance(15001);Check(fadeReceipt.outcome==TimedOut&&At<int>(Overlay+264)==1,"fade timeout observed without cancellation of native owner");
        Ready();Command(slot,15);ScriptExpansionReset(Context());Check(fade.active&&At<int>(Overlay+264)==1,"reset preserves accepted native one-shot");
    }
    Ready();Check(Command(602,39).code==0&&soundCalls==1&&sound.active&&soundReceipt.serial==1,"valid loaded sound admitted");
    Check(Command(602,2).code!=0&&soundCalls==1,"owned sound is exclusive");Advance(2999);Check(!stopCalls,"sound pulse remains before limit");
    Advance(101);Check(!sound.active&&stopCalls==1&&soundReceipt.outcome==Completed,"sound stops after bounded real-time duration");
    Ready();admitSound=false;Check(Command(602,0).code!=0&&!sound.active&&soundReceipt.outcome==Rejected,"native zero result cannot imply sound success");
    for(unsigned mutation=0;mutation<12;++mutation) {
        Ready();if(mutation==0)At<uintptr_t>(BankNode+8)=g_base+BankNode;
        if(mutation==1)At<uintptr_t>(0x713450)=1;if(mutation==2)At<unsigned>(BankNode+80)=0;
        if(mutation==3)At<uintptr_t>(Pool+64)=0;if(mutation==4)At<unsigned>(Pool+32)=2;
        if(mutation==5)At<uintptr_t>(BankVt+64)=0;if(mutation==6)At<uintptr_t>(Driver)=0;
        if(mutation==7)At<int>(0x713480)=1;if(mutation==8)At<uintptr_t>(0x713478)=g_base+Playback1;
        if(mutation==9)nextSoundId=0xFFFFFF;if(mutation==10)At<BYTE>(SoundPins[0].rva)^=1;
        if(mutation==11)At<uintptr_t>(0x2B812B8)=0;
        Check(Command(602,0).code!=0&&!soundCalls,"invalid bank/list/driver/code/id budget rejected");
    }
    Ready();Check(Command(602,40).code!=0&&!soundCalls,"index is strictly below loaded bank count");
    Ready();Command(602,2);Advance(5001,false);Check(stopCalls==1&&!sound.active,"heartbeat expiry cleans exact sound tuple");
    Ready();Command(602,2);At<BYTE>(0x717008)=4;Advance(100);Check(stopCalls==1&&!sound.active,"room change stops owned sound");
    Ready();Command(602,2);Check(Command(614).code==0&&stopCalls==1&&!sound.active,"explicit sound stop exact ownership");
    Ready();Command(602,2);At<uintptr_t>(0x8BBD08)=g_base+System+256;Advance(100);Check(!stopCalls&&!sound.active&&soundReceipt.outcome==SceneEnded,"replacement sound system not touched");
    Ready();Command(602,2);At<uintptr_t>(Playback1+8)=g_base+Playback1;Advance(3100);Check(!stopCalls&&sound.active,"malformed list prevents unsafe stop and retains cleanup lease");
    At<uintptr_t>(Playback1+8)=0;Advance(100);Check(stopCalls==1&&!sound.active,"cleanup retries after list becomes valid");
    Ready();Command(602,2);At<uintptr_t>(Playback1)=g_base+PlaybackVtable+8;Advance(3100);
    Check(!stopCalls&&sound.active,"replaced playback virtual destructor is never invoked");
    At<uintptr_t>(Playback1)=g_base+PlaybackVtable;Advance(100);Check(stopCalls==1&&!sound.active,"typed playback cleanup can retry");
    Ready();Command(602,2);At<uintptr_t>(0x713470)=0;At<uintptr_t>(0x713478)=0;At<int>(0x713480)=0;Advance(100);
    Check(!stopCalls&&!sound.active&&soundReceipt.outcome==Completed,"natural sound completion needs no extra stop");
    Ready();Check(Command(603).code==0&&queueCalls==1&&actionReceipt.serial==1,"current action queued once");
    Check(Command(603).code!=0&&queueCalls==1,"pending replay cannot duplicate");At<int>(Enemy+916)=1;Advance(100);
    Check(!action.active&&actionReceipt.outcome==Completed,"engine read-index observes queue consumption");
    for(unsigned mutation=0;mutation<12;++mutation) {
        Ready();if(mutation==0)targetReady=false;if(mutation==1)At<int>(Enemy+912)=1;
        if(mutation==2)At<int>(Enemy+916)=-1;if(mutation==3)At<unsigned>(Enemy+1212)=1;
        if(mutation==4)At<uintptr_t>(Enemy+1192)=g_base+Table+1;if(mutation==5)At<uintptr_t>(Enemy+1200)=0;
        if(mutation==6)At<uint32_t>(Wrapper+4)=Player;if(mutation==7)At<unsigned>(Vm+56)=2;
        if(mutation==8)memset(reinterpret_cast<void*>(g_base+Name),'a',64);
        if(mutation==9)At<uint32_t>(Table+32)=0xFFFFFFF0;
        if(mutation==10)At<BYTE>(ActionPins[0].rva)^=1;if(mutation==11)At<uintptr_t>(Enemy+1184)=1;
        Check(Command(603).code!=0&&!queueCalls,"invalid replay target/queue/registry/code rejected");
    }
    Ready();admitQueue=false;Check(Command(603).code!=0&&actionReceipt.outcome==Rejected,"non-admitted native queue is rejected");
    Ready();At<uint32_t>(Table+32)=Name;Check(Command(603).code!=0&&!queueCalls,"duplicate registered name cannot redirect replay");
    Ready();Command(603);At<uintptr_t>(Enemy+1184)=g_base+Table+4096;Advance(100);Check(actionReceipt.outcome==Changed,"registry replacement ends observation");
    Ready();Command(603);targetObserved=false;Advance(100);Check(actionReceipt.outcome==SceneEnded,"retired target never dereferenced by pending replay");
    Ready();Command(603);Advance(15001);Check(actionReceipt.outcome==TimedOut&&At<int>(Enemy+912)==1,"queue timeout never removes engine entries");
    Ready();for(unsigned i=0;i<100;++i)Advance(16);Check(!fadeCalls&&!soundCalls&&!stopCalls&&!queueCalls,"idle updates call no game functions");
    ScriptExpansionSnapshot(Context());Check(shared.values[605]==40&&shared.values[604]==1&&shared.values[606]==1,"snapshot exposes validated availability");
    Check(shared.values[615]==0x61747461u&&shared.values[616]==0x6B63u,"snapshot packs the actual action name little endian");
    At<int>(Enemy+912)=2;ScriptExpansionSnapshot(Context());Check(shared.values[606]==0&&shared.values[607]==2,"busy queue remains observable and not replayable");
    ScriptExpansionCapabilities();Check((shared.supported[614/64]&(uint64_t(1)<<(614%64)))!=0,"stop capability exposed");
    for(unsigned slot:{631u,632u}) {
        Ready();Check(TaggedCommand(slot,40,55).code==0&&impulse.stage==1&&impulseReceipt.nonce==55,"owned target impulse queued");
        Check(!impulseCalls&&ImpulseVectorZero(g_base+Enemy),"enqueue makes no actor motion write");
        PhysicsFrame();Check(preCalls==1&&impulseCalls==1&&!impulse.stage&&impulseReceipt.outcome==Completed,"actual typed callback and normal native update complete receipt");
        Check(At<float>(Enemy+1648)==(slot==631?140.0f:60.0f),"push/pull direction follows player-relative horizontal vector");
        Check(At<uintptr_t>(EnemyPreSlot)==g_base+EnemyPre&&!impulseHookInstalled,"terminal request restores native callback slot");
        PhysicsFrame();Check(preCalls==2&&impulseCalls==1,"already dispatched wrapper remains transparent after slot restoration");
    }
    for(unsigned mutation=0;mutation<19;++mutation) {
        Ready();if(mutation==0)At<uint32_t>(Enemy)=0;if(mutation==1)At<uint32_t>(Enemy+4)=Player;
        if(mutation==2)At<BYTE>(0x55004)=3;if(mutation==3)At<unsigned>(Enemy+288)=1;
        if(mutation==4)At<unsigned>(Enemy+292)=0x40;if(mutation==5)At<unsigned>(Enemy+396)=0x40;
        if(mutation==6)At<unsigned>(Enemy+1696)=Player;if(mutation==7)At<unsigned>(Enemy+2488)=0;
        if(mutation==8)At<float>(0x717480)=3;if(mutation==9)At<float>(Enemy+2660)=1;
        if(mutation==10)At<uintptr_t>(0x56008)=g_base+Player;if(mutation==11)At<int>(0x56000)=2;
        if(mutation==12)At<float>(Enemy+1648)=0;if(mutation==13)testGenerationAvailable=false;
        if(mutation==14)testHookMemoryType=MEM_PRIVATE;if(mutation==15)testHookForeignAllocation=true;
        if(mutation==16)testPinModule=false;if(mutation==17)testHookProtect=false;if(mutation==18)At<BYTE>(ImpulsePins[0].rva)^=1;
        Check(Command(631,40).code!=0&&!impulseCalls,"unsupported motion/type/lifetime/hook context rejected");
        Check(At<uintptr_t>(EnemyPreSlot)==g_base+EnemyPre,"rejected request preserves native slot");
    }
    Ready();TaggedCommand(631,40,55);Command(640,0);Check(impulse.stage==1,"manual cancellation cannot stop reward owner");
    Command(640,56);Check(impulse.stage==1,"foreign reward cancellation preserves pending owner");
    Command(640,55);PhysicsFrame();Check(!impulse.stage&&!impulseCalls&&impulseReceipt.outcome==Changed,"matching cancellation prevents future native impulse");
    Ready();Command(631,40);ScriptExpansionReset(Context());PhysicsFrame();Check(!impulseCalls,"reset cancels queued impulse before dispatch");
    Ready();Command(631,40);testPreCaller=g_base+1;PhysicsFrame();Check(!impulseCalls&&impulse.stage==1,"wrong native callsite cannot claim physics boundary");
    Ready();Command(631,40);PrePhysicsHook(g_base+EnemyDescriptor,g_base+Enemy);Check(!impulseCalls,"callback outside original update cannot dispatch");
    Ready();Command(631,40);PhysicsFrame(true,false);Check(impulse.stage==2&&impulseReceipt.outcome==Accepted,"zero vector without completed original update is not completion");
    ScriptExpansionEndUpdate();ScriptExpansionTick(Context());Check(!impulse.stage&&impulseReceipt.outcome==Completed,"matching original update return permits completion");
    Ready();Command(631,40);PhysicsFrame(false);Check(!impulse.stage&&impulseReceipt.outcome==Changed&&At<float>(Enemy+2660)==40,"unconsumed vector is not a success and is not blindly restored");
    Ready();Command(631,40);PhysicsFrame(true,false);ScriptExpansionEndUpdate();shared.hostHeartbeat=0;
    ScriptExpansionReset(Context());Check(!impulse.stage&&impulseReceipt.outcome==Completed,"late disconnect/reset cannot relabel completed native movement as cancelled");
    Ready();Command(631,40);++testTargetGeneration;PhysicsFrame();Check(!impulseCalls&&!impulse.stage,"target address reuse rejected by generation");
    Ready();Command(631,40);++testPlayerGeneration;PhysicsFrame();Check(!impulseCalls&&!impulse.stage,"player address reuse rejected by generation");
    Ready();Command(631,40);shared.hostHeartbeat=0;PhysicsFrame();Check(!impulseCalls&&!impulse.stage,"host loss cancels before callback mutation");
    Ready();Command(631,40);At<BYTE>(0x717008)=9;PhysicsFrame();Check(!impulseCalls&&!impulse.stage,"scene replacement cancels before mutation");
    Ready();Command(631,40);Advance(1501);PhysicsFrame();Check(!impulseCalls&&impulseReceipt.outcome==TimedOut,"queue timeout never dispatches late");
    Ready();Command(631,40);At<uintptr_t>(EnemyPreSlot)=g_base+0x123456;ScriptExpansionReset(Context());
    Check(At<uintptr_t>(EnemyPreSlot)==g_base+0x123456,"reset preserves foreign callback replacement");
    Ready();Command(631,40);testForeignSwap=true;ScriptExpansionReset(Context());
    Check(At<uintptr_t>(EnemyPreSlot)==g_base+0x123456&&!impulse.stage,"cleanup CAS preserves racing foreign callback");
    Ready();testProtectFailure=1;Check(Command(631,40).code!=0&&At<uintptr_t>(EnemyPreSlot)==g_base+EnemyPre,"failed install protection restoration rolls back only own callback");
    Ready();testProtectFailureMask=(uint64_t(1)<<1)|(uint64_t(1)<<2)|(uint64_t(1)<<3);
    Check(Command(631,40).code!=0&&impulseHookInstalled&&!impulse.stage&&At<uintptr_t>(EnemyPreSlot)==reinterpret_cast<uintptr_t>(&PrePhysicsHook),
        "failed page restore and failed rollback retain actual published hook ownership");
    Advance(500);Check(impulseHookInstalled&&At<uintptr_t>(EnemyPreSlot)==reinterpret_cast<uintptr_t>(&PrePhysicsHook),"repeated cleanup protection failure retains pending hook");
    Advance(500);Check(!impulseHookInstalled&&!impulseProtectionPending&&At<uintptr_t>(EnemyPreSlot)==g_base+EnemyPre,"later cleanup restores both callback and protection after multiple failures");
    Ready();Command(631,40);testHookProtect=false;ScriptExpansionReset(Context());
    Check(impulseHookFault&&!impulse.stage,"failed hook cleanup leaves an inert faulted wrapper");
    testHookProtect=true;Check(UninstallImpulseHook()&&At<uintptr_t>(EnemyPreSlot)==g_base+EnemyPre,"inert cleanup retries safely");
    Ready();Command(631,40);ScriptExpansionBeginUpdate();ScriptExpansionBeginUpdate();
    PrePhysicsHook(g_base+EnemyDescriptor,g_base+Enemy);ScriptExpansionEndUpdate();ScriptExpansionEndUpdate();ScriptExpansionTick(Context());
    Check(!impulseCalls&&impulse.stage==1,"nested original update cannot produce false consumer receipt");
    Ready();g_gameThread=0;ScriptExpansionBeginUpdate();ScriptExpansionEndUpdate();Check(updateDepth==0,"uninitialized update boundary is harmless");
    printf("ScriptExpansionTests: %u checks, %u failures\n",checks,failures);
    DeleteCriticalSection(reinterpret_cast<CRITICAL_SECTION*>(g_base+SoundLock));DeleteCriticalSection(reinterpret_cast<CRITICAL_SECTION*>(g_base+BankLock));
    VirtualFree(reinterpret_cast<void*>(g_base),0,MEM_RELEASE);return failures?1:0;
}
