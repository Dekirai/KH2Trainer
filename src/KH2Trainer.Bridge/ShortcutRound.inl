#pragma once
// Menu 5 only. Use the existing FIELD_COMMAND callback and restore each owned
// byte before returning to the caller. Never edit the user's saved slots here.
namespace shortcut_round {
using shortcut_planner::Reading;
namespace combatMenu=combat_expansion;
constexpr uintptr_t Controller=0x2A10620, List=Controller+680, Saved=0x9ACFA8;
enum Mode:unsigned { Off, Swap, Lock };
struct Binding {
    Reading data{};
    uint64_t generation=0, instance=0;
    uintptr_t pad=0;
    DWORD sampled=0;
};
Binding offer{};
uint64_t token=0,serial=0;
struct Round {
    Binding target{};
    Mode mode=Off;
    unsigned pair=0;
    uint64_t owner=0;
    DWORD started=0,last=0;
    bool effective=false, invalid=false, checked=false;
} current;
bool inside=false;
void Capabilities() { SupportCapability(672); for(unsigned i=674;i<=679;i++) SupportCapability(i); }
// The immutable menu functions, mask table and list builder are checked once
// by shortcut_planner::Stable, before either Snapshot or acquisition.
bool MenuCallbacks() {
    return At<uintptr_t>(0x5C4C68+16)==g_base+0x3F29E0 &&
        At<uintptr_t>(0x5C4C68+32)==g_base+0x3F22E0;
}
bool Usable(const Reading& data,const BYTE status[4],Mode mode,unsigned pair) {
    auto usable=[&](unsigned i){return data.active[i] && data.amount[i] && status[i]<4;};
    if(mode==Lock && pair==0) return usable(0)||usable(1)||usable(2)||usable(3);
    const unsigned a=pair/4,b=pair%4;
    return mode==Swap && a<b && usable(a) && usable(b) && data.active[a]!=data.active[b];
}
bool Free() {
    return command_challenge::lease.state==command_challenge::Idle && !combatMenu::pending.kind &&
        !drive_features::trainerFormInFlight && drive_features::queue.phase==drive_features::Idle;
}
bool RoundReady(const TrainerContext& c,const gameplay_state::State& game,const Reading& data) {
    const auto& s=data.spells;
    return game.controllable && game.role==player_role::Sora && game.form==0 && !game.blockers &&
        !s.roxas && !s.form && s.mode==1 && Free() && !At<WORD>(Controller+2590) &&
        drive_features::AllowedThread() && magic_planner::Scene(c,s) && PlayerLiving(c);
}
bool Bound(const TrainerContext& c,const Binding& b,uint64_t generation) {
    const auto& s=b.data.spells;
    return generation && generation==b.generation && b.instance && b.instance==actor_lifetime::BridgeInstance() &&
        c.base==g_base && c.player && c.player==s.actor && c.status && c.status==s.status &&
        At<uintptr_t>(0x2A105D0)==c.player && At<uintptr_t>(0x9BA920)==s.heap && At<uintptr_t>(0x716868)==s.field &&
        At<uintptr_t>(0x2A17180)==s.actors && At<uintptr_t>(0x2A0FF68)==s.map &&
        At<uintptr_t>(0x2A161E8)==s.commands && At<uintptr_t>(0x2A25370)==s.items &&
        At<uintptr_t>(0x2A23C68)==s.magic && !memcmp(&At<BYTE>(0x717008),s.room,sizeof s.room) &&
        b.pad && At<uintptr_t>(Controller+2792)==b.pad && At<uintptr_t>(Controller+2784)==c.player &&
        At<uintptr_t>(Controller+3128)==c.player && !memcmp(&At<WORD>(Saved),b.data.saved,8) &&
        !At<BYTE>(0x9ACDD4) && !combat::Field<unsigned>(c.player,3552) && combat::Field<int>(c.status,0)>0;
}
void Reset() {
    token=0;
    if(!combatMenu::Thread()) return;
    if(inside) { current.invalid=true; return; }
    if(current.mode!=Off) {
        combatMenu::shortcutFilter=nullptr;
        current={};
        shortcut_planner::challengeRunning=false;
        combatMenu::Cleanup();
    }
}
bool Alive(const TrainerContext& c,uint64_t generation) {
    return current.mode!=Off && !current.invalid && combatMenu::Thread() && MenuCallbacks() && combat::HostFresh() && Free() &&
        DWORD(GetTickCount()-current.started)<(current.owner?900000u:30000u) &&
        combatMenu::CommandOwned(reinterpret_cast<uintptr_t>(combatMenu::CommandFrame)) &&
        Bound(c,current.target,generation);
}
void Tick(const TrainerContext& c,uint64_t generation) {
    if(current.mode!=Off && !Alive(c,generation)) Reset();
}
struct Temporary {
    struct ByteChange { unsigned index; WORD command; BYTE offset,prior,applied; } changes[4]{};
    unsigned count=0;
    void Set(unsigned i,BYTE offset,BYTE value) {
        const uintptr_t row=List+20+12*i;
        BYTE& field=At<BYTE>(row+offset);
        changes[count++]={i,At<WORD>(row+2),offset,field,value};
        field=value;
    }
    void Restore() {
        while(count) {
            const auto& ch=changes[--count];
            const uintptr_t row=List+20+12*ch.index;
            if(At<unsigned>(List)!=5 || At<uintptr_t>(List+8)!=g_base+Controller || At<unsigned>(List+16)!=4 ||
               At<WORD>(row+2)!=ch.command || At<BYTE>(row+ch.offset)!=ch.applied) { current.invalid=true; continue; }
            At<BYTE>(row+ch.offset)=ch.prior;
        }
    }
};
#ifdef KH2_SHORTCUT_ROUND_TESTS
uint64_t testGeneration=7;
#endif
bool Apply(Temporary& temp,bool edge) {
    const auto& b=current.target;
    const auto& data=b.data;
    const auto& s=data.spells;
    const TrainerContext c{g_base,s.actor,s.status,At<BYTE>(0x9BA8D0)==1};
#ifdef KH2_SHORTCUT_ROUND_TESTS
    const auto generation=testGeneration;
#else
    const auto generation=actor_lifetime::ObserveCurrent(c);
#endif
    if(!Alive(c,generation)) { current.invalid=true; return false; }
    BYTE status[4]{};
    if(DWORD(GetTickCount()-b.sampled)>500 || !RoundReady(c,gameplay_state::Inspect(c),data) ||
       !shortcut_planner::Runtime(g_base+Controller,data,status) || !Usable(data,status,current.mode,current.pair)) return false;
    // A validated idle callback establishes readiness. Only a button edge needs a temporary edit.
    if(!edge) return true;
    if(current.mode==Swap) {
        const unsigned a=current.pair/4, other=current.pair%4;
        temp.Set(a,6,BYTE(other+1)); temp.Set(other,6,BYTE(a+1));
    } else {
        for(unsigned i=0;i<4;i++) if(data.active[i] && status[i]<4) temp.Set(i,5,5);
    }
    return temp.count>0;
}
uintptr_t Filter(combatMenu::CommandFn original,uintptr_t controller) {
    if(inside || controller!=g_base+Controller || !combatMenu::Thread()) return original(controller);
    // Without a shortcut input edge, inspect at most once per 100 ms publication.
    const auto pad=current.target.pad;
    bool edge=false;
    __try { edge=pad && pad==At<uintptr_t>(Controller+2792) && (combat::Field<uint64_t>(pad,8)&0x0F000000ull); }
    __except(EXCEPTION_EXECUTE_HANDLER) { current.invalid=true; }
    if(!edge && current.checked) return original(controller);
    current.checked=true;
    Temporary temp{};
    inside=true;
    current.effective=false;
    uintptr_t result=0;
    bool changed=false;
    __try {
        __try { changed=Apply(temp,edge); }
        __except(EXCEPTION_EXECUTE_HANDLER) { current.invalid=true; temp.Restore(); }
        result=original(controller);
        if(changed) {current.last=GetTickCount();current.effective=true;}
    } __finally {
        temp.Restore();
        inside=false;
    }
    return result;
}

void Snapshot(const TrainerContext& c,const gameplay_state::State& game,uint64_t generation,const Reading& data) {
    const auto instance=actor_lifetime::BridgeInstance();
    if(!instance || !combatMenu::Thread()) { token=0; return; }
    BYTE status[4]{};
    const bool ready=generation && data.spells.actor && MenuCallbacks() && RoundReady(c,game,data) &&
        shortcut_planner::Runtime(g_base+Controller,data,status);
    const auto now=GetTickCount();
    bool effective=false;
    if(current.mode!=Off) {
        token=0;
        current.checked=false;
        if(ready && Alive(c,generation) && !memcmp(current.target.data.active,data.active,sizeof data.active)) {
            current.target.data=data;
            current.target.sampled=now;
            effective=current.effective && DWORD(now-current.last)<=250 && Usable(data,status,current.mode,current.pair);
        } else {
            // A rejected sample supersedes the last good one immediately.
            current.effective=false;
            current.target.sampled=now-501;
        }
    } else if(ready && !combatMenu::commandHookBase && !combatMenu::attackHookBase &&
              At<uintptr_t>(combatMenu::CommandSlot)==g_base+0x3F2470 && Usable(data,status,Lock,0)) {
        const auto pad=At<uintptr_t>(Controller+2792);
        if(!token || !Bound(c,offer,generation) || !shortcut_planner::Same(offer.data,data) || DWORD(now-offer.sampled)>1000)
            do {token=(instance+0x831225300000ull+(++serial))&magic_planner::TicketMask;} while(!token);
        offer={data,generation,instance,pad,now};
        SnapshotValue(679,double(token));
    } else token=0;
    const unsigned source=current.mode==Off?0:(current.owner?2:1);
    SnapshotValue(674,unsigned(current.mode)|((current.pair/4)<<2)|((current.pair%4)<<4)|(effective?64u:0u)|(source<<8));
    SnapshotValue(675,uint32_t(current.owner)); SnapshotValue(676,uint32_t(current.owner>>32));
    SnapshotValue(677,uint32_t(instance)); SnapshotValue(678,uint32_t(instance>>32));
}
void Handle(const TrainerContext& c,uint64_t generation,bool twitch,const double a[8],TrainerResult& result) {
    result={45,L"Invalid shortcut request or an earlier challenge still owns the buttons."};
    if(!a || !combatMenu::Thread() || inside) return;
    const auto instance=actor_lifetime::BridgeInstance();
    uint64_t owner=0;
    if(twitch) {
        if(!IsInteger(a[0],0,1) || !IsInteger(a[1],1,2)) return;
        for(unsigned i=2;i<=5;++i) if(!IsInteger(a[i],0,4294967295.0)) return;
        owner=uint32_t(a[2])|(uint64_t(uint32_t(a[3]))<<32);
        const uint64_t bridge=uint32_t(a[4])|(uint64_t(uint32_t(a[5]))<<32);
        if(!owner || !bridge || bridge!=instance) return;
    } else {
        if(!IsInteger(a[0],0,2)) return;
        for(unsigned i=3;i<8;i++) if(a[i]!=0) return;
    }
    const double request=a[twitch?6:1], value=a[twitch?7:2];
    if(!IsInteger(value,0,15) || !IsInteger(request,0,double(magic_planner::TicketMask))) return;
    const Mode mode=Mode(unsigned(a[twitch?1:0]));
    const unsigned pair=unsigned(value);
    if(mode==Swap ? pair/4>=pair%4 : pair!=0) return;
    if(!a[0]) {
        if(request!=0 || (!twitch && current.owner)) return;
        if(!twitch || (owner==current.owner && current.mode==mode && current.pair==pair && instance==current.target.instance)) Reset();
        result={0,L"Shortcut release processed. Other owners are unaffected."}; return;
    }
    if(!token || request!=double(token) || current.mode!=Off) return;
    token=0;
    result={46,L"Shortcut choice expired. Check base Sora and the current usable commands."};
    const auto game=gameplay_state::Inspect(c);
    magic_planner::Reading spells{};
    Reading data{};
    BYTE status[4]{};
    if(!instance || !generation || DWORD(GetTickCount()-offer.sampled)>1000 ||
       !Bound(c,offer,generation) || !magic_planner::Stable(c,game,spells) ||
       !shortcut_planner::Stable(c,spells,data) || !shortcut_planner::Same(data,offer.data) ||
       !MenuCallbacks() || !RoundReady(c,game,data) || !shortcut_planner::Runtime(g_base+Controller,data,status) ||
       !Usable(data,status,mode,pair) || combatMenu::commandHookBase || combatMenu::attackHookBase ||
       combatMenu::shortcutFilter || At<uintptr_t>(combatMenu::CommandSlot)!=g_base+0x3F2470) return;
    gameplay_state::commandFrameHookOwned=combatMenu::CommandOwned;
    if(!combatMenu::SwapHook(combatMenu::CommandSlot,g_base+0x3F2470,reinterpret_cast<uintptr_t>(combatMenu::CommandFrame),
                             combatMenu::commandHookBase,true)) { combatMenu::Cleanup(); return; }
    current={offer,mode,pair,owner,GetTickCount(),0,false,false};
    current.target.sampled=current.started;
    combatMenu::shortcutFilter=Filter;
    shortcut_planner::challengeRunning=true;
    shortcut_planner::token=0;
    result={0,L"Shortcut challenge started. Your saved layout is unchanged."};
}
}
