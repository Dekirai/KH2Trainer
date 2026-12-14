// Tune an already running Bank8 laser controller. Never create or advance it.
#pragma once
#include "GummiInputRouter.h"
#include "LaserBarragePins.inl"
#include "MechanicsAttackTableSupport.inl"
namespace laser_barrage {
using script_expansion::Field;using script_expansion::Range;using script_expansion::WRange;
constexpr uintptr_t Global=0x2B59250,PaceSite=0x538548,FreeSite=0x5386CF;
enum State:unsigned{Idle,Pending,Active,Cleanup};
enum Reason:unsigned{None,Stopped,Expired,ContextChanged,OwnershipLost,HostLost,Fault,NoEligibleCallback,ControllerEnded};
struct View {uintptr_t controller=0,matrix=0,records=0,actor=0,status=0,object=0,partner=0,partnerStatus=0,task=0,heap=0;
    int statusSerial=0,partnerSerial=0,playerSerial=0;script_expansion::Scene scene{};};
struct Lease {State state=Idle;Reason reason=None;unsigned value=0;DWORD requested=0,started=0,duration=0;
    uint64_t owner=0,bridge=0,generation=0,actorGeneration=0,playerGeneration=0,partnerGeneration=0,controllerEpoch=0;
    bool pinned=false,rowOwned=false;View view{};mechanics_attack_table::Span table{};};
Lease leases[2]{};Reason lastReason[2]{};uint64_t nextGeneration=0,retiredOwner[2]{},retiredBridge[2]{};
gummi_input_router::CallRouter<PaceSite,0x5393E0> paceRouter;
gummi_input_router::CallRouter<FreeSite,0x152570> freeRouter;
using Fn=uintptr_t(__fastcall*)(uintptr_t);thread_local unsigned callbackDepth=0;
__declspec(align(8))volatile LONG64 controllerEpoch=0,callbackSerial=0;
DWORD lastAudit=0;
#ifdef KH2_LASER_BARRAGE_TESTS
bool testIdentity=true,testScene=true,testGenerations=true,testRealResolver=false,testInstall=true,testRestore=true,testHooks[2]{};
uint64_t testGeneration[3]{11,12,13};Fn testPace=nullptr,testFree=nullptr;
unsigned testTaskScans=0,testArrayScans=0,testTableScans=0,testPinChecks=0,testCasCalls=0,testUnpins=0;
void(*testBeforeCas)(unsigned)=nullptr;void(*testAfterWrite)(unsigned)=nullptr;
#endif
bool Thread(){return g_base&&g_gameThread&&GetCurrentThreadId()==g_gameThread;}
bool Identity(const TrainerContext& c){
#ifdef KH2_LASER_BARRAGE_TESTS
    return Thread()&&c.base==g_base&&testIdentity;
#else
    return command_challenge::Identity(c);
#endif
}
bool Fresh(){return Thread()&&!g_disabled&&g_shared&&g_shared->hostHeartbeat&&DWORD(GetTickCount()-g_shared->hostHeartbeat)<=5000;}
bool SceneReady(const TrainerContext& c){if(!Identity(c)||!Fresh()||!combat::PlayerReady(c)||At<BYTE>(0xABAC58)||At<BYTE>(0xABAC59)||
    At<uintptr_t>(0x2A11478)||At<uintptr_t>(0x2AE9FA8)||At<BYTE>(0xABADE0)||(At<unsigned>(0x2A11400)&0x20))return false;
#ifdef KH2_LASER_BARRAGE_TESTS
    return testScene;
#else
    // Reaction-command input is intentionally allowed. This is an existing
    // native combat task, not a request to override the player's controller.
    const uintptr_t object=DecodePacked(Field<unsigned>(c.player,8));
    return DecodePacked(Field<unsigned>(c.player))==g_base+0x750300&&Range(object,96)&&
        Field<uint16_t>(object,76)==1&&Field<unsigned>(c.status,608)==1&&Field<int>(c.player,3552)>=0&&Field<int>(c.player,3552)<=6;
#endif
}
bool HookOwned(unsigned i){
#ifdef KH2_LASER_BARRAGE_TESTS
    return testHooks[i];
#else
    return i?freeRouter.Owned():paceRouter.Owned();
#endif
}
bool HookValid(unsigned i){
#ifdef KH2_LASER_BARRAGE_TESTS
    return testHooks[i];
#else
    return i?freeRouter.Verify():paceRouter.Verify();
#endif
}
bool HookPending(unsigned i){
#ifdef KH2_LASER_BARRAGE_TESTS
    return testHooks[i];
#else
    return i?freeRouter.Pending():paceRouter.Pending();
#endif
}
bool CodeReady(){
#ifdef KH2_LASER_BARRAGE_TESTS
    ++testPinChecks;
#endif
    for(const auto& p:laser_barrage_pins::Pins){if(!Range(g_base+p.rva,p.size))return false;uintptr_t site=0;
        if(PaceSite>=p.rva&&PaceSite-p.rva<p.size&&HookOwned(0))site=PaceSite;
        if(FreeSite>=p.rva&&FreeSite-p.rva<p.size&&HookOwned(1))site=FreeSite;
        if(site){const SIZE_T n=site-p.rva;if(At<BYTE>(site)!=0xcc||memcmp(reinterpret_cast<void*>(g_base+p.rva),p.bytes,n)||memcmp(reinterpret_cast<void*>(g_base+site+1),p.bytes+n+1,p.size-n-1))return false;}
        else if(memcmp(reinterpret_cast<void*>(g_base+p.rva),p.bytes,p.size))return false;}
    for(const auto& p:mechanics_attack_pins::Pins)if(!Range(g_base+p.rva,p.size)||memcmp(reinterpret_cast<void*>(g_base+p.rva),p.bytes,p.size))return false;
    return true;
}
bool ConsumerReady(){return Range(g_base+0x5393E0,sizeof(laser_barrage_pins::Code5393E0))&&
    !memcmp(reinterpret_cast<void*>(g_base+0x5393E0),laser_barrage_pins::Code5393E0,sizeof(laser_barrage_pins::Code5393E0));}
bool Alive(uintptr_t actor,uintptr_t& status){if(!Range(actor,3556)||DecodePacked(Field<unsigned>(actor,4))!=actor||
    (Field<unsigned>(actor,288)&0x10080000)||(Field<unsigned>(actor,2488)&4))return false;
    status=Field<uintptr_t>(actor,1472);return Range(status,632)&&DecodePacked(Field<unsigned>(status,616))==actor&&
        Field<int>(status)>0&&Field<int>(status)<=Field<int>(status,4)&&Field<int>(status,4)<=1000000&&Field<int>(status,612)>0;
}
bool BossObject(uintptr_t actor,uintptr_t& object){object=DecodePacked(Field<unsigned>(actor,8));if(!Range(object,96))return false;
    return !memcmp(reinterpret_cast<void*>(object),laser_barrage_pins::Object0,96)||!memcmp(reinterpret_cast<void*>(object),laser_barrage_pins::Object1,96);}
bool TaskShape(uintptr_t task,uintptr_t manager){return Range(task,152)&&Field<uintptr_t>(task)==g_base+0x5383F0&&
    Field<uintptr_t>(task,88)==manager&&Field<unsigned>(task,96)==1&&Field<int>(task,100)==20500&&
    Field<uintptr_t>(task,104)==g_base+0x538620&&!Field<uintptr_t>(task,112);}
bool FindTask(uintptr_t& task){
#ifdef KH2_LASER_BARRAGE_TESTS
    ++testTaskScans;
#endif
    const uintptr_t manager=At<uintptr_t>(0x716868);if(!Range(manager,72)||Field<uintptr_t>(manager,32))return false;
    uintptr_t node=Field<uintptr_t>(manager,16),prev=0;unsigned count=0,matches=0;int priority=INT_MIN;
    while(node){if(++count>2048||!Range(node,152)||Field<uintptr_t>(node,88)!=manager||Field<uintptr_t>(node,128)!=prev||Field<int>(node,100)<priority)return false;
        priority=Field<int>(node,100);if(Field<uintptr_t>(node)==g_base+0x5383F0){if(!TaskShape(node,manager))return false;task=node;++matches;}
        prev=node;node=Field<uintptr_t>(node,120);}
    return matches==1&&prev==Field<uintptr_t>(manager,24);
}
bool Arrays(const View& v,bool scan,bool& eligible){eligible=false;
    if(!reinforcement::HeapBlock(v.controller,3624,v.heap)||!reinforcement::HeapBlock(v.matrix,405*64,v.heap)||
        !reinforcement::HeapBlock(v.records,405*44,v.heap)||v.controller==v.matrix||v.controller==v.records||v.matrix==v.records)return false;
    const uintptr_t blocks[]={v.controller-32,v.matrix-32,v.records-32};
    for(unsigned i=0;i<3;++i)for(unsigned j=i+1;j<3;++j)if(blocks[i]<blocks[j]+Field<unsigned>(blocks[j],16)&&blocks[j]<blocks[i]+Field<unsigned>(blocks[i],16))return false;
    if(!scan)return true;
#ifdef KH2_LASER_BARRAGE_TESTS
    ++testArrayScans;
#endif
    for(unsigned i=0;i<405;++i){const uintptr_t r=v.records+44*i;const int s=Field<int>(r,36);
        if(Field<int>(r,32)!=int(i)||s<0||s>6||!isfinite(Field<float>(r,40))||fabsf(Field<float>(r,40))>100000)return false;
        eligible|=s==2;for(unsigned j=0;j<16;++j)if(!isfinite(Field<float>(v.matrix+64*i,4*j)))return false;}
    return true;
}
bool Eligible(const View& v){for(unsigned i=0;i<405;++i)if(Field<int>(v.records+44*i,32)==int(i)&&Field<int>(v.records+44*i,36)==2)return true;return false;}
bool ReadView(const TrainerContext& c,View& v,bool thorough){v={};if(!SceneReady(c))return false;
    v.controller=At<uintptr_t>(Global);v.heap=At<uintptr_t>(0x9BA920);v.scene=script_expansion::Capture(c);
    if(!Range(v.controller,3624)||Field<int>(v.controller,3520)!=4||Field<int>(v.controller,3544)!=405||
        !Range(v.heap,128)||Field<uintptr_t>(v.heap)!=g_base+0x5B2BB0)return false;
    v.actor=Field<uintptr_t>(v.controller,3552);v.partner=At<uintptr_t>(0x2A239B0);
    if(v.actor==c.player||v.partner==c.player||v.partner==v.actor||!Alive(v.actor,v.status)||!Alive(v.partner,v.partnerStatus)||!BossObject(v.actor,v.object))return false;
    v.statusSerial=Field<int>(v.status,612);v.partnerSerial=Field<int>(v.partnerStatus,612);v.playerSerial=Field<int>(c.status,612);if(v.playerSerial<=0)return false;
    v.matrix=Field<uintptr_t>(v.controller,3528);v.records=Field<uintptr_t>(v.controller,3536);
    const float a=Field<float>(v.controller,3592),interval=Field<float>(v.controller,3608),elapsed=Field<float>(v.controller,3596),delta=At<float>(0x717480);
    if(!isfinite(a)||a<0||a>32||!isfinite(interval)||interval<.149f||interval>10||!isfinite(elapsed)||elapsed<0||elapsed>100000||
        !isfinite(delta)||delta<=0||delta>2)return false;
    bool eligible=false;if(!Arrays(v,thorough,eligible))return false;
    if(thorough&&(!eligible||!FindTask(v.task)||!player_role::Listed(c.player)||!player_role::Listed(v.actor)||!player_role::Listed(v.partner)||
        !player_role::AllocatedStatus(c.status)||!player_role::AllocatedStatus(v.status)||!player_role::AllocatedStatus(v.partnerStatus)||!player_role::ObjectMember(v.object)))return false;
    return true;
}
bool Same(const View& a,const View& b){return a.controller==b.controller&&a.matrix==b.matrix&&a.records==b.records&&a.actor==b.actor&&a.status==b.status&&
    a.object==b.object&&a.partner==b.partner&&a.partnerStatus==b.partnerStatus&&a.statusSerial==b.statusSerial&&a.partnerSerial==b.partnerSerial&&a.playerSerial==b.playerSerial&&a.heap==b.heap;}
bool Pin(Lease& l,const TrainerContext& c){
#ifdef KH2_LASER_BARRAGE_TESTS
    (void)c;if(!testGenerations)return false;l.actorGeneration=testGeneration[0];l.playerGeneration=testGeneration[1];l.partnerGeneration=testGeneration[2];l.pinned=true;return true;
#else
    l.actorGeneration=script_expansion::ObserveEnemyGeneration(l.view.actor);l.playerGeneration=actor_lifetime::ObserveCurrent(c);l.partnerGeneration=script_expansion::ObserveEnemyGeneration(l.view.partner);
    if(!l.actorGeneration||!l.playerGeneration||!l.partnerGeneration||!actor_lifetime::Pin(l.actorGeneration))return false;
    if(!actor_lifetime::Pin(l.playerGeneration)){actor_lifetime::Unpin(l.actorGeneration);return false;}
    if(!actor_lifetime::Pin(l.partnerGeneration)){actor_lifetime::Unpin(l.actorGeneration);actor_lifetime::Unpin(l.playerGeneration);return false;}
    l.pinned=true;return true;
#endif
}
bool Generations(const Lease& l,const TrainerContext& c){
#ifdef KH2_LASER_BARRAGE_TESTS
    if(!testRealResolver)return testGenerations&&l.actorGeneration==testGeneration[0]&&l.playerGeneration==testGeneration[1]&&l.partnerGeneration==testGeneration[2];
#endif
    const actor_lifetime::ActorGeneration actors[]={
        {l.actorGeneration,l.view.actor},
        {l.playerGeneration,c.player},
        {l.partnerGeneration,l.view.partner}
    };
    return actor_lifetime::MatchesAll(actors);
}
void Unpin(Lease& l){if(!l.pinned)return;
#ifdef KH2_LASER_BARRAGE_TESTS
    ++testUnpins;
#else
    actor_lifetime::Unpin(l.actorGeneration);actor_lifetime::Unpin(l.playerGeneration);actor_lifetime::Unpin(l.partnerGeneration);
#endif
    l.pinned=false;
}
uintptr_t Row(const mechanics_attack_table::Span& t){return t.table+8+1650*48;}
bool RowShape(const mechanics_attack_table::Span& t){const uintptr_t r=Row(t);if(!mechanics_attack_table::RowMember(t,r))return false;
    for(unsigned i=0;i<48;++i)if(i!=6&&i!=7&&Field<BYTE>(r,i)!=laser_barrage_pins::AttackRow[i])return false;return true;}
bool Table(mechanics_attack_table::Span& t,bool full){if(!mechanics_attack_table::ReadSpan(t)||!RowShape(t))return false;if(!full)return true;
#ifdef KH2_LASER_BARRAGE_TESTS
    ++testTableScans;
#endif
    unsigned previous=0,matches=0;for(unsigned i=0;i<t.rows;++i){const uintptr_t r=t.table+8+48*i;const unsigned key=Field<unsigned>(r);
        if(key>0x7fffffffu||(i&&key<previous))return false;previous=key;
        if(Field<uint16_t>(r,2)==1143&&Field<BYTE>(r,1)==0){if(i!=1650)return false;++matches;}}
    return matches==1;
}
void End(unsigned k,Reason r){auto& l=leases[k];if(l.state==Idle||l.state==Cleanup)return;l.state=Cleanup;l.reason=r;lastReason[k]=r;Unpin(l);}
void Forget(unsigned k){auto& l=leases[k];Unpin(l);if(l.owner){retiredOwner[k]=l.owner;retiredBridge[k]=l.bridge;}l={};}
bool RestoreHook(unsigned i){
#ifdef KH2_LASER_BARRAGE_TESTS
    if(testRestore&&testHooks[i]){testHooks[i]=false;At<BYTE>(i?FreeSite:PaceSite)=0xe8;}return !testHooks[i];
#else
    return i?freeRouter.Restore():paceRouter.Restore();
#endif
}
void CleanupNow(){if(!Thread()||callbackDepth)return;
    auto& d=leases[1];if(d.state==Cleanup&&d.rowOwned){mechanics_attack_table::Span t{};
        if(mechanics_attack_table::ReadSpan(t)){
            if(!mechanics_attack_table::Same(t,d.table))d.rowOwned=false;
            else if(RowShape(t)){const uintptr_t p=Row(t)+6;const uint16_t now=Field<uint16_t>(p);
                if(now!=d.value)d.rowOwned=false;else if(WRange(p,2))d.rowOwned=InterlockedCompareExchange16(reinterpret_cast<volatile SHORT*>(p),25,SHORT(d.value))!=SHORT(d.value);}}}
    if(leases[0].state==Cleanup)RestoreHook(0);
    const bool live=leases[0].state==Pending||leases[0].state==Active||leases[1].state==Pending||leases[1].state==Active;
    if(!live)RestoreHook(1);
    for(unsigned i=0;i<2;++i)if(leases[i].state==Cleanup&&!leases[i].rowOwned&&(!i?!HookPending(0):true)&&(live||!HookPending(1)))Forget(i);
}
bool Bound(unsigned k,const TrainerContext& c){auto& l=leases[k];if(l.state!=Pending&&l.state!=Active)return false;
    if(l.controllerEpoch!=uint64_t(InterlockedCompareExchange64(&controllerEpoch,0,0))){End(k,ControllerEnded);return false;}
    if(!Fresh()||!Identity(c)||l.bridge!=command_challenge::bridge){End(k,HostLost);return false;}
    const DWORD now=GetTickCount();if(l.state==Pending&&DWORD(now-l.requested)>=1500){End(k,NoEligibleCallback);return false;}
    if(l.state==Active&&l.duration&&DWORD(now-l.started)>=l.duration){End(k,Expired);return false;}
    View v{};if(!script_expansion::Same(l.view.scene,c)||!ReadView(c,v,false)||!Same(l.view,v)||!Generations(l,c)||!TaskShape(l.view.task,At<uintptr_t>(0x716868))){End(k,ContextChanged);return false;}
    if(!HookValid(1)||(!k&&!HookValid(0))){End(k,OwnershipLost);return false;}return true;
}
uintptr_t __fastcall PaceCallback(uintptr_t controller){const bool relevant=Thread()&&leases[0].state!=Idle&&controller==leases[0].view.controller;
    const LONG64 serial=InterlockedIncrement64(&callbackSerial);
    bool changed=false;uint64_t generation=0;const bool outer=callbackDepth==0;
    __try{if(relevant&&outer){const TrainerContext c=MakeTrainerContext();if(Bound(0,c)){
        if(!ConsumerReady())End(0,Fault);else {auto& l=leases[0];generation=l.generation;
            if(Eligible(l.view)){const float before=Field<float>(controller,3592);
                const float after=fmaxf(0,before-At<float>(0x717480)*(1.f-100.f/float(l.value)));
                if(after<before&&WRange(controller+3592,4)){
#ifdef KH2_LASER_BARRAGE_TESTS
                    if(testBeforeCas)testBeforeCas(0);
#endif
                    View fresh{};if(Bound(0,MakeTrainerContext())&&ReadView(MakeTrainerContext(),fresh,false)&&Same(l.view,fresh)){
                        LONG a=0,b=0;memcpy(&a,&before,4);memcpy(&b,&after,4);
#ifdef KH2_LASER_BARRAGE_TESTS
                        ++testCasCalls;
#endif
                        changed=InterlockedCompareExchange(reinterpret_cast<volatile LONG*>(controller+3592),b,a)==a;
                        if(!changed)End(0,OwnershipLost);
#ifdef KH2_LASER_BARRAGE_TESTS
                        if(changed&&testAfterWrite)testAfterWrite(0);
#endif
                    }}}}}}}
    __except(EXCEPTION_EXECUTE_HANDLER){if(Thread())End(0,Fault);}
    Fn original=reinterpret_cast<Fn>(paceRouter.OriginalAddress());
#ifdef KH2_LASER_BARRAGE_TESTS
    original=testPace;
#endif
    uintptr_t result=0;++callbackDepth;
    __try{result=original(controller);}__finally{--callbackDepth;if(AbnormalTermination()&&Thread())End(0,Fault);}
    __try{if(relevant&&outer&&changed&&leases[0].generation==generation&&Bound(0,MakeTrainerContext())){
        if(serial!=InterlockedCompareExchange64(&callbackSerial,0,0)||!ConsumerReady())End(0,Fault);else if(leases[0].state==Pending){leases[0].state=Active;leases[0].started=GetTickCount();}}}
    __except(EXCEPTION_EXECUTE_HANDLER){if(Thread())End(0,Fault);}return result;
}
uintptr_t __fastcall FreeCallback(uintptr_t controller){
    // The final native free is observed before it can make this pointer reusable.
    // No controller/array memory is accessed after this callback forwards.
    // Also record a foreign-thread invocation. Only the native thread mutates
    // lease state, but no later native-thread callback can adopt a reused pointer.
    InterlockedIncrement64(&controllerEpoch);
    if(Thread())for(unsigned i=0;i<2;++i)if(leases[i].state!=Idle&&leases[i].view.controller==controller)End(i,ControllerEnded);
    Fn original=reinterpret_cast<Fn>(freeRouter.OriginalAddress());
#ifdef KH2_LASER_BARRAGE_TESTS
    original=testFree;
#endif
    uintptr_t result=0;++callbackDepth;__try{result=original(controller);}__finally{--callbackDepth;}return result;
}
bool Install(unsigned i){if(HookValid(i))return true;
#ifdef KH2_LASER_BARRAGE_TESTS
    if(!testInstall)return false;testHooks[i]=true;At<BYTE>(i?FreeSite:PaceSite)=0xcc;return true;
#else
    return i?(freeRouter.Prepare(g_base,reinterpret_cast<uintptr_t>(&FreeCallback))&&freeRouter.Install()):
        (paceRouter.Prepare(g_base,reinterpret_cast<uintptr_t>(&PaceCallback))&&paceRouter.Install());
#endif
}
void Poll(const TrainerContext& c){if(!Thread())return;bool any=false;for(unsigned i=0;i<2;++i)if(leases[i].state==Pending||leases[i].state==Active){any=true;Bound(i,c);}
    if(any&&DWORD(GetTickCount()-lastAudit)>=100){lastAudit=GetTickCount();if(!CodeReady())for(unsigned i=0;i<2;++i)End(i,Fault);
        for(unsigned i=0;i<2;++i)if(leases[i].state==Active||leases[i].state==Pending){bool eligible=false;if(!Arrays(leases[i].view,true,eligible))End(i,ContextChanged);}
        auto& d=leases[1];if(d.state==Active){mechanics_attack_table::Span t{};if(!Table(t,false)||!mechanics_attack_table::Same(t,d.table)||Field<uint16_t>(Row(t),6)!=d.value)End(1,OwnershipLost);}}
    CleanupNow();
}
bool OwnerArgs(const double a[8],unsigned first,uint64_t& owner,uint64_t& bridge){for(unsigned i=first;i<first+4;++i)if(!IsInteger(a[i],0,4294967295.))return false;
    for(unsigned i=first+4;i<8;++i)if(a[i]!=0)return false;owner=uint32_t(a[first])|(uint64_t(uint32_t(a[first+1]))<<32);bridge=uint32_t(a[first+2])|(uint64_t(uint32_t(a[first+3]))<<32);return owner?bridge!=0:bridge==0;}
bool Start(const TrainerContext& c,unsigned k,const double a[8],TrainerResult& r){r={2,L"Choose primary spacing101–400 percent or laser power0–100 except25, and duration0–120 seconds."};uint64_t owner=0,bridge=0;
    if(!OwnerArgs(a,2,owner,bridge)||!IsInteger(a[0],k?0:101,k?100:400)||(k&&a[0]==25)||!IsInteger(a[1],owner?1:0,120))return true;
    r={3,L"Use the running final laser barrage's primary firing phase, with original data and a free matching control."};if(!Identity(c)||(owner&&bridge!=command_challenge::bridge))return true;
    Poll(c);auto& l=leases[k];if(l.state!=Idle){if((l.state==Pending||l.state==Active)&&l.owner==owner&&l.bridge==command_challenge::bridge&&l.value==unsigned(a[0])&&l.duration==DWORD(a[1])*1000)r={0,L"This request is already owned; its duration was not extended."};return true;}
    if(owner&&retiredOwner[k]==owner&&retiredBridge[k]==bridge)return true;
    View v{};mechanics_attack_table::Span table{};if(!ReadView(c,v,true)||!CodeReady()||(k&&(!Table(table,true)||Field<uint16_t>(Row(table),6)!=25||!WRange(Row(table)+6,2))))return true;
    if(++nextGeneration==0)++nextGeneration;l.state=Cleanup;l.reason=Fault;l.value=unsigned(a[0]);l.owner=owner;l.bridge=command_challenge::bridge;l.generation=nextGeneration;l.view=v;l.table=table;
    l.requested=GetTickCount();l.duration=DWORD(a[1])*1000;l.controllerEpoch=uint64_t(InterlockedCompareExchange64(&controllerEpoch,0,0));lastReason[k]=None;
    __try{if(!Pin(l,c)||!Install(1)||(!k&&!Install(0)))__leave;l.state=Pending;l.reason=None;
        if(k){
#ifdef KH2_LASER_BARRAGE_TESTS
            if(testBeforeCas)testBeforeCas(1);
#endif
            mechanics_attack_table::Span fresh{};if(!Bound(k,MakeTrainerContext())||!Table(fresh,false)||!mechanics_attack_table::Same(table,fresh)||Field<uint16_t>(Row(fresh),6)!=25){End(k,ContextChanged);__leave;}
#ifdef KH2_LASER_BARRAGE_TESTS
            ++testCasCalls;
#endif
            if(InterlockedCompareExchange16(reinterpret_cast<volatile SHORT*>(Row(fresh)+6),SHORT(l.value),25)!=25){End(k,OwnershipLost);__leave;}l.rowOwned=true;
#ifdef KH2_LASER_BARRAGE_TESTS
            if(testAfterWrite)testAfterWrite(1);
#endif
            if(!Bound(k,MakeTrainerContext()))__leave;
            mechanics_attack_table::Span after{};if(!Table(after,false)||!mechanics_attack_table::Same(table,after)||Field<uint16_t>(Row(after),6)!=l.value){End(k,OwnershipLost);__leave;}
            l.state=Active;l.started=GetTickCount();
        }
        r={0,k?L"Original laser power coefficient is active; it is not fixed HP damage.":L"Waiting for the next eligible native primary laser update to confirm slower firing."};__leave;
    }__finally{if(AbnormalTermination())End(k,Fault);if(l.state==Cleanup){lastReason[k]=l.reason==None?Fault:l.reason;CleanupNow();}}return true;
}
bool Stop(const TrainerContext& c,unsigned k,const double a[8],TrainerResult& r){uint64_t owner=0,bridge=0;r={2,L"Invalid laser-control owner."};if(!OwnerArgs(a,0,owner,bridge))return true;
    auto& l=leases[k];if(l.state==Idle||l.owner!=owner||(owner&&l.bridge!=bridge)){r={0,L"No laser control belonging to this owner remains."};return true;}
    if(!Thread()||c.base!=g_base){r={3,L"Waiting for the native thread to release the laser control."};return true;}End(k,Stopped);CleanupNow();
    r={l.state==Idle?0:3,l.state==Idle?L"This laser control was released.":L"Waiting to restore only this laser control's owned changes."};return true;}
// Snapshot uses a cheap upper-bound hint, not repeated task/array/key scans.
unsigned Ready(const TrainerContext& c,unsigned k){if(leases[k].state!=Idle||!SceneReady(c)||HookPending(k?1:0)&&!HookValid(k?1:0))return 0;
    const uintptr_t controller=At<uintptr_t>(Global);if(!Range(controller,3624)||Field<int>(controller,3520)!=4||Field<int>(controller,3544)!=405)return 0;
    uintptr_t status=0,object=0,partnerStatus=0;const uintptr_t actor=Field<uintptr_t>(controller,3552),partner=At<uintptr_t>(0x2A239B0);
    if(!Alive(actor,status)||!BossObject(actor,object)||!Alive(partner,partnerStatus)||!Range(Field<uintptr_t>(controller,3528),405*64)||!Range(Field<uintptr_t>(controller,3536),405*44))return 0;
    if(k){mechanics_attack_table::Span t{};return Table(t,false)&&Field<uint16_t>(Row(t),6)==25&&WRange(Row(t)+6,2)?1:0;}return 1;
}
}
bool LaserBarrageHandle(const TrainerContext& c,unsigned slot,const double a[8],TrainerResult& r){if(slot<982||slot>1006)return false;r={1,L"Laser barrage observations are read-only."};
    if(slot==982||slot==993)return laser_barrage::Start(c,slot==993?1:0,a,r);if(slot==983||slot==994)return laser_barrage::Stop(c,slot==994?1:0,a,r);return true;}
void LaserBarrageCapabilities(){for(unsigned i=982;i<=1006;++i)SupportCapability(i);}
void LaserBarrageTick(const TrainerContext& c){laser_barrage::Poll(c);}
void LaserBarrageReset(const TrainerContext&){using namespace laser_barrage;for(unsigned i=0;i<2;++i)End(i,Stopped);CleanupNow();}
void LaserBarrageSnapshot(const TrainerContext& c){using namespace laser_barrage;for(unsigned k=0;k<2;++k){const auto& l=leases[k];const unsigned p=k?995:984;
    SnapshotValue(p,l.state);SnapshotValue(p+1,Ready(c,k));const DWORD elapsed=DWORD(GetTickCount()-l.started);
    SnapshotValue(p+2,l.state==Active&&l.duration&&elapsed<l.duration?double(l.duration-elapsed)/1000.:0);
    SnapshotValue(p+3,uint32_t(l.owner));SnapshotValue(p+4,uint32_t(l.owner>>32));SnapshotValue(p+5,uint32_t(l.generation));SnapshotValue(p+6,uint32_t(l.generation>>32));
    SnapshotValue(p+7,l.state==Idle?lastReason[k]:l.reason);SnapshotValue(p+8,l.value);}
    const uint64_t bridge=Identity(c)?command_challenge::bridge:0;SnapshotValue(1004,uint32_t(bridge));SnapshotValue(1005,uint32_t(bridge>>32));
    const uintptr_t p=At<uintptr_t>(Global);const unsigned phase=Range(p,3624)?Field<unsigned>(p,3520):0;SnapshotValue(1006,phase<=7?phase:0);
}

