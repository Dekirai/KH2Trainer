// Single-use promotions are authorized on the game thread. The UI never chooses
// an EXP amount or a save address. A ticket expires on a scene or owner change.
namespace training_gifts {
constexpr unsigned Drive=174, Summon=175;
constexpr uint64_t Mask=(1ull<<52)-1;
struct Identity {
    uint64_t generation, instance;
    uintptr_t actor, status, heap, field, actors, map, levels, summons, items;
    unsigned form, mode, owned, level;
    BYTE room[10];
};
Identity target{};
uint64_t token=0, serial=0;
DWORD sampled=0;

bool SameScene(const TrainerContext& c, uint64_t generation) {
    return generation && generation==target.generation && c.sceneReady &&
        c.player==target.actor && c.status==target.status && c.base==g_base &&
        !drive_features::trainerFormInFlight && drive_features::queue.phase==drive_features::Idle &&
        !At<uintptr_t>(0x2AE9FA8) && !At<uintptr_t>(0x9BA928) && !At<BYTE>(0x9BA8D1) &&
        At<uintptr_t>(0x9BA920)==target.heap && At<uintptr_t>(0x716868)==target.field &&
        At<uintptr_t>(0x2A17180)==target.actors && At<uintptr_t>(0x2A0FF68)==target.map &&
        !memcmp(&At<BYTE>(0x717008),target.room,sizeof(target.room)) &&
        PlayerField<unsigned>(c.player,3552)==target.form && PlayerField<BYTE>(c.status,431)==target.mode;
}
void Expire(const TrainerContext& c, uint64_t generation) {
    if(token && (!SameScene(c,generation) || DWORD(GetTickCount()-sampled)>1000)) token=0;
}
unsigned Count(unsigned bits) {
    unsigned n=0;
    for(;bits;bits&=bits-1) ++n;
    return n;
}
bool Eligible(const TrainerContext& c, const gameplay_state::State& game, uint64_t generation,
              const form_training::Reading& data, Identity& id, unsigned& amount) {
    if (!generation || !actor_lifetime::BridgeInstance() || !game.controllable || !game.known ||
        game.blockers || game.role!=player_role::Sora || game.form<0 || game.form>5 ||
        !PlayerLiving(c) || !drive_features::AllowedThread() || drive_features::queue.phase!=drive_features::Idle ||
        At<uintptr_t>(0x2AE9FA8) || At<BYTE>(0x9ACDD4)!=game.form ||
        DecodePacked(PlayerField<uint32_t>(c.status,616))!=c.player ||
        DecodePacked(PlayerField<uint32_t>(c.status,620))!=progression::Character(c,1) ||
        !At<uintptr_t>(0x9BA920) || !At<uintptr_t>(0x716868) || !At<uintptr_t>(0x2A17180)) return false;
    const unsigned form=unsigned(game.form), mode=PlayerField<BYTE>(c.status,431);
    if(form) {
        if(drive_features::trainerFormInFlight || mode!=2 || !PlayerFormSave(c) ||
           !PlayerGaugeValid(c) || PlayerField<float>(c.status,436)<=0) return false;
    } else {
        if((mode!=1 && mode!=3) || PlayerField<uint32_t>(c.status,596)) return false;
        // A confirmed base state ends a trainer-initiated form, even after the host was disconnected.
        drive_features::trainerFormInFlight=false;
    }
    const unsigned header=unsigned(data.words[0]>>39), owned=header&511u;
    if(!(header&4096) || !(owned & (form ? 1u<<(form+3) : 15u))) return false;
    const unsigned cap=form ? 2+Count(owned>>4) : (owned&15u)==15 ? 7 : 2+Count(owned&15);
    const unsigned packed=unsigned((data.words[form/3]>>(13*(form%3)))&8191u);
    const unsigned level=packed&7u, exp=packed>>3;
    if(!level || level>=cap || level>=7) return false;
    const auto& row=form_training::Expected[form][level-1];
    if(exp>=row.exp) return false;
    amount=row.exp-exp;
    id.generation=generation; id.instance=actor_lifetime::BridgeInstance();
    id.actor=c.player; id.status=c.status; id.heap=At<uintptr_t>(0x9BA920);
    id.field=At<uintptr_t>(0x716868); id.actors=At<uintptr_t>(0x2A17180);
    id.map=data.map; id.levels=data.levels; id.summons=data.summons; id.items=data.items;
    id.form=form; id.mode=mode; id.owned=owned; id.level=level;
    memcpy(id.room,&At<BYTE>(0x717008),sizeof(id.room));
    return true;
}
bool Same(const Identity& a, const Identity& b) {
    return a.generation==b.generation && a.instance==b.instance && a.actor==b.actor && a.status==b.status &&
           a.heap==b.heap && a.field==b.field && a.actors==b.actors && a.map==b.map && a.levels==b.levels &&
           a.summons==b.summons && a.items==b.items && a.form==b.form && a.mode==b.mode &&
           a.owned==b.owned && a.level==b.level && !memcmp(a.room,b.room,sizeof(a.room));
}
void Publish(const TrainerContext& c,const gameplay_state::State& game,uint64_t generation,
             const form_training::Reading& data) {
    Identity live{}; unsigned amount=0;
    if(!Eligible(c,game,generation,data,live,amount)) { token=0; return; }
    Expire(c,generation);
    if(!token || !Same(live,target)) {
        target=live;
        do { token=(live.instance + ++serial)&Mask; } while(!token);
    }
    sampled=GetTickCount();
    SnapshotValue(live.form ? Drive : Summon,static_cast<double>(token));
}
void Snapshot(const TrainerContext& c, const gameplay_state::State& game) {
    form_training::Reading data{};
    if(!form_training::Snapshot(c,game,&data) || !game.controllable) { token=0; return; }
    Publish(c,game,actor_lifetime::ObserveCurrent(c),data);
}

// Native growth replaces the previous rank in-place. Avoid advancing a modified
// save whose predecessor slot is gone, duplicated or unable to hold the grant.
bool RewardsFit(const TrainerContext& c,const Identity& id) {
    if(!id.form) return true;
    const auto& next=form_training::Expected[id.form][id.level];
    const uintptr_t sora=progression::Character(c,1), form=PlayerFormSave(c);
    progression::ItemTable items{};
    if(!form || !progression::Items(c,items)) return false;
    const auto valid=[&](unsigned item){ return progression::AbilityItem(progression::FindItem(items,item)); };
    const auto copies=[](uintptr_t data,unsigned start,unsigned count,unsigned item) {
        unsigned n=0;
        for(unsigned i=0;i<count;++i) if((PlayerField<WORD>(data,start+2*i)&0x7fffu)==item) ++n;
        return n;
    };
    if(next.grant) return valid(next.grant) && copies(sora,84,80,0)>0;
    const auto& growth=form_training::Growth[id.form-1];
    const unsigned previous=next.growth-1, oldSora=growth[previous-1];
    return valid(growth[previous]) && valid(growth[next.growth]) &&
        copies(form,8,24,growth[previous])==1 && !copies(form,8,24,growth[next.growth]) &&
        (oldSora ? copies(sora,84,80,oldSora)==1 : copies(sora,84,80,0)>0) &&
        !copies(sora,84,80,growth[previous]);
}
void Handle(const TrainerContext& c,const gameplay_state::State& game,uint64_t generation,unsigned slot,
            const double args[8],TrainerResult& result) {
    result={31,L"Training target expired. Check the current form, level, controls and EXP rules."};
    Expire(c,generation);
    if(!token || (slot!=Drive && slot!=Summon) || slot!=(target.form?Drive:Summon) ||
       args[0]!=static_cast<double>(token) || args[1]!=target.form || args[2]!=target.level) return;
    for(unsigned i=3;i<8;i++) if(args[i]!=0) return;
    // Consume first. A rejection or a lost response must never replay this grant.
    token=0;
    form_training::Reading first{},last{}; Identity live{}; unsigned amount=0;
    if(!form_training::Read(c,game.form,first) || !Eligible(c,game,generation,first,live,amount) ||
       !Same(live,target)) return;
    if(!RewardsFit(c,live)) {
        result={32,L"Missing growth ability or free ability slot. No EXP was granted."}; return;
    }
    if(!form_training::Read(c,game.form,last) || memcmp(&first,&last,sizeof(first)) ||
       !SameScene(c,generation)) return;
    double grant[8]{static_cast<double>(amount)};
    // Keep every guard of the existing 1030 / 1031 command. The only write is
    // through KH2's original EXP function, synchronously on the update thread.
    if(!PlayerHandle(c,live.form ? 31 : 30,grant,result) || result.code) return;
    const auto record=form_training::FormRecords + (live.form ? (live.form-1)*56 : 0);
    if(At<BYTE>(live.form?record+2:0x9ACDD6)!=live.level+1 || At<unsigned>(live.form?record+4:0x9ACF94)!=0) {
        result={33,L"Expected level was not confirmed. Inspect the save before using another gift."}; return;
    }
    result={0, live.form ? L"Active Drive form gained one level." : L"Summons gained one level."};
}
}
