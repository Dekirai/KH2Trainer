// Fixed PRIZE_BOX_NM carried-stock transfer. Include after ReinforcementFeatures.
// Existing scene objects take ordinary native ownership; there is no timed
// trainer lease, hidden stock top-up, automatic retry or saved-data write.
#pragma once
namespace mechanics_gift {
using script_expansion::Field;using script_expansion::Range;using script_expansion::WRange;using Vector=script_expansion::Vector;
constexpr unsigned First=750,Last=760;
#include "MechanicsGiftAdmission.inl"
script_expansion::Receipt receipt{};unsigned requested=0,delivered=0;bool busy=false;uint32_t resetEpoch=0;
using FactoryFn=uintptr_t(__fastcall*)(unsigned,const Vector*,float);
using InitFn=intptr_t(__fastcall*)(uintptr_t,uintptr_t);
using MessageFn=char(__fastcall*)(unsigned,unsigned);
#ifdef KH2_MECHANICS_GIFT_TESTS
FactoryFn testFactory=nullptr;InitFn testInit=nullptr;MessageFn testMessage=nullptr;
bool testObserver=true,testSourceAlive=true;uint64_t testGeneration=1;unsigned testPins=0,testUnpins=0;
unsigned testDeepScans=0;
#endif
uint64_t PinSource(const TrainerContext& c){
#ifdef KH2_MECHANICS_GIFT_TESTS
    (void)c;if(!testObserver||!testSourceAlive)return 0;++testPins;return testGeneration;
#else
    const uint64_t token=actor_lifetime::ObserveCurrent(c);return token&&actor_lifetime::Pin(token)?token:0;
#endif
}
bool SameSource(uint64_t token,const TrainerContext& c){
#ifdef KH2_MECHANICS_GIFT_TESTS
    (void)c;return testObserver&&testSourceAlive&&token==testGeneration;
#else
    return actor_lifetime::Resolve(token)==c.player;
#endif
}
void UnpinSource(uint64_t token){
#ifdef KH2_MECHANICS_GIFT_TESTS
    if(token)++testUnpins;
#else
    actor_lifetime::Unpin(token);
#endif
}
bool Same(const Proposal& p,const TrainerContext& c,uint64_t token,int stock,int counter=-1){
    if(!script_expansion::Same(p.scene,c)||!SameSource(token,c))return false;
    Proposal now{};int n=0;return Carrier(c,n)&&n==stock&&script_expansion::Controlled(c)&&Mission(c,now,true)&&
        mission_features::SameView(p.mission,now.mission)&&now.script==p.script&&now.counter==(counter<0?p.counter:counter);
}
bool GiftShape(uintptr_t actor,const Proposal& p){
    return WRange(actor,3040)&&DecodePacked(Field<uint32_t>(actor))==g_base+gift_pins::Descriptor&&
        DecodePacked(Field<uint32_t>(actor,4))==actor&&DecodePacked(Field<uint32_t>(actor,8))==p.object&&
        DecodePacked(Field<uint32_t>(actor,12))==g_base+gift_pins::ScatterDescriptor&&
        (Field<unsigned>(actor,1736)&0x40000u)&&!(Field<unsigned>(actor,288)&0x10080000u)&&
        Field<uintptr_t>(actor,2336)==p.model&&!Field<uintptr_t>(actor,2344)&&!Field<uintptr_t>(actor,2352)&&
        !Field<uintptr_t>(actor,1456)&&!Field<unsigned>(actor,2992)&&Field<float>(actor,2996)==1&&
        !Field<uintptr_t>(actor,3032)&&!(Field<unsigned>(actor,3024)&4u);
}
bool Drop(const TrainerContext& c,unsigned amount,uint32_t nonce){
    if(busy)return false;
    if(nonce&&receipt.nonce==nonce&&receipt.outcome!=script_expansion::Never)
        return receipt.outcome==script_expansion::Completed; // Idempotent last receipt; never retry a native effect.
    script_expansion::Next(receipt,nonce);requested=amount;delivered=0;
    receipt.outcome=script_expansion::Rejected;
    if(amount<1||amount>3||!command_challenge::Identity(c)||!script_expansion::Controlled(c))return false;
    HANDLE mutex=reinforcement::MutexLock();if(!mutex)return false;
    uint64_t token=0;bool success=false;busy=true;const uint32_t epoch=resetEpoch;
    __try{
#ifdef KH2_MECHANICS_GIFT_TESTS
        ++testDeepScans;
#endif
        auto before=reinforcement::ReadList();Proposal p{};
        if(!before.complete||!Admission(c,p,before)||p.stock<int(amount)||p.counter<int(amount))__leave;
        token=PinSource(c);if(!token||!Same(p,c,token,p.stock))__leave;
        FactoryFn factory=reinterpret_cast<FactoryFn>(g_base+0x3DF930);
        InitFn init=reinterpret_cast<InitFn>(g_base+0x3F7DC0);
        MessageFn message=reinterpret_cast<MessageFn>(g_base+0x3AABE0);
#ifdef KH2_MECHANICS_GIFT_TESTS
        factory=testFactory;init=testInit;message=testMessage;
#endif
        if(!factory||!init||!message)__leave;
        receipt.outcome=script_expansion::Accepted;
        for(unsigned i=0;i<amount;++i){
            if(epoch!=resetEpoch||!Same(p,c,token,p.stock-int(delivered))){receipt.outcome=script_expansion::Changed;__leave;}
            if(!Range(p.cache,116)||Field<uintptr_t>(p.cache,88)!=p.model||Field<BYTE>(p.cache,1)!=3||
                Field<uint16_t>(p.cache,2)<1||Field<uint16_t>(p.cache,2)>65533){receipt.outcome=script_expansion::Changed;__leave;}
            const uint16_t references=Field<uint16_t>(p.cache,2);
            const uintptr_t actor=factory(2179,&p.position,0);
            if(!actor)break; // No decrement for a failed native allocation.
            if(!script_expansion::Same(p.scene,c)){receipt.outcome=script_expansion::SceneEnded;__leave;}
            auto after=reinforcement::ReadList();
            if(!after.complete||before.Contains(actor)||!after.Contains(actor)||!GiftShape(actor,p)||
                !Range(p.cache,116)||Field<uintptr_t>(p.cache,88)!=p.model||Field<uint16_t>(p.cache,2)!=references+1||
                !Same(p,c,token,p.stock-int(delivered))){receipt.outcome=script_expansion::Changed;__leave;}
            // Original model has no type3 script, so this init only captures the
            // transform and marks init complete. The normal engine owns updates.
            if(!(Field<unsigned>(actor,2488)&0x80u))init(g_base+gift_pins::Descriptor,actor);
            if(!script_expansion::Same(p.scene,c)){receipt.outcome=script_expansion::SceneEnded;__leave;}
            if(epoch!=resetEpoch||!GiftShape(actor,p)||!(Field<unsigned>(actor,2488)&0x80u)||
                !Same(p,c,token,p.stock-int(delivered))){receipt.outcome=script_expansion::Changed;__leave;}
            Field<int>(c.player,3360)=p.stock-int(++delivered);before=after;
        }
        if(!delivered){receipt.outcome=script_expansion::Rejected;__leave;}
        if(epoch!=resetEpoch||!Same(p,c,token,p.stock-int(delivered))||!Events(c,p,before)){
            receipt.outcome=script_expansion::Changed;__leave;}
        // Stock is committed before the ordinary message, exactly the native
        // ordering. No Actor/mission writes, rollback or cleanup after callbacks.
        message(80,delivered);
        if(epoch!=resetEpoch||!script_expansion::Same(p.scene,c)){
            receipt.outcome=script_expansion::SceneEnded;__leave;}
        if(!Same(p,c,token,p.stock-int(delivered),p.counter-int(delivered))){receipt.outcome=script_expansion::Changed;__leave;}
        const int observed=Field<int>(p.mission.mission+352,56);
        if(observed!=p.counter-int(delivered)){receipt.outcome=script_expansion::Changed;__leave;}
        receipt.outcome=script_expansion::Completed;success=true;
    }__finally{
        if(receipt.outcome==script_expansion::Accepted)receipt.outcome=script_expansion::Changed;
        UnpinSource(token);busy=false;reinforcement::MutexUnlock(mutex);
    }
    return success;
}
bool Handle(const TrainerContext& c,unsigned slot,const double args[8],TrainerResult& result){
    if(slot<First||slot>Last)return false;
    result={1,L"This gift observation is read-only."};if(slot!=First)return true;
    result={2,L"Choose 1 to 3 gifts; the request token must be an unsigned integer."};
    if(!args||!IsInteger(args[0],1,3)||!IsInteger(args[1],0,4294967295.0))return true;
    for(unsigned i=2;i<8;++i)if(args[i]!=0)return true;
    const bool okay=Drop(c,static_cast<unsigned>(args[0]),static_cast<uint32_t>(args[1]));
    result={okay?0:3,okay?L"Gift boxes dropped from carried stock. The native mission counter was reduced; ordinary pickup and enemy collection still apply.":
        L"Gift drop was not confirmed. It needs carried gifts in the supported Halloween Town collection mission, loaded resources and stable gameplay. No automatic retry."};return true;
}
void Snapshot(const TrainerContext& c){
    const bool identity=command_challenge::Identity(c);int stock=0;Proposal p{};
    if(Carrier(c,stock))SnapshotValue(751,stock);
    const bool linked=Carrier(c,stock)&&Mission(c,p,false);SnapshotValue(758,linked?1:0);
    SnapshotValue(755,!busy&&identity&&Hint(c,p)?1:0);
    SnapshotValue(752,receipt.serial);SnapshotValue(753,receipt.outcome);SnapshotValue(754,receipt.nonce);
    SnapshotValue(756,requested);SnapshotValue(757,delivered);
    SnapshotValue(759,identity?static_cast<uint32_t>(command_challenge::bridge):0);
    SnapshotValue(760,identity?static_cast<uint32_t>(command_challenge::bridge>>32):0);
}
void Reset(){++resetEpoch;if(receipt.outcome==script_expansion::Accepted)receipt.outcome=script_expansion::Changed;}
}
bool MechanicsGiftHandle(const TrainerContext& c,unsigned slot,const double args[8],TrainerResult& r){return mechanics_gift::Handle(c,slot,args,r);}
void MechanicsGiftTick(const TrainerContext&){ /* Native world owns all admitted boxes; no idle work. */ }
void MechanicsGiftSnapshot(const TrainerContext& c){mechanics_gift::Snapshot(c);}
void MechanicsGiftReset(const TrainerContext&){mechanics_gift::Reset();}
void MechanicsGiftCapabilities(){for(unsigned i=mechanics_gift::First;i<=mechanics_gift::Last;++i)SupportCapability(i);}
