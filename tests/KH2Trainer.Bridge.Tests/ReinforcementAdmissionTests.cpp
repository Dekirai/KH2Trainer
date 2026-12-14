#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define KH2DEV_PAYLOAD_TESTS
#define KH2_SCRIPT_EXPANSION_TESTS
#define KH2_REINFORCEMENT_ADMISSION_TESTS
#include <algorithm>
#include <iterator>
#include "../../src/KH2Trainer.Bridge/TrainerBridge.cpp"

namespace {
namespace r=reinforcement;
unsigned checks=0,failures=0;
SharedState shared{};HANDLE semaphore=nullptr,fileSemaphore=nullptr,mutex=nullptr;
constexpr uintptr_t Player=0x10000,Enemy=0x20000,ObjectTable=0x30000,ModelBar=0x40000,ScriptBytes=0x50000;
constexpr uintptr_t SoundBar=0x60000,MsetBar=0x200000,Params=0x80000,System=0x90000,Level=0xA0000;
constexpr uintptr_t Cache=0xB0000,Scheduler=0xC0000,FileManager=0xD0000,Wrapper=0xD2000;
constexpr uintptr_t FieldHeap=0x1000000,Vm=0x1200000,Work=0x1210000,Stack=0x1220000,Temp=0x1230000;
constexpr uintptr_t PlayerStatus=0x2A17290,EnemyStatus=0x2A17290+632;
void Check(bool okay,const char* label){++checks;if(!okay){++failures;printf("FAIL %s\n",label);}}
uint32_t Enc(uintptr_t p){const uintptr_t region=p&~uintptr_t(0x1FFFFFF);
    for(unsigned i=1;i<64;++i){auto& e=At<uintptr_t>(0x2B0D720+8*i);if(!e||e==region){e=region;return 0x80000000u|(i<<25)|uint32_t(p&0x1FFFFFF);}}
    abort();}
TrainerContext Context(){TrainerContext c{};c.base=g_base;c.player=g_base+Player;c.status=g_base+PlayerStatus;c.sceneReady=true;return c;}
void Heap(uintptr_t heap,uintptr_t end){
    r::Field<uintptr_t>(heap)=g_base+0x5B2BB0;r::Field<uintptr_t>(heap,64)=heap+128;r::Field<uintptr_t>(heap,72)=end;
    r::Field<uintptr_t>(heap,96)=end;r::Field<unsigned>(heap,112)=32;r::Field<uintptr_t>(heap,120)=heap;
}
uintptr_t Block(uintptr_t heap,SIZE_T size){
    const uintptr_t h=heap+128;const SIZE_T extent=((size+15)&~SIZE_T(15))+48;
    r::Field<uintptr_t>(heap,96)=h;r::Field<uintptr_t>(heap,80)=extent;r::Field<uintptr_t>(heap,88)=h;
    r::Field<uintptr_t>(h)=r::Field<uintptr_t>(heap,72);r::Field<uintptr_t>(h,8)=heap+96;
    r::Field<unsigned>(h,16)=static_cast<unsigned>(extent);r::Field<uintptr_t>(h,24)=heap;
    r::Field<uint64_t>(h,extent-16)=0xDEADBEEFDEADBEEFULL;r::Field<uint64_t>(h,extent-8)=0x0123456787654321ULL;
    return h+32;
}
char* __fastcall LocaleUS(uintptr_t object,char* output){sprintf_s(output,128,"obj/%s.a.us",reinterpret_cast<const char*>(object+8));return output;}
char* __fastcall LocaleSelected(uintptr_t object,char* output){sprintf_s(output,128,"obj/%s.a.gr",reinterpret_cast<const char*>(object+8));return output;}
char* __fastcall LocaleWrong(uintptr_t,char* output){strcpy_s(output,128,"obj/not-this-model.a.us");return output;}
const r::Model& Setup(unsigned id=301){
    ZeroMemory(reinterpret_cast<void*>(g_base),kImageSize);ZeroMemory(&shared,sizeof(shared));
    g_shared=&shared;g_gameThread=GetCurrentThreadId();g_disabled=0;script_expansion::testNow=100000;shared.hostHeartbeat=100000;
    script_expansion::testControllable=true;r::testNativePath=LocaleUS;r::testPathCalls=0;
    for(const auto& p:r::admission_pins::Spawn)memcpy(reinterpret_cast<void*>(g_base+p.rva),p.bytes,p.size);
    for(const auto& p:r::admission_pins::Retire)memcpy(reinterpret_cast<void*>(g_base+p.rva),p.bytes,p.size);
    for(const auto& p:r::expansion_pins::Code)memcpy(reinterpret_cast<void*>(g_base+p.rva),p.bytes,p.size);
    At<uintptr_t>(r::Descriptor)=g_base+r::Vtable;
    At<uintptr_t>(r::Vtable+8)=g_base+0x419AE0;At<uintptr_t>(r::Vtable+56)=g_base+0x419B40;
    At<uintptr_t>(r::Vtable+64)=g_base+0x419B90;At<uintptr_t>(r::Vtable+72)=g_base+0x419BA0;
    At<uintptr_t>(r::Vtable+32)=g_base+0x419B10;
    At<uintptr_t>(0x5B2BB8)=g_base+0x19C2B0;At<uintptr_t>(0x5B2BC0)=g_base+0x19C470;
    At<BYTE>(0x9BA8D0)=1;At<int>(0x716884)=1;At<uintptr_t>(0x716868)=g_base+Scheduler;
    At<uintptr_t>(0x2A105D0)=g_base+Player;At<unsigned>(Player+1736)=0x80;At<uintptr_t>(Player+1472)=g_base+PlayerStatus;
    At<int>(PlayerStatus)=At<int>(PlayerStatus+4)=100;At<int>(PlayerStatus+612)=1;At<unsigned>(PlayerStatus+616)=Enc(g_base+Player);
    At<uintptr_t>(Player+3528)=g_base+combat::LockRva;At<uintptr_t>(combat::LockRva+56)=g_base+Player;
    At<int>(combat::LockRva)=2;At<unsigned>(combat::LockRva+4)=Enc(g_base+Enemy);
    At<uintptr_t>(0x2A171C8)=g_base+Player;At<unsigned>(Player+2704)=Enc(g_base+Enemy);
    const auto& m=*r::ModelFor(id);At<int>(ObjectTable+4)=1;memcpy(reinterpret_cast<void*>(g_base+ObjectTable+8),m.object,96);
    At<uintptr_t>(0x2A25030)=g_base+ObjectTable;At<unsigned>(Enemy)=Enc(g_base+r::Descriptor);
    At<unsigned>(Enemy+4)=Enc(g_base+Enemy);At<unsigned>(Enemy+8)=Enc(g_base+ObjectTable+8);
    At<unsigned>(Enemy+1736)=0x12;At<unsigned>(Enemy+2488)=0x81;At<uintptr_t>(Enemy+1472)=g_base+EnemyStatus;
    At<int>(EnemyStatus)=At<int>(EnemyStatus+4)=100;At<int>(EnemyStatus+612)=1;At<unsigned>(EnemyStatus+616)=Enc(g_base+Enemy);
    At<unsigned>(EnemyStatus+624)=Enc(g_base+Params+8);At<int>(0x2A23950)=78;
    for(unsigned i=0;i<78;++i)At<unsigned>(0x2A23810+4*i)=i+2;
    At<uintptr_t>(0x2AE57C0)=g_base+Params;At<int>(Params+4)=1;At<uint16_t>(Params+8)=static_cast<uint16_t>(m.param);
    At<uintptr_t>(0x2AE5760)=g_base+System;At<uintptr_t>(0x2AE5978)=g_base+Level;At<uintptr_t>(0x2AE5980)=g_base+Level;
    At<r::Vector>(Enemy+1648)={200,100,300,1};At<float>(Enemy+1676)=1;
    At<uintptr_t>(Enemy+2336)=g_base+ModelBar;At<uintptr_t>(Enemy+2344)=g_base+SoundBar;At<uintptr_t>(Enemy+2352)=g_base+MsetBar;
    At<unsigned>(ModelBar)=0x01524142;At<int>(ModelBar+4)=1;At<uint16_t>(ModelBar+16)=3;
    At<unsigned>(ModelBar+24)=Enc(g_base+ScriptBytes);At<unsigned>(ModelBar+28)=static_cast<unsigned>(m.scriptSize);
    memcpy(reinterpret_cast<void*>(g_base+ScriptBytes),m.script,m.scriptSize);
    if(const auto* resource=r::ExpansionResource(id)){
        At<uintptr_t>(Enemy+344)=g_base+MsetBar;At<uintptr_t>(Enemy+360)=g_base+Enemy;
        At<unsigned>(MsetBar)=0x01524142;At<unsigned>(MsetBar+4)=resource->count;At<unsigned>(MsetBar+8)=Enc(g_base+MsetBar);
        for(const auto& motion:r::expansion_pins::Motions)if(motion.model==id){
            const uintptr_t row=MsetBar+16+16*motion.ordinal,inner=MsetBar+motion.entry[2];
            memcpy(reinterpret_cast<void*>(g_base+row),motion.entry,16);At<unsigned>(row+8)=Enc(g_base+inner);
            At<unsigned>(inner)=0x01524142;At<unsigned>(inner+4)=2;At<unsigned>(inner+8)=Enc(g_base+inner);
            memcpy(reinterpret_cast<void*>(g_base+inner+16),motion.motionEntry,16);
            memcpy(reinterpret_cast<void*>(g_base+inner+32),motion.triggerEntry,16);
            const uintptr_t payload=inner+motion.motionEntry[2];At<unsigned>(inner+24)=Enc(g_base+payload);
            At<unsigned>(inner+40)=motion.triggerEntry[3]?Enc(g_base+inner+motion.triggerEntry[2]):0;
            At<uintptr_t>(payload)=g_base+(motion.kind?0x5B4A38:0x5B4958);At<uintptr_t>(payload+8)=g_base+payload+144;
            memcpy(reinterpret_cast<void*>(g_base+payload+144),motion.payload,motion.payloadSize);
            if(motion.triggerEntry[3])memcpy(reinterpret_cast<void*>(g_base+inner+motion.triggerEntry[2]),motion.trigger,motion.triggerEntry[3]);
        }
    }
    At<uintptr_t>(0x29F33C8)=g_base+Cache;r::ResourcePaths paths{};Check(r::Paths(m,paths),"base locale paths");
    for(unsigned i=0;i<3;++i){const uintptr_t row=Cache+128*i;
        At<BYTE>(row+1)=3;At<uint16_t>(row+2)=1;strcpy_s(reinterpret_cast<char*>(g_base+row+4),68,paths.names[i]);
        At<int>(row+72)=100+i;At<uintptr_t>(row+88)=At<uintptr_t>(Enemy+2336+8*i);
        if(i<2)At<unsigned>(row+112)=Enc(g_base+row+128);}
    At<float>(0x2A0F7DC)=100;At<float>(0x2A0F830)=20;
    const uintptr_t vmHeap=g_base+0x8CC5B0;Heap(vmHeap,g_base+0x8EC5B0);const uintptr_t manager=Block(vmHeap,72);
    r::Field<uintptr_t>(manager)=g_base+0x5B13E8;r::Field<uintptr_t>(manager,8)=vmHeap;
    At<uintptr_t>(0x9BA888)=At<uintptr_t>(0x2A250A0)=manager;At<uintptr_t>(0x5B13F0)=g_base+0x14F740;
    Heap(g_base+FieldHeap,g_base+FieldHeap+0x100000);At<uintptr_t>(0x9BA920)=g_base+FieldHeap;
    At<uintptr_t>(0xAC0FD8)=g_base+Wrapper;At<HANDLE>(Wrapper+8)=semaphore;At<HANDLE>(0x8BAFC0)=mutex;
    return m;
}
void VmSetup(const r::Model& m){
    At<uintptr_t>(Enemy+1456)=g_base+Vm;At<uintptr_t>(Vm)=g_base+ScriptBytes;At<uintptr_t>(Vm+96)=g_base+Enemy;
    At<uintptr_t>(Vm+88)=g_base+Work;At<uintptr_t>(Vm+32)=g_base+Work+16;
    const unsigned wrapper=r::WrapperOffset(m.id);
    At<int>(Work)=1;At<unsigned>(Work+20+wrapper)=Enc(g_base+Enemy);
    At<uintptr_t>(Vm+40)=g_base+Stack;At<uintptr_t>(Vm+48)=g_base+Temp;
    At<uintptr_t>(Enemy+1176)=g_base+Work+16+wrapper;At<uintptr_t>(Enemy+1184)=g_base+Work+16+m.motionOffset;
    At<unsigned>(Enemy+1464)=1;
    // A script header name is a valid in-script string for independent shape
    // checks; script execution/model evidence establishes the real action names.
    for(unsigned i=0;i<m.actions;++i)At<unsigned>(Work+16+m.motionOffset+32*i)=Enc(g_base+ScriptBytes);
}
void PositiveAndHints(){
    for(unsigned id:{301u,303u,302u,1u}){const auto& m=Setup(id);r::Proposal p{};
        Check(r::Candidate(Context(),p,false),"cheap candidate accepts each supported ordinary model");
        Check(r::Candidate(Context(),p,true),"full candidate admits loaded original model with real cache/pool/heap shapes");
        Check(p.objectId==id&&p.param==g_base+Params+8&&p.script==g_base+ScriptBytes,"proposal contains verified identities");
        VmSetup(m);Check(r::Initialized(g_base+Enemy,p),"VM work actor/table offsets and action counts initialize both models");
        Check(r::AliveBinding(g_base+Enemy,p),"lightweight active binding preserves both supported model identities");
        At<unsigned>(Work+16+m.motionOffset+32*m.actions)=Enc(g_base+ScriptBytes);
        Check(!r::Initialized(g_base+Enemy,p)&&r::AliveBinding(g_base+Enemy,p),"later legitimate action registration does not cancel the active reinforcement");
        At<unsigned>(Work+16+m.motionOffset+32*m.actions)=0;
        Check(r::RetirementReady(g_base+Enemy,p.object,p.param),"fresh initialized enemy admits ordinary retirement");
        At<unsigned>(Work+20+r::WrapperOffset(id))=Enc(g_base+Player);Check(!r::Initialized(g_base+Enemy,p),"foreign work actor rejected");At<unsigned>(Work+20+r::WrapperOffset(id))=Enc(g_base+Enemy);
        At<unsigned>(Work+16+m.motionOffset)=0;Check(!r::Initialized(g_base+Enemy,p),"missing registered action rejects initialized receipt");
        Check(r::AliveBinding(g_base+Enemy,p),"poll binding does not repeat full registered action traversal");
    }
    Setup();r::Proposal p{};At<uintptr_t>(0x29F33C8)=1;At<uintptr_t>(0x9BA888)=1;At<unsigned>(ModelBar+24)=0;
    Check(r::Candidate(Context(),p,false)&&r::testPathCalls==0,"readiness hint never walks resources/heap or invokes native paths");
    Check(!r::Candidate(Context(),p,true),"full admission rejects the same missing resources");
    Setup();script_expansion::testControllable=false;
    Check(r::Candidate(Context(),p,false)&&!r::Candidate(Context(),p,true),"snapshot hint does not invoke the full gameplay-role/list scan; command still requires it");
    Setup();At<unsigned>(Enemy+2488)=1;Check(!r::Candidate(Context(),p,false),"uninitialized source not eligible");
    Setup();At<int>(combat::LockRva)=1;Check(!r::Candidate(Context(),p,false),"automatic lock does not authorize spawning");
}
void ExpansionCases(){
    for(unsigned id:{302u,1u}){
        const auto& m=Setup(id);r::Proposal p{};Check(r::Candidate(Context(),p,true),"new original default model has full positive admission");VmSetup(m);
        Check(!r::ExpandedAppearance(g_base+Enemy,p),"Event0 alone cannot confirm a new-model appearance");
        const auto& motion=*std::find_if(std::begin(r::expansion_pins::Motions),std::end(r::expansion_pins::Motions),[&](const auto& x){return x.model==id&&x.ordinal==(id==302?162u:44u);});
        const uintptr_t child=g_base+0x1240000,inner=g_base+MsetBar+motion.entry[2];
        At<uintptr_t>(Enemy+1200)=child;At<uintptr_t>(Enemy+1192)=g_base+Work+16+m.motionOffset;
        r::Field<uintptr_t>(child)=g_base+ScriptBytes;r::Field<uintptr_t>(child,96)=g_base+Enemy;
        r::Field<uintptr_t>(child,88)=g_base+Work;r::Field<uintptr_t>(child,32)=g_base+Work+16;r::Field<unsigned>(child,56)=1;
        At<int>(Enemy+384)=At<int>(Enemy+388)=motion.ordinal;At<int>(Enemy+392)=-1;At<unsigned>(Enemy+396)=1;
        At<float>(Enemy+408)=30;At<float>(Enemy+412)=1;At<uintptr_t>(Enemy+368)=inner+motion.motionEntry[2];
        At<uintptr_t>(Enemy+376)=motion.triggerEntry[3]?inner+motion.triggerEntry[2]:0;
        Check(r::ExpandedAppearance(g_base+Enemy,p),"matching native child and selected constructor-fixed motion confirm appearance");
        r::Field<uintptr_t>(child,96)=g_base+Player;Check(!r::ExpandedAppearance(g_base+Enemy,p),"foreign child owner rejects appearance");r::Field<uintptr_t>(child,96)=g_base+Enemy;
        r::Field<uintptr_t>(child,88)+=16;Check(!r::ExpandedAppearance(g_base+Enemy,p),"foreign child work block rejected");r::Field<uintptr_t>(child,88)-=16;
        r::Field<uintptr_t>(child,32)+=16;Check(!r::ExpandedAppearance(g_base+Enemy,p),"wrong child work cursor rejected");r::Field<uintptr_t>(child,32)-=16;
        r::Field<unsigned>(child,56)=3;Check(!r::ExpandedAppearance(g_base+Enemy,p),"ended child cannot confirm appearance");r::Field<unsigned>(child,56)=1;
        At<uintptr_t>(Enemy+2544)=g_base+Params;Check(!r::ExpandedDefaults(g_base+Enemy)&&!r::ExpandedAppearance(g_base+Enemy,p),"external appearance binding is not silently copied");At<uintptr_t>(Enemy+2544)=0;
        At<unsigned>(Enemy+2552)=1;Check(!r::ExpandedDefaults(g_base+Enemy),"parameterized variant rejects default-factory contract");At<unsigned>(Enemy+2552)=0;
        At<unsigned>(Enemy+2556)=1;Check(!r::ExpandedDefaults(g_base+Enemy),"wait-after-appear parameter is rejected");At<unsigned>(Enemy+2556)=0;
        At<float>(Enemy+408)=NAN;Check(!r::ExpandedAppearance(g_base+Enemy,p),"nonfinite selected motion duration rejected");At<float>(Enemy+408)=30;
        r::Field<BYTE>(inner+motion.motionEntry[2]+144,120)^=1;
        if(motion.triggerEntry[3]){
            r::Field<BYTE>(inner+motion.triggerEntry[2])^=1;Check(!r::ExpandedResources(p)&&!r::ExpandedAppearance(g_base+Enemy,p),"modified original motion trigger rejects admission and receipt");r::Field<BYTE>(inner+motion.triggerEntry[2])^=1;
        }else{
            r::Field<unsigned>(inner,40)=0xFE000000u;Check(!r::ExpandedResources(p),"empty trigger requires true packed null rather than malformed segment");r::Field<unsigned>(inner,40)=0;
        }
        Check(!r::ExpandedResources(p)&&!r::ExpandedAppearance(g_base+Enemy,p),"modified loaded motion fails original payload identity");
        r::Field<BYTE>(inner+motion.motionEntry[2]+144,120)^=1;
        r::Field<uintptr_t>(inner+motion.motionEntry[2],8)++;
        Check(!r::ExpandedResources(p),"runtime prefix must point to its exact payload");r::Field<uintptr_t>(inner+motion.motionEntry[2],8)--;
        At<unsigned>(MsetBar+8)=0xFE000000u;Check(!r::ExpandedResources(p),"unmapped packed BAR self identity rejected");At<unsigned>(MsetBar+8)=Enc(g_base+MsetBar);
        At<uintptr_t>(Enemy+352)=g_base+SoundBar;Check(!r::ExpandedResources(p),"motion override is excluded from default appearance admission");At<uintptr_t>(Enemy+352)=0;
        At<unsigned>(Enemy+1696)=Enc(g_base+Player);Check(!r::Candidate(Context(),p,true),"parented source coordinate context rejected");
        Setup(id);At<uintptr_t>(0x29F33C8)=1;At<uintptr_t>(Enemy+344)=1;
        Check(r::Candidate(Context(),p,false),"extra-model hint does not traverse MSET payloads or resource cache");
    }
}
void ResourceCases(){
    const auto& m=Setup();r::Proposal p{};Check(r::Candidate(Context(),p,true),"resource fixture baseline");
    At<BYTE>(Cache+1)=2;Check(!r::Resources(p,m),"resource that is still loading rejected");At<BYTE>(Cache+1)=3;
    At<uint16_t>(Cache+2)=65532;Check(!r::Resources(p,m),"resource reference overflow headroom rejected");At<uint16_t>(Cache+2)=1;
    At<uintptr_t>(Cache+88)=g_base+SoundBar;Check(!r::Resources(p,m),"cache payload must equal held source resource");At<uintptr_t>(Cache+88)=g_base+ModelBar;
    At<unsigned>(Cache+256+112)=Enc(g_base+Cache);Check(!r::Resources(p,m),"resource cache cycle rejected");At<unsigned>(Cache+256+112)=0;
    At<unsigned>(Cache+256+112)=0xFE000000u;Check(!r::Resources(p,m),"nonzero cache link with missing packed segment cannot truncate complete traversal");At<unsigned>(Cache+256+112)=0;
    memset(reinterpret_cast<void*>(g_base+Cache+4),'a',68);Check(!r::Resources(p,m),"unterminated cache name rejected");
    Setup();Check(r::Candidate(Context(),p,true),"script fixture baseline");
    At<BYTE>(ScriptBytes+500)^=1;Check(!r::Candidate(Context(),p,true),"modified live Event0 script rejected before factory");
    At<BYTE>(ScriptBytes+500)^=1;At<unsigned>(ModelBar+28)--;Check(!r::Candidate(Context(),p,true),"BAR length must equal exact original script");
    Setup();At<unsigned>(ModelBar+24)=0;Check(!r::Candidate(Context(),p,true),"null packed BAR payload rejected");
    Setup();At<int>(ModelBar+4)=257;Check(!r::Candidate(Context(),p,true),"BAR count bounded before entry traversal");
    Setup();At<unsigned>(ObjectTable+8+72)=1;Check(!r::Candidate(Context(),p,true),"object resource flags must match original allowlist");
}
void PoolAndHeaps(){
    const auto& m=Setup();Check(r::StatusReserve(),"native STATUS pool baseline");
    At<int>(0x2A23950)=3;Check(!r::StatusReserve(),"STATUS capacity reserve enforced");At<int>(0x2A23950)=78;
    At<int>(0x2A23810+4)=2;Check(!r::StatusReserve(),"duplicate STATUS free index rejected");At<int>(0x2A23810+4)=3;
    At<int>(0x2A23810)=80;Check(!r::StatusReserve(),"STATUS free index out of range rejected");
    Setup();uintptr_t param=0;Check(r::Parameter(m.param,param),"exact enemy parameter exists");
    At<uint16_t>(Params+8)=69;Check(!r::Parameter(m.param,param),"native fallback parameter cannot silently substitute");
    Setup();At<uint16_t>(Params+10)=1000;Check(!r::Parameter(m.param,param),"level table index bounded");
    Setup();Check(r::HeapCapacity(m),"static manager and field heaps have admitted capacity");
    Check(WaitForSingleObject(semaphore,0)==WAIT_OBJECT_0,"capacity probe releases allocator semaphore");
    Check(!r::HeapCapacity(m),"busy allocator semaphore is rejected without waiting");ReleaseSemaphore(semaphore,1,nullptr);
    const uintptr_t vmHeap=g_base+0x8CC5B0,h=vmHeap+128;
    r::Field<uintptr_t>(h)=h;Check(!r::HeapCapacity(m),"heap cyclic/malformed next link rejected");
    Setup();r::Field<uintptr_t>(h,8)=0;Check(!r::HeapCapacity(m),"heap back link validated");
    Setup();r::Field<uint64_t>(h,112)=0;Check(!r::HeapCapacity(m),"allocator trailer validated");
    Setup();r::Field<uintptr_t>(vmHeap,80)++;Check(!r::HeapCapacity(m),"allocator accounting matches actual list");
    Setup();r::Field<uintptr_t>(vmHeap,88)=g_base+Player;Check(!r::HeapCapacity(m),"cached predecessor must belong to list");
    Setup();At<uintptr_t>(0x2A250A0)=g_base+FileManager;Check(!r::HeapCapacity(m),"VM manager alias must be the known static owner");
    Setup();At<uintptr_t>(FieldHeap+72)=g_base+FieldHeap+0x10000;At<uintptr_t>(FieldHeap+96)=g_base+FieldHeap+0x10000;
    Check(!r::HeapCapacity(m),"insufficient contiguous field heap capacity rejected");
}
void FileSetup(){
    At<unsigned>(0x716750)=3;At<uintptr_t>(0x8EC5D0)=g_base+0xE0000;strcpy_s(reinterpret_cast<char*>(g_base+0xE0000),8,"gr");
    At<uintptr_t>(0x79CFC0)=g_base+FileManager;At<HANDLE>(FileManager+24)=fileSemaphore;At<int>(0x79CFD8)=1;
}
void LocalesAndMutex(){
    const auto& m=Setup();r::ResourcePaths paths{};FileSetup();
    Check(r::Paths(m,paths)&&!strcmp(paths.names[1],"obj/M_EX010.a.us")&&paths.count==3,"German text locale uses native US bank fallback without requiring nonexistent locale cache");
    r::testNativePath=LocaleSelected;Check(r::Paths(m,paths)&&!strcmp(paths.names[1],"obj/M_EX010.a.gr"),"native available localized bank is preserved");
    r::testNativePath=LocaleWrong;Check(!r::Paths(m,paths),"native path must belong to selected model and allowed locale branches");
    r::testNativePath=LocaleUS;At<int>(0x79CFD8)=0;const unsigned calls=r::testPathCalls;
    Check(!r::Paths(m,paths)&&r::testPathCalls==calls,"uninitialized package search cannot enter native wait loop");
    At<int>(0x79CFD8)=17;Check(!r::Paths(m,paths),"package table count bounded");At<int>(0x79CFD8)=1;
    WaitForSingleObject(fileSemaphore,0);Check(!r::Paths(m,paths),"busy file lookup rejected by nonblocking probe");ReleaseSemaphore(fileSemaphore,1,nullptr);
    At<uintptr_t>(0x79CFE0)=1;Check(!r::Paths(m,paths),"invalid package receiver rejected");
    Setup();HANDLE lock=r::MutexLock();Check(lock==mutex,"native index1 mutex acquired nonblocking");
    HANDLE recursive=r::MutexLock();Check(recursive==mutex,"same-thread native mutex ownership is recursive");r::MutexUnlock(recursive);r::MutexUnlock(lock);
    At<HANDLE>(0x8BAFC0)=INVALID_HANDLE_VALUE;Check(!r::MutexLock(),"invalid engine mutex rejected");
}
void RetirementCases(){
    const auto& m=Setup();r::Proposal p{};Check(r::Candidate(Context(),p,true),"retirement baseline candidate");VmSetup(m);
    At<unsigned>(Enemy+3380)=Enc(g_base+FileManager);Check(!r::RetirementReady(g_base+Enemy,p.object,p.param),"unknown extra handle waits for native completion");At<unsigned>(Enemy+3380)=0;
    At<unsigned>(Enemy+344+364)=1;Check(!r::RetirementReady(g_base+Enemy,p.object,p.param),"owned cancellation waits for outstanding native sound handle");At<unsigned>(Enemy+344+364)=0;
    At<uintptr_t>(Enemy+344+520)=g_base+0x419AE0;Check(!r::RetirementReady(g_base+Enemy,p.object,p.param),"foreign cleanup callback is never invoked by trainer");At<uintptr_t>(Enemy+344+520)=0;
    At<uintptr_t>(Enemy+3104)=1;Check(!r::RetirementReady(g_base+Enemy,p.object,p.param),"invalid attack owner cell rejected");At<uintptr_t>(Enemy+3104)=0;
    At<unsigned>(Enemy+1464)=0;Check(!r::RetirementReady(g_base+Enemy,p.object,p.param),"VM live reference cannot underflow on stop");At<unsigned>(Enemy+1464)=1;
    At<unsigned>(Enemy+2488)|=4;Check(!r::RetirementReady(g_base+Enemy,p.object,p.param),"dead enemy rewards remain native-owned");
    Setup();VmSetup(m);At<uintptr_t>(Enemy+344+504)=g_base+0xE1000;At<unsigned>(0xE1000+68)=Enc(g_base+0xE1000);
    Check(!r::RetirementReady(g_base+Enemy,g_base+ObjectTable+8,g_base+Params+8),"cyclic motion cleanup list rejected");
    At<unsigned>(0xE1000+68)=0xFE000000u;
    Check(!r::RetirementReady(g_base+Enemy,g_base+ObjectTable+8,g_base+Params+8),"unmapped nonzero motion link cannot fake list completion");
}
}
int main(){
    g_base=reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr,kImageSize,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
    semaphore=CreateSemaphoreW(nullptr,1,1,nullptr);fileSemaphore=CreateSemaphoreW(nullptr,1,1,nullptr);mutex=CreateMutexW(nullptr,FALSE,nullptr);
    if(!g_base||!semaphore||!fileSemaphore||!mutex)return 2;
    PositiveAndHints();ResourceCases();PoolAndHeaps();LocalesAndMutex();RetirementCases();ExpansionCases();
    CloseHandle(mutex);CloseHandle(fileSemaphore);CloseHandle(semaphore);VirtualFree(reinterpret_cast<void*>(g_base),0,MEM_RELEASE);
    printf("Reinforcement admission: %u checks, %u failures\n",checks,failures);return failures?1:0;
}
