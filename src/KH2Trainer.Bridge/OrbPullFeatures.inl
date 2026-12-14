// One bounded relocation of existing, settled ordinary prizes. The next native
// update performs pickup (or rejects it); this action never grants their value.
// Include after ReinforcementFeatures and ScriptExpansionFeatures.
#pragma once
namespace orb_pull {
using script_expansion::Field;using script_expansion::Range;using script_expansion::WRange;
using Vector=script_expansion::Vector;
#include "OrbPullPins.inl"
constexpr unsigned First=930,Last=939,Capacity=256,Stride=232,Maximum=32;
constexpr uintptr_t ManagerGlobal=0x2A24E40,WorkerGroup=0x8BAFA8;
struct Pool {uintptr_t manager=0,pool=0,heap=0,buffer=0,free=0,head=0,tail=0;int freeCount=0;};
struct Entry {uintptr_t node=0;BYTE bytes[96]{};Vector destination{};};
struct Observation {Pool pool{};script_expansion::Scene scene{};Vector pickup{};Entry entries[Maximum]{};unsigned eligible=0,selected=0;};
struct Cache {bool known=false,valid=false;DWORD at=0;script_expansion::Scene scene{};uintptr_t manager=0,pool=0;unsigned eligible=0;} cache{};
script_expansion::Receipt receipt{};unsigned requested=0,moved=0;bool busy=false;uint32_t resetEpoch=0;uint64_t receiptBridge=0;
#ifdef KH2_ORB_PULL_TESTS
void (*testBeforeWrite)(unsigned)=nullptr;
bool testObserver=true,testSourceAlive=true;uint64_t testGeneration=1;
unsigned testPins=0,testUnpins=0,testDeepScans=0,testNodeVisits=0;
#endif
bool Codes(){
    for(const auto& p:orb_pins::Code)if(!Range(g_base+p.rva,p.size)||memcmp(reinterpret_cast<void*>(g_base+p.rva),p.bytes,p.size))return false;
    if(!Range(g_base+0x5C7390,sizeof(orb_pins::Definitions))||memcmp(reinterpret_cast<void*>(g_base+0x5C7390),orb_pins::Definitions,sizeof(orb_pins::Definitions))||
        !Range(g_base+orb_pins::Descriptor,8)||At<uintptr_t>(orb_pins::Descriptor)!=g_base+orb_pins::Vtable||
        !Range(g_base+orb_pins::Vtable,360)||At<uintptr_t>(orb_pins::Vtable+352)!=g_base+0x3DBEA0||
        !Range(g_base+orb_pins::PoolVtable,sizeof(orb_pins::PoolTargets)))return false;
    for(unsigned i=0;i<_countof(orb_pins::PoolTargets);++i)if(At<uintptr_t>(orb_pins::PoolVtable+8*i)!=g_base+orb_pins::PoolTargets[i])return false;
    return true;
}
bool Position(const Vector& v){return isfinite(v.x)&&isfinite(v.y)&&isfinite(v.z)&&v.w==1&&
    fabs(v.x)<=1000000&&fabs(v.y)<=1000000&&fabs(v.z)<=1000000;}
bool Pickup(const TrainerContext& c,Vector& v){
    const uint32_t packed=Field<uint32_t>(c.player,1696);const uintptr_t child=DecodePacked(packed);
    if(packed&&!child)return false;
    // 3B5B40 chooses this same coordinate through 3DA520's pointer predicate.
    v=Field<Vector>(c.player,child?112:1648);return Position(v);
}
bool Quick(const TrainerContext& c,uintptr_t& manager,uintptr_t& pool){
    manager=pool=0;
    if(!command_challenge::Identity(c)||!script_expansion::Controlled(c)||
        !Range(g_base+WorkerGroup,4)||At<unsigned>(WorkerGroup)||!Range(g_base+ManagerGlobal,8))return false;
    manager=At<uintptr_t>(ManagerGlobal);
    if(!Range(manager,3072)||DecodePacked(Field<uint32_t>(manager))!=g_base+orb_pins::Descriptor||
        DecodePacked(Field<uint32_t>(manager,4))!=manager||(Field<unsigned>(manager,288)&0x10080000u)||
        (Field<unsigned>(manager,2488)&4u))return false;
    pool=Field<uintptr_t>(manager,3064);return Range(pool,96);
}
bool Shape(const TrainerContext& c,Pool& p){
    if(!Quick(c,p.manager,p.pool)||!Codes())return false;
    const auto actors=reinforcement::ReadList();
    if(!actors.complete||!actors.Contains(c.player)||!actors.Contains(p.manager))return false;
    p.heap=At<uintptr_t>(0x9BA920);
    if(!Range(p.heap,128)||Field<uintptr_t>(p.heap)!=g_base+0x5B2BB0||
        !reinforcement::HeapBlock(p.pool,96,p.heap)||Field<unsigned>(p.pool,8)!=0||Field<unsigned>(p.pool,12)!=16||
        Field<uintptr_t>(p.pool,32)!=g_base+orb_pins::PoolVtable||Field<uintptr_t>(p.pool,40)!=p.heap||
        Field<uint64_t>(p.pool,72)!=Stride||Field<uint64_t>(p.pool,80)!=Capacity)return false;
    p.freeCount=Field<int>(p.pool,48);p.buffer=Field<uintptr_t>(p.pool,56);p.free=Field<uintptr_t>(p.pool,64);
    p.head=Field<uintptr_t>(p.pool,16);p.tail=Field<uintptr_t>(p.pool,24);
    return p.freeCount>=0&&p.freeCount<=int(Capacity)&&p.free==p.buffer+Capacity*Stride&&
        reinforcement::HeapBlock(p.buffer,Capacity*(Stride+4),p.heap)&&
        Field<unsigned>(p.pool,92)<=Capacity;
}
bool Eligible(const TrainerContext& c,const Pool& p,uintptr_t node,const Vector& pickup,Entry& e){
    const unsigned kind=Field<BYTE>(node,20);
    if(kind>8||DecodePacked(Field<uint32_t>(node,16))!=g_base+0x413230||Field<unsigned>(node,40)!=1||
        Field<uintptr_t>(node,72)||Field<BYTE>(node,25)!=1||Field<BYTE>(node,26)!=1||
        Field<BYTE>(node,65)<2||Field<BYTE>(node,65)>30||!isfinite(Field<float>(node,60))||Field<float>(node,60)<12||
        Field<uintptr_t>(node,80)!=g_base+0x5C7390+16*kind||Field<uintptr_t>(node,88)!=p.manager)return false;
    // The ordinary callback cannot give HP prizes to the player's Anti Form.
    if(kind<=1&&Field<int>(c.player,3552)==6)return false;
    const Vector before=Field<Vector>(node);if(!Position(before))return false;
    const float height=Field<float>(g_base+0x5C7390+16*kind,4);
    const double dx=double(before.x)-pickup.x,dy=double(before.y)+height-pickup.y,dz=double(before.z)-pickup.z;
    // Never count an orb that is already at the collection point as a success.
    // This is a movement threshold, not a promise about the current Draw radius.
    if(dx*dx+dy*dy+dz*dz<160.0*160.0)return false;
    e.node=node;memcpy(e.bytes,reinterpret_cast<void*>(node),sizeof(e.bytes));
    e.destination={pickup.x,pickup.y-height,pickup.z,1};return Position(e.destination);
}
bool Scan(const TrainerContext& c,Observation& o,unsigned maximum){
    if(maximum>Maximum)return false;
#ifdef KH2_ORB_PULL_TESTS
    ++testDeepScans;
#endif
    o.eligible=o.selected=0;const Pool& p=o.pool;
    BYTE occupied[Capacity]{};
    for(int i=0;i<p.freeCount;++i){const unsigned index=Field<unsigned>(p.free,4*SIZE_T(i));
        if(index>=Capacity||occupied[index])return false;occupied[index]=1;}
    uintptr_t node=p.head,last=0;unsigned count=0;
    while(node){
        if(count==Capacity||node<p.buffer||node>=p.buffer+Capacity*Stride||(node-p.buffer)%Stride)return false;
        const unsigned index=static_cast<unsigned>((node-p.buffer)/Stride);
        if(occupied[index]||DecodePacked(Field<uint32_t>(node,28))!=p.pool||
            Field<uintptr_t>(node,88)!=p.manager)return false;
        occupied[index]=2;++count;
#ifdef KH2_ORB_PULL_TESTS
        ++testNodeVisits;
#endif
        Entry e{};if(Eligible(c,p,node,o.pickup,e)){++o.eligible;if(o.selected<maximum)o.entries[o.selected++]=e;}
        last=node;const uint32_t raw=Field<uint32_t>(node,36);node=DecodePacked(raw);if(raw&&!node)return false;
    }
    return last==p.tail&&count==Capacity-static_cast<unsigned>(p.freeCount);
}
bool Read(const TrainerContext& c,Observation& o,unsigned maximum){
    o={};if(!Shape(c,o.pool)||!Pickup(c,o.pickup))return false;
    o.scene=script_expansion::Capture(c);return Scan(c,o,maximum);
}
uint64_t Pin(const TrainerContext& c){
#ifdef KH2_ORB_PULL_TESTS
    (void)c;if(!testObserver||!testSourceAlive)return 0;++testPins;return testGeneration;
#else
    const uint64_t token=actor_lifetime::ObserveCurrent(c);return token&&actor_lifetime::Pin(token)?token:0;
#endif
}
bool Source(const TrainerContext& c,uint64_t generation){
#ifdef KH2_ORB_PULL_TESTS
    (void)c;return testObserver&&testSourceAlive&&generation==testGeneration;
#else
    return actor_lifetime::Resolve(generation)==c.player;
#endif
}
void Unpin(uint64_t token){
#ifdef KH2_ORB_PULL_TESTS
    if(token)++testUnpins;
#else
    actor_lifetime::Unpin(token);
#endif
}
bool Same(const TrainerContext& c,const Observation& o,uint64_t generation,uint32_t epoch){
    uintptr_t manager=0,pool=0;Vector pickup{};
    if(epoch!=resetEpoch||command_challenge::bridge!=receiptBridge||!script_expansion::Same(o.scene,c)||!Source(c,generation)||!Quick(c,manager,pool)||
        manager!=o.pool.manager||pool!=o.pool.pool||!Pickup(c,pickup)||memcmp(&pickup,&o.pickup,sizeof(pickup)))return false;
    const Pool& p=o.pool;
    return reinforcement::HeapBlock(pool,96,p.heap)&&reinforcement::HeapBlock(p.buffer,Capacity*(Stride+4),p.heap)&&
        Field<uintptr_t>(pool,32)==g_base+orb_pins::PoolVtable&&Field<uintptr_t>(pool,40)==p.heap&&
        Field<int>(pool,48)==p.freeCount&&Field<uintptr_t>(pool,56)==p.buffer&&Field<uintptr_t>(pool,64)==p.free&&
        Field<uintptr_t>(pool,16)==p.head&&Field<uintptr_t>(pool,24)==p.tail&&
        Field<uint64_t>(pool,72)==Stride&&Field<uint64_t>(pool,80)==Capacity;
}
void Synchronize(uint64_t bridge){if(receiptBridge!=bridge){receipt={};requested=moved=0;receiptBridge=bridge;cache={};}}
bool Pull(const TrainerContext& c,unsigned maximum,uint32_t nonce){
    if(busy)return false;
    if(!command_challenge::Identity(c))return false;
    Synchronize(command_challenge::bridge);
    if(nonce&&receipt.nonce==nonce&&receipt.outcome!=script_expansion::Never)return requested==maximum&&receipt.outcome==script_expansion::Completed;
    script_expansion::Next(receipt,nonce);requested=maximum;moved=0;receipt.outcome=script_expansion::Rejected;cache.valid=false;
    if(maximum<1||maximum>Maximum||!command_challenge::Identity(c)||!script_expansion::Controlled(c))return false;
    HANDLE mutex=reinforcement::MutexLock();if(!mutex)return false;
    uint64_t generation=0;bool success=false;busy=true;const uint32_t epoch=resetEpoch;
    __try{
        Observation o{};if(!Read(c,o,maximum)||!o.selected)__leave;
        generation=Pin(c);if(!generation||!Same(c,o,generation,epoch))__leave;
        receipt.outcome=script_expansion::Accepted;
        for(unsigned i=0;i<o.selected;++i){
#ifdef KH2_ORB_PULL_TESTS
            if(testBeforeWrite)testBeforeWrite(i);
#endif
            if(!script_expansion::Same(o.scene,c)){receipt.outcome=script_expansion::SceneEnded;__leave;}
            if(!Same(c,o,generation,epoch)){receipt.outcome=script_expansion::Changed;__leave;}
            // Re-prove complete pool ownership immediately before each write.
            // At most 32*256 entries, and only for an explicit one-shot command.
            Observation current{};current.pool=o.pool;current.pickup=o.pickup;
            if(!Scan(c,current,0)){receipt.outcome=script_expansion::Changed;__leave;}
            const Entry& e=o.entries[i];Entry candidate{};
            if(memcmp(reinterpret_cast<void*>(e.node),e.bytes,sizeof(e.bytes))||
                !Eligible(c,current.pool,e.node,current.pickup,candidate)||memcmp(&candidate.destination,&e.destination,sizeof(e.destination))){
                receipt.outcome=script_expansion::Changed;__leave;}
            memcpy(reinterpret_cast<void*>(e.node),&e.destination,sizeof(e.destination));++moved;
        }
        receipt.outcome=script_expansion::Completed;success=true;
    }__finally{
        if(receipt.outcome==script_expansion::Accepted)receipt.outcome=script_expansion::Changed;
        Unpin(generation);busy=false;reinforcement::MutexUnlock(mutex);
    }
    return success;
}
bool Handle(const TrainerContext& c,unsigned slot,const double args[8],TrainerResult& result){
    if(slot<First||slot>Last)return false;result={1,L"This orb observation is read-only."};if(slot!=First)return true;
    result={2,L"Choose 1 to 32 existing orbs; the request token must be an unsigned integer."};
    if(!args||!IsInteger(args[0],1,Maximum)||!IsInteger(args[1],0,4294967295.0))return true;
    for(unsigned i=2;i<8;++i)if(args[i]!=0)return true;
    const bool okay=Pull(c,static_cast<unsigned>(args[0]),static_cast<uint32_t>(args[1]));
    result={okay?0:3,okay?L"Existing settled orbs moved to the player's pickup point. Ordinary game pickup rules still decide their effect.":
        L"Orb movement was not confirmed. It needs distant settled ordinary orbs, stable controlled gameplay and an idle native prize worker group. No automatic retry."};return true;
}
void Snapshot(const TrainerContext& c){
    uintptr_t manager=0,pool=0;const bool identity=command_challenge::Identity(c),quick=!busy&&Quick(c,manager,pool);
    if(identity&&!busy)Synchronize(command_challenge::bridge);
    if(!quick)cache={};
    else if(!cache.known||!script_expansion::Same(cache.scene,c)||manager!=cache.manager||pool!=cache.pool||
        DWORD(script_expansion::Now()-cache.at)>=500){
        cache={true,false,script_expansion::Now(),script_expansion::Capture(c),manager,pool,0};HANDLE mutex=reinforcement::MutexLock();
        if(mutex){__try{Observation o{};if(Read(c,o,0))cache={true,true,script_expansion::Now(),o.scene,manager,pool,o.eligible};}
            __finally{reinforcement::MutexUnlock(mutex);}}
    }
    SnapshotValue(931,cache.valid?cache.eligible:0);SnapshotValue(935,cache.valid&&cache.eligible?1:0);
    SnapshotValue(932,receipt.serial);SnapshotValue(933,receipt.outcome);SnapshotValue(934,receipt.nonce);
    SnapshotValue(936,requested);SnapshotValue(937,moved);
    SnapshotValue(938,identity?static_cast<uint32_t>(command_challenge::bridge):0);
    SnapshotValue(939,identity?static_cast<uint32_t>(command_challenge::bridge>>32):0);
}
void Reset(){++resetEpoch;cache={};if(receipt.outcome==script_expansion::Accepted)receipt.outcome=script_expansion::Changed;}
}
bool OrbPullHandle(const TrainerContext& c,unsigned slot,const double args[8],TrainerResult& r){return orb_pull::Handle(c,slot,args,r);}
void OrbPullTick(const TrainerContext&){ /* No retained orb pointers or frame work. */ }
void OrbPullSnapshot(const TrainerContext& c){orb_pull::Snapshot(c);}
void OrbPullReset(const TrainerContext&){orb_pull::Reset();}
void OrbPullCapabilities(){for(unsigned i=orb_pull::First;i<=orb_pull::Last;++i)SupportCapability(i);}
