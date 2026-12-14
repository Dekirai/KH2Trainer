#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
namespace { DWORD fakeNow=100000;DWORD WINAPI TestNow(){return fakeNow;} }
#define GetTickCount TestNow
#define KH2DEV_PAYLOAD_TESTS
#define KH2_COMBAT_EXPANSION_TESTS
#include "../../src/KH2Trainer.Bridge/TrainerBridge.cpp"
#include "../../src/KH2Trainer.Bridge/CombatExpansionFeatures.inl"
#undef GetTickCount
namespace {
namespace ce=combat_expansion;
SharedState shared{};gameplay_state::State state{};
unsigned checks=0,failures=0,submits=0,originals=0;bool accept=true,nativeInput=false;
constexpr uintptr_t playerRva=0x210000,enemyRva=0x212000,allyRva=0x214000,attackRva=0x216000;
constexpr uintptr_t barRva=0x2A30000,cmdRva=barRva+0x100,itemRva=barRva+0x800;
constexpr uintptr_t controllerRva=0x2A10620;
const unsigned ids[]={1,82,89,447,620,700};
void Check(bool ok,const char* message){++checks;if(!ok){++failures;printf("FAIL %s\n",message);}}
uint32_t Encode(uintptr_t p){if(!p)return 0;const uintptr_t region=p&~uintptr_t(0x1ffffff);
    for(unsigned i=1;i<64;++i){auto& cell=At<uintptr_t>(0x2B0D720+8*i);if(!cell||cell==region){cell=region;return 0x80000000u|(i<<25)|uint32_t(p&0x1ffffff);}}abort();}
gameplay_state::State Scene(const TrainerContext&){return state;}
uintptr_t Row(unsigned id){for(unsigned i=0;i<_countof(ids);++i)if(ids[i]==id)return g_base+cmdRva+8+48*i;abort();}
uintptr_t __fastcall Original(uintptr_t controller){++originals;if(nativeInput)ce::Field<uint16_t>(controller,8)=1;return 123;}
bool __fastcall Submit(uintptr_t controller,uintptr_t row,void* aux){++submits;Check(aux!=nullptr,"native admission always receives context storage");if(accept)ce::Field<uint16_t>(controller,8)=ce::Field<uint16_t>(row,0);return accept;}
void __fastcall AttackOriginal(uintptr_t,uintptr_t){}
void Actor(uintptr_t rva,unsigned pool,unsigned character,unsigned flags){
    const uintptr_t actor=g_base+rva,status=g_base+0x2A17290+632*pool;
    ce::Field<uintptr_t>(actor,1472)=status;ce::Field<unsigned>(actor,1736)=flags;
    ce::Field<int>(status,0)=ce::Field<int>(status,4)=100;ce::Field<unsigned>(status,608)=character;
    ce::Field<int>(status,612)=11+pool;ce::Field<uint32_t>(status,616)=Encode(actor);
    ce::Field<uint32_t>(actor,8)=Encode(g_base+rva+0x1800);ce::Field<int>(actor,1244)=1;
}
void Entry(uintptr_t entry,unsigned id,unsigned status=0){ce::Field<uint16_t>(entry,2)=uint16_t(id);ce::Field<BYTE>(entry,5)=BYTE(status);}
TrainerContext Context(){return MakeTrainerContext();}
void Setup(){
    ZeroMemory(reinterpret_cast<void*>(g_base),kImageSize);ZeroMemory(&shared,sizeof(shared));
    g_shared=&shared;g_gameThread=GetCurrentThreadId();g_disabled=0;fakeNow=100000;shared.hostHeartbeat=fakeNow;
    ce::pending={};ce::receipt={};ce::commandHookBase=ce::attackHookBase=0;ce::testScans=ce::testContactVisits=0;
    ce::testScene=Scene;ce::testCommand=Original;ce::testSubmit=Submit;ce::testAttack=AttackOriginal;
    submits=originals=0;accept=true;nativeInput=false;
    state={};state.known=state.controllable=true;state.role=player_role::Sora;state.form=0;
    At<BYTE>(kSceneReadyRva)=1;At<uintptr_t>(kItemTableRva)=g_base+itemRva;
    At<uintptr_t>(kGameSchedulerRva)=g_base+0x200000;At<int>(0x716884)=1;At<uintptr_t>(0x9BA920)=g_base+0x201000;
    Actor(playerRva,0,1,0x1000080);Actor(enemyRva,1,2,0x12);Actor(allyRva,2,2,0x80);
    At<uintptr_t>(0x2A105D0)=g_base+playerRva;At<uintptr_t>(0x2A171C8)=g_base+playerRva;
    At<uint32_t>(playerRva+2704)=Encode(g_base+enemyRva);At<uint32_t>(enemyRva+2704)=Encode(g_base+allyRva);
    At<uintptr_t>(playerRva+3536)=At<uintptr_t>(playerRva+3520)=g_base+controllerRva;
    At<uintptr_t>(controllerRva)=g_base+0x5C4C68;At<uintptr_t>(controllerRva+2784)=At<uintptr_t>(controllerRva+3128)=g_base+playerRva;
    At<uintptr_t>(playerRva+3528)=g_base+combat::LockRva;At<uintptr_t>(combat::LockRva+56)=g_base+playerRva;
    At<int>(combat::LockRva)=2;At<uint32_t>(combat::LockRva+4)=Encode(g_base+enemyRva);
    At<uintptr_t>(0x2A239B0)=g_base+allyRva;At<int>(enemyRva+3076)=1;
    At<uintptr_t>(0x2AE5E50)=g_base+barRva;At<uintptr_t>(0x2A161E8)=g_base+cmdRva;At<uintptr_t>(0x2A25370)=g_base+itemRva;
    At<unsigned>(barRva-16)=0x1000;At<unsigned>(barRva-12)=0x23234141;At<unsigned>(barRva-8)=1;
    At<unsigned>(barRva)=0x01524142;At<int>(barRva+4)=2;At<uint32_t>(barRva+8)=Encode(g_base+barRva);
    At<uint16_t>(barRva+16)=At<uint16_t>(barRva+32)=2;
    At<unsigned>(barRva+20)=0x00646D63;At<unsigned>(barRva+36)=0x6D657469;
    At<uint32_t>(barRva+24)=Encode(g_base+cmdRva);At<unsigned>(barRva+28)=8+48*_countof(ids);
    At<uint32_t>(barRva+40)=Encode(g_base+itemRva);At<unsigned>(barRva+44)=8+24*4;
    At<int>(cmdRva+4)=_countof(ids);At<int>(itemRva+4)=4;
    for(unsigned id:ids){ce::Field<uint16_t>(Row(id),0)=uint16_t(id);ce::Field<uint16_t>(Row(id),2)=1;ce::Field<signed char>(Row(id),6)=-1;}
    for(unsigned i=0;i<4;++i){const unsigned items[]={26,27,31,29};At<uint16_t>(itemRva+8+24*i)=uint16_t(items[i]);At<uint16_t>(itemRva+8+24*i+18)=uint16_t(i);}
    for(unsigned kind:{7u,9u}){const uintptr_t menu=g_base+controllerRva+40+128*kind;ce::Field<unsigned>(menu,0)=kind;ce::Field<uintptr_t>(menu,8)=g_base+controllerRva;ce::Field<int>(menu,16)=1;Entry(menu+20,kind==7?447:82);}
    for(const auto& p:ce::kPins)memcpy(reinterpret_cast<void*>(g_base+p.rva),p.bytes,p.size);
    const uint16_t formItems[]={0,26,27,563,31,29};memcpy(reinterpret_cast<void*>(g_base+0x5C5D08),formItems,sizeof(formItems));
    At<uintptr_t>(ce::CommandSlot)=g_base+0x3F2470;At<uintptr_t>(ce::AttackSlot)=g_base+0x40F610;At<uintptr_t>(0x5CE6C0)=g_base+0x40F4C0;
    Check(Context().player==g_base+playerRva,"fixture is a valid bridge context");
}
TrainerResult Call(unsigned slot,unsigned choice=0,unsigned nonce=0,unsigned timeout=0){double a[8]={double(choice),double(nonce),double(timeout)};TrainerResult r{};Check(CombatExpansionHandle(Context(),slot,a,r),"combat slot routed");return r;}
TrainerResult Cancel(unsigned nonce,unsigned serial){double a[8]={double(nonce),double(serial)};TrainerResult r{};CombatExpansionHandle(Context(),565,a,r);return r;}
void Commands(){
    Setup();Check(ce::CodeReady(),"all original pins match private fixture");
    Check(!Call(560,1,123).code&&ce::pending.kind==ce::Summon,"summon queues once");
    Check(Call(561).code&&ce::receipt.nonce==123&&ce::receipt.serial==1,"busy rejection preserves owner receipt");
    nativeInput=true;Check(ce::CommandFrame(g_base+controllerRva)==123&&submits==0&&originals==1,"native player input wins; original called once");
    nativeInput=false;At<uint16_t>(controllerRva+8)=0;ce::CommandFrame(g_base+controllerRva);
    Check(submits==1&&originals==2&&ce::receipt.outcome==ce::Submitted&&ce::receipt.command==447,"named summon submits through native admission");
    CombatExpansionTick(Context());Check(!ce::commandHookBase&&At<uintptr_t>(ce::CommandSlot)==g_base+0x3F2470,"terminal request removes owned callback");
    Setup();Entry(g_base+controllerRva+1192+20,82,5);Check(!Call(561,1).code,"temporarily unavailable limit waits");ce::CommandFrame(g_base+controllerRva);Check(submits==0,"native disabled party limit is not submitted");
    Entry(g_base+controllerRva+1192+20,82,0);ce::CommandFrame(g_base+controllerRva);Check(submits==1&&ce::receipt.command==82,"fresh available party limit submits");
    Setup();accept=false;Call(560);ce::CommandFrame(g_base+controllerRva);Check(submits==1&&ce::receipt.outcome==ce::Rejected&&ce::receipt.reason==ce::NativeRefused,"native rejection is terminal and never retried");ce::CommandFrame(g_base+controllerRva);Check(submits==1,"no retry after rejected admission");
    Setup();ce::Field<uint16_t>(Row(447),2)=89;ce::Field<uint16_t>(Row(89),2)=447;Call(560);ce::CommandFrame(g_base+controllerRva);Check(submits==0,"cyclic native aliases never reach lookup/admission");
    Setup();ce::Field<uint16_t>(Row(1),44)=1;Call(560);ce::CommandFrame(g_base+controllerRva);Check(submits==0,"root command challenge restrictions are honored");
    Setup();Entry(g_base+controllerRva+936+20,89);Call(560,2);ce::CommandFrame(g_base+controllerRva);Check(submits==0,"Genie with no eligible form does not enter divide-by-zero path");At<BYTE>(0x9A98B0+13696)=1;ce::CommandFrame(g_base+controllerRva);Check(submits==1&&ce::receipt.command==89,"Genie is allowed with validated unlocked form");
    Setup();Entry(g_base+controllerRva+2880,700);At<uint32_t>(controllerRva+2888)=Encode(g_base+0x218000);At<uint32_t>(0x218000)=Encode(g_base+allyRva);Call(562);ce::CommandFrame(g_base+controllerRva);Check(submits==0,"non-enemy reaction context rejected");At<uint32_t>(0x218000)=Encode(g_base+enemyRva);ce::CommandFrame(g_base+controllerRva);Check(submits==1&&(At<BYTE>(controllerRva+12)&0x10),"offered combat reaction preserves native accepted-action flag");
}
void Ownership(){
    Setup();Call(560,0,400);Cancel(401,0);Check(ce::pending.kind!=0,"foreign nonce cannot cancel pending request");Cancel(400,2);Check(ce::pending.kind!=0,"wrong exact serial cannot cancel");Cancel(400,0);Check(!ce::pending.kind&&!ce::commandHookBase&&ce::receipt.outcome==ce::Cancelled,"nonce-only Twitch cancellation handles an unknown ACK");
    Setup();Call(560);Check(Cancel(0,0).code&&ce::pending.kind,"manual cancellation requires exact serial");Cancel(0,1);Check(!ce::pending.kind,"matching manual serial cancels");
    Setup();Call(560,0,0,1);fakeNow+=1000;shared.hostHeartbeat=fakeNow;CombatExpansionTick(Context());Check(ce::receipt.outcome==ce::Expired&&!ce::commandHookBase,"deadline releases callback");
    Setup();fakeNow=0xffffff00;shared.hostHeartbeat=fakeNow;Call(560,0,0,1);fakeNow+=1000;shared.hostHeartbeat=fakeNow;CombatExpansionTick(Context());Check(ce::receipt.outcome==ce::Expired,"deadline handles DWORD rollover");
    Setup();Call(560);At<int>(0x2A17290+612)++;ce::CommandFrame(g_base+controllerRva);Check(submits==0&&ce::receipt.outcome==ce::SceneChanged,"status pool reuse cancels before native command");
    Setup();Call(560);At<BYTE>(0x717008)++;CombatExpansionTick(Context());Check(ce::receipt.outcome==ce::SceneChanged,"room identity change cancels");
    Setup();Call(560);shared.hostHeartbeat=0;CombatExpansionTick(Context());Check(ce::receipt.outcome==ce::Cancelled&&!ce::commandHookBase,"lost host stops pending work");
    Setup();Call(560);At<uintptr_t>(ce::CommandSlot)=g_base+0x123456;CombatExpansionReset(Context());Check(At<uintptr_t>(ce::CommandSlot)==g_base+0x123456,"cleanup preserves a foreign replacement callback");
    Setup();for(unsigned i=0;i<1000;++i)CombatExpansionTick(Context());Check(ce::testScans==0,"idle frame maintenance never scans contact lists");
    for(const auto& pin:ce::kPins){Setup();At<BYTE>(pin.rva+pin.size-1)^=1;Check(Call(560).code&&!ce::pending.kind,"each pin includes its final byte in admission");}
}
void Targets(){
    Setup();At<unsigned>(enemyRva+3384)=0x12345;Check(!Call(563).code&&ce::receipt.outcome==ce::Submitted,"eligible mode1 enemy redirects to current ally");Check(At<unsigned>(enemyRva+3392)==Encode(g_base+allyRva)&&At<unsigned>(enemyRva+3384)==0x12345,"distraction changes fallback without changing kill attribution");
    Setup();At<int>(enemyRva+3076)=2;Check(Call(563).code,"forced-player script targeting is not advertised as redirectable");
    Setup();At<uintptr_t>(0x2A16370+8)=g_base+playerRva;Check(Call(563).code,"nonempty manager blocks fallback unless native flags force fallback");At<unsigned>(enemyRva+288)=0x800;Check(!Call(563).code,"native forced-fallback flag admits redirect");
    Setup();const uintptr_t object=g_base+attackRva;At<BYTE>(0x2A24B58)=1;At<uintptr_t>(0x2A24B40)=At<uintptr_t>(0x2A24B48)=object;
    At<uintptr_t>(attackRva)=g_base+0x5CE6C0;At<uint32_t>(attackRva+12)=At<uint32_t>(attackRva+16)=Encode(g_base+enemyRva);
    At<uintptr_t>(attackRva+720)=g_base+enemyRva+3104;At<uintptr_t>(enemyRva+3104)=object;At<unsigned>(enemyRva+1464)=1;
    Check(ce::AttackCandidates(Context())==1&&!Call(564,0,500).code,"verified current enemy attack queues");
    const uintptr_t manager=At<uintptr_t>(0x716868),task=g_base+0x219000;ce::Field<uintptr_t>(manager,32)=task;
    ce::Field<uintptr_t>(task,88)=manager;ce::Field<uintptr_t>(task,0)=g_base+0x3CFF40;ce::Field<unsigned>(task,96)=1;ce::Field<int>(task,100)=21000;
    Check(!ce::BeforeAttack(object,g_base+0x3D0004),"foreign attack-update callsite cannot retire object");
    At<uintptr_t>(enemyRva+3104)=g_base+attackRva+0x1000;Check(!ce::BeforeAttack(object,g_base+0x3D0005),"owner-cell reuse blocks destructor");At<uintptr_t>(enemyRva+3104)=object;
    At<int>(0x2A17290+632+612)++;Check(!ce::BeforeAttack(object,g_base+0x3D0005)&&ce::receipt.outcome==ce::SceneChanged,"target generation change cannot cancel another enemy generation");
    Call(564,0,501);Check(ce::BeforeAttack(object,g_base+0x3D0005)&&ce::receipt.outcome==ce::Submitted,"exact native consumer context allows one native retirement branch");
    Check(!ce::BeforeAttack(object,g_base+0x3D0005),"one-shot retirement cannot fire twice");
    CombatExpansionTick(Context());Check(!ce::attackHookBase,"retirement hook removed after completion");
    At<uint32_t>(attackRva+196)=Encode(object);Check(ce::AttackCandidates(Context())==0,"cyclic contact list fails closed");
}
void ContactPublication(){
    Setup();
    // Even an unrelated malformed contact list must remain untouched when the
    // locked enemy owns no attack objects. Exercise the actual snapshot route.
    At<BYTE>(0x2A24B58)=1;At<uintptr_t>(0x2A24B40)=At<uintptr_t>(0x2A24B48)=1;
    for(unsigned i=0;i<10;++i)CombatExpansionSnapshot(Context());
    Check(!ce::testScans&&!ce::testContactVisits,"idle snapshots skip the global contact list when all eight attack cells are empty");
    constexpr uintptr_t chainRva=0x220000;constexpr unsigned size=2048,stride=736;
    Setup();At<BYTE>(0x2A24B58)=1;
    const uintptr_t first=g_base+chainRva,last=first+(size-1)*stride;
    At<uintptr_t>(0x2A24B40)=first;At<uintptr_t>(0x2A24B48)=last;
    for(unsigned i=0;i<size;++i)ce::Field<uint32_t>(first+i*stride,196)=i+1<size?Encode(first+(i+1)*stride):0;
    const uintptr_t owner=g_base+enemyRva+3104+7*16;
    ce::Field<uintptr_t>(last,0)=g_base+0x5CE6C0;ce::Field<uint32_t>(last,12)=ce::Field<uint32_t>(last,16)=Encode(g_base+enemyRva);
    ce::Field<uintptr_t>(last,720)=owner;ce::Field<uintptr_t>(owner,0)=last;At<unsigned>(enemyRva+1464)=1;
    Check(ce::AttackCandidates(Context())==1&&ce::testScans==1&&ce::testContactVisits==size,
        "last owner cell and last contact are found with one bounded linear pass through a full list");
    ce::Contacts contacts{};ce::testContactVisits=0;
    ce::Field<uint32_t>(last,196)=Encode(first+1000*stride);
    Check(!ce::ReadContacts(contacts)&&ce::testContactVisits<=size,"long cycle with an acyclic prefix is rejected within the fixed traversal budget");
    ce::Field<uint32_t>(first+2*stride,196)=Encode(first+stride);ce::testContactVisits=0;
    Check(!ce::ReadContacts(contacts)&&ce::testContactVisits<10,"short non-head cycle is detected before exhausting the list limit");
    ce::Field<uint32_t>(first,196)=Encode(first);ce::testContactVisits=0;
    Check(!ce::ReadContacts(contacts)&&ce::testContactVisits==1,"self-cycle is rejected on its first repeated link");
    ce::Field<uint32_t>(first,196)=0;At<uintptr_t>(0x2A24B48)=last;
    Check(!ce::ReadContacts(contacts),"acyclic list with inconsistent tail is rejected");
    At<uintptr_t>(0x2A24B48)=first;
    Check(ce::ReadContacts(contacts)&&contacts.count==1,"single contact with consistent tail remains valid");
    At<uintptr_t>(0x2A24B40)=0;
    Check(!ce::ReadContacts(contacts),"empty list with a stale tail is rejected");
    At<uintptr_t>(0x2A24B48)=0;
    Check(ce::ReadContacts(contacts)&&contacts.count==0,"genuinely empty native list remains valid");
    // One more validly mapped node must fail the capacity check without being
    // dereferenced or silently accepted as a truncated list.
    At<uintptr_t>(0x2A24B40)=first;At<uintptr_t>(0x2A24B48)=first+size*stride;
    for(unsigned i=0;i<=size;++i)ce::Field<uint32_t>(first+i*stride,196)=i<size?Encode(first+(i+1)*stride):0;
    ce::testContactVisits=0;
    Check(!ce::ReadContacts(contacts)&&ce::testContactVisits==size,"oversized list is rejected without visiting the out-of-budget node");
}
void MalformedPackedContact(){
    Setup();const uintptr_t object=g_base+attackRva;At<BYTE>(0x2A24B58)=1;
    At<uintptr_t>(0x2A24B40)=At<uintptr_t>(0x2A24B48)=object;
    At<uintptr_t>(attackRva)=g_base+0x5CE6C0;At<uint32_t>(attackRva+12)=At<uint32_t>(attackRva+16)=Encode(g_base+enemyRva);
    At<uintptr_t>(attackRva+720)=g_base+enemyRva+3104;At<uintptr_t>(enemyRva+3104)=object;At<unsigned>(enemyRva+1464)=1;
    Check(ce::AttackCandidates(Context())==1,"packed-link fixture starts with one genuinely eligible owned attack");
    for(uint32_t packed:{0x80000000u,0xFE000000u}){
        const unsigned region=(packed&0x7fffffffu)>>25;At<uintptr_t>(0x2B0D720+8*region)=0;
        At<uint32_t>(attackRva+196)=packed;ce::Contacts contacts{};
        Check(packed&&DecodePacked(packed)==0,"actual bridge decoder exposes nonzero packed link with zero region and offset");
        Check(!ce::ReadContacts(contacts)&&ce::AttackCandidates(Context())==0,
            "malformed nonzero terminal link rejects even a tail-matching candidate before alias checks");
        Check(Call(564).code&&!ce::pending.kind,"incomplete packed contact list cannot queue native retirement");
    }
    At<uint32_t>(attackRva+196)=0;Check(ce::AttackCandidates(Context())==1,"genuine zero packed terminator remains supported after malformed-link rejection");
}
}
int main(){g_base=reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr,kImageSize,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));if(!g_base)return 2;Commands();Ownership();Targets();ContactPublication();MalformedPackedContact();printf("CombatExpansionTests: %u checks, %u failures\n",checks,failures);VirtualFree(reinterpret_cast<void*>(g_base),0,MEM_RELEASE);return failures?1:0;}
