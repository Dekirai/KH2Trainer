// Included inside combat_expansion. Queued target addresses are identity tokens;
// dereferences always use a freshly validated live target and status generation.
bool LivingActor(uintptr_t actor,uintptr_t& status) {
    status=0;
    if(!actor||!drive_features::Range(actor,3408)||!combat::Listed(actor)||
        (Field<unsigned>(actor,288)&0x10080000)||(Field<unsigned>(actor,2488)&4))return false;
    status=Field<uintptr_t>(actor,1472);
    return player_role::AllocatedStatus(status)&&DecodePacked(Field<uint32_t>(status,616))==actor&&
        Field<int>(status,0)>0&&!Field<unsigned>(status,592)&&!Field<unsigned>(status,620);
}
bool FallbackEnemy(const TrainerContext& c,combat::Target& enemy) {
    if(!combat::GetTarget(c,enemy,true)||!player_role::AllocatedStatus(enemy.status)||
        Field<int>(enemy.actor,3064+12)!=1)return false;
    const uintptr_t object=DecodePacked(Field<unsigned>(enemy.actor,8));
    if(!drive_features::Range(object,96)||Field<BYTE>(object,74)==1)return false;
    if(Field<unsigned>(enemy.actor,288)&0x1800)return true;
    // The native manager getter mutates PRNG state. An entirely empty manager
    // proves the fallback branch without invoking that getter during inspection.
    for(unsigned i=0;i<8;++i)if(At<uintptr_t>(0x2A16370+16*i+8))return false;
    return true;
}
unsigned Allies(const TrainerContext& c,uint32_t (&packed)[2]) {
    packed[0]=packed[1]=0;unsigned mask=0;
    for(unsigned i=0;i<2;++i){const uintptr_t ally=At<uintptr_t>(0x2A239B0+8*i);uintptr_t status=0;
        if(ally==c.player||!LivingActor(ally,status)||Field<int>(ally,1244)!=1)continue;
        packed[i]=Field<uint32_t>(status,616);mask|=1u<<i;}
    return mask;
}
unsigned DistractionMask(const TrainerContext& c) {
    combat::Target enemy{};uint32_t packed[2]{};
    return FallbackEnemy(c,enemy)?Allies(c,packed):0;
}
void ProcessDistraction(const TrainerContext& c) {
    if(!StillPending(c))return;
    combat::Target enemy{};uint32_t packed[2]{};const unsigned mask=Allies(c,packed);
    const unsigned choice=pending.choice?pending.choice:((mask&1)?1:2);
    if(!FallbackEnemy(c,enemy)||choice<1||choice>2||!(mask&(1u<<(choice-1)))||
        !Writable(reinterpret_cast<void*>(enemy.actor+3392),4)||!Writable(reinterpret_cast<void*>(enemy.actor+3064),16)){
        Finish(Rejected,Unavailable);return;}
    // Native 411300 also changes the kill/reward attribution link at+3384.
    // Use only its independently consumed fallback link, then the mode1
    // selector already used by this enemy. Never replace attribution.
    Field<uint32_t>(enemy.actor,3392)=packed[choice-1];
#ifdef KH2_COMBAT_EXPANSION_TESTS
    Field<uint32_t>(enemy.actor,3064)=packed[choice-1];Field<unsigned>(enemy.actor,3068)=0;
    Field<unsigned>(enemy.actor,3072)=0;Field<unsigned>(enemy.actor,3076)=1;
#else
    using SelectFn=void(__fastcall*)(uintptr_t,int,uintptr_t);
    reinterpret_cast<SelectFn>(g_base+0x3BE2B0)(enemy.actor+3064,1,enemy.actor);
#endif
    const bool selected=Field<uint32_t>(enemy.actor,3064)==packed[choice-1]&&Field<unsigned>(enemy.actor,3076)==1;
    Finish(selected?Submitted:Rejected,selected?Ready:NativeRefused,choice);
}
struct Contacts { uintptr_t entries[2048]{};unsigned count=0; };
#ifdef KH2_COMBAT_EXPANSION_TESTS
unsigned testContactVisits=0;
#endif
bool ReadContacts(Contacts& out) {
    out={};if(!At<BYTE>(0x2A24B58))return false;
#ifdef KH2_COMBAT_EXPANSION_TESTS
    ++testScans;
#endif
    uintptr_t node=At<uintptr_t>(0x2A24B40),anchor=node;
    unsigned power=1,length=0;
    while(node){if(out.count==_countof(out.entries)||!drive_features::Range(node,200))return false;
#ifdef KH2_COMBAT_EXPANSION_TESTS
        ++testContactVisits;
#endif
        out.entries[out.count++]=node;
        const uint32_t packed=Field<uint32_t>(node,196);node=DecodePacked(packed);
        // A nonzero encoded link with a missing region is not a terminator:
        // accepting it would skip unknown contacts and their owner aliases.
        if(packed&&!node)return false;
        // Brent's checkpoint detects cycles with one validated link read per
        // node and constant auxiliary storage. The 2048-node limit also bounds
        // malformed chains; no repeated prefix scan occurs during publication.
        if(node&&node==anchor)return false;
        if(++length==power){anchor=node;power*=2;length=0;}
    }
    return (!out.count&&!At<uintptr_t>(0x2A24B48))||(out.count&&out.entries[out.count-1]==At<uintptr_t>(0x2A24B48));
}
bool OwnedAttack(uintptr_t object,const combat::Target& enemy,const Contacts& contacts) {
    if(!drive_features::Range(object,728)||Field<uintptr_t>(object,0)!=g_base+0x5CE6C0||
        (Field<unsigned>(object,8)&0x800)||DecodePacked(Field<uint32_t>(object,12))!=enemy.actor||
        DecodePacked(Field<uint32_t>(object,16))!=enemy.actor)return false;
    const uintptr_t owner=Field<uintptr_t>(object,720);
    if(owner<enemy.actor+3104||owner>enemy.actor+3104+7*16||((owner-enemy.actor-3104)%16)||
        Field<uintptr_t>(owner,0)!=object||!Writable(reinterpret_cast<void*>(owner),8))return false;
    for(unsigned i=0;i<8;++i){const uintptr_t cell=enemy.actor+3104+16*i;
        if(cell!=owner&&Field<uintptr_t>(cell,0)==object)return false;}
    // A retired predecessor sharing this cell would later clear it. Reject
    // the alias rather than repair links that belong to native bookkeeping.
    unsigned matches=0;
    for(unsigned i=0;i<contacts.count;++i){const uintptr_t node=contacts.entries[i];
        if(node==object)++matches;
        if(node!=object&&Field<uintptr_t>(node,0)==g_base+0x5CE6C0&&
            (!drive_features::Range(node,728)||Field<uintptr_t>(node,720)==owner))return false;}
    if(matches!=1)return false;
    const uintptr_t second=DecodePacked(Field<uint32_t>(object,20));uintptr_t secondStatus=0;
    if(second&&!LivingActor(second,secondStatus))return false;
    const unsigned refs=Field<unsigned>(enemy.actor,1464);
    if(refs<(second==enemy.actor?2u:1u)||refs>1000000)return false;
    return !second||(Field<unsigned>(second,1464)>0&&Field<unsigned>(second,1464)<=1000000);
}
unsigned AttackCandidates(const TrainerContext& c) {
    combat::Target enemy{};Contacts contacts{};
    if(!combat::GetTarget(c,enemy,true)||!player_role::AllocatedStatus(enemy.status))return 0;
    bool hasObject=false;
    for(unsigned i=0;i<8;++i)if(Field<uintptr_t>(enemy.actor,3104+16*i)){hasObject=true;break;}
    if(!hasObject||!ReadContacts(contacts))return 0;
    unsigned count=0;
    // Only eight live manager cells can be admitted. Iterate these cells, not
    // every contact against every other contact (avoids quadratic idle work).
    for(unsigned i=0;i<8;++i){const uintptr_t object=Field<uintptr_t>(enemy.actor,3104+16*i);
        if(object&&OwnedAttack(object,enemy,contacts))++count;}
    return count;
}
bool ContactTaskCurrent() {
    const uintptr_t manager=At<uintptr_t>(0x716868);
    if(!drive_features::Range(manager,72))return false;
    const uintptr_t task=Field<uintptr_t>(manager,32);
    return drive_features::Range(task,152)&&Field<uintptr_t>(task,88)==manager&&
        Field<uintptr_t>(task,0)==g_base+0x3CFF40&&Field<unsigned>(task,96)==1&&
        Field<int>(task,100)==21000&&!Field<uintptr_t>(task,112);
}
bool BeforeAttack(uintptr_t object,uintptr_t returnAddress) {
    if(pending.kind!=RetireAttack||returnAddress!=g_base+0x3D0005||!ContactTaskCurrent())return false;
    const TrainerContext c=MakeTrainerContext();
    if(!StillPending(c))return false;
    combat::Target enemy{};Contacts contacts{};
    if(!combat::GetTarget(c,enemy,true)||!player_role::AllocatedStatus(enemy.status)||!ReadContacts(contacts)||
        !OwnedAttack(object,enemy,contacts))return false;
    if(enemy.actor!=pending.target||enemy.status!=pending.targetStatus||Field<int>(enemy.status,612)!=pending.targetGeneration){
        Finish(SceneChanged,BindingChanged);return false;}
    // The native contact consumer has already saved this object's next link.
    // At this exact callsite, the verified destructor replaces its normal
    // update branch, with no intervening Actor update or cached owner pointer.
    Finish(Submitted,Ready,1);return true;
}
void __fastcall AttackFrame(uintptr_t object,uintptr_t workspace) {
    const uintptr_t returnAddress=reinterpret_cast<uintptr_t>(_ReturnAddress());bool retire=false;
    __try{if(AttackOwned(reinterpret_cast<uintptr_t>(AttackFrame)))retire=BeforeAttack(object,returnAddress);}
    __except(EXCEPTION_EXECUTE_HANDLER){Finish(Rejected,BindingChanged);}
    if(retire){
        using DestroyFn=uintptr_t(__fastcall*)(uintptr_t,unsigned char);
#ifdef KH2_COMBAT_EXPANSION_TESTS
        testDestroy(object,1);
#else
        reinterpret_cast<DestroyFn>(g_base+0x40F4C0)(object,1);
#endif
        return;
    }
    AttackFn original=reinterpret_cast<AttackFn>(g_base+0x40F610);
#ifdef KH2_COMBAT_EXPANSION_TESTS
    original=testAttack;
#endif
    original(object,workspace);
}
