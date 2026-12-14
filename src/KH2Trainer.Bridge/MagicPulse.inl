#pragma once
// The three events operate only on Sora's current gauge. Never change the menu preferences here.
namespace magic_pulse {
#include "MagicTimerPin.inl"
using magic_planner::Reading;
constexpr unsigned Slot=666;
constexpr uintptr_t TimerRva=0x3C0DE0, DeltaRva=0x3D3CF0;
enum Action : unsigned { Gift, Half, Boost };
using Delta=unsigned (__fastcall*)(uintptr_t,int,BYTE);
using Timer=void (__fastcall*)(uintptr_t,float);
#ifdef KH2_MAGIC_PULSE_TESTS
Delta testDelta=nullptr;
Timer testTimer=nullptr;
#endif
magic_planner::Ticket target{};
uint64_t token=0, serial=0;

bool Applicable(unsigned action,const Reading& data) {
    if(!data.maximum || data.maximum>255 || data.mp>data.maximum) return false;
    switch(action) {
    case Gift: return data.duration==0 && data.remaining==0 && data.mp<data.maximum;
    case Half: return data.duration==0 && data.remaining==0 && data.mp>=2;
    case Boost: return data.mp==0 && data.remaining>=0.0001f && data.remaining<=data.duration &&
        data.duration<=15300 && double(data.remaining)*10>=data.duration;
    default: return false;
    }
}
bool Free() { return !g_playerEffects[1] && command_challenge::lease.mode!=command_challenge::Magic; }
bool Ready(const TrainerContext& c,const gameplay_state::State& game,const Reading& data) {
    return data.actor && !data.roxas && !data.form && data.mode==1 && !data.mapBlocked &&
        game.controllable && !game.blockers && game.role==player_role::Sora && Free() &&
        magic_planner::Scene(c,data) && player_health::Range(c.player,3556) &&
        PlayerField<uintptr_t>(c.player,1472)==c.status && !PlayerField<BYTE>(c.player,3416) &&
        player_health::Common(c) && player_health::CodeReady(2) &&
        player_health::Range(g_base+TimerRva,sizeof TimerCode) &&
        !memcmp(reinterpret_cast<const void*>(g_base+TimerRva),TimerCode,sizeof TimerCode);
}
bool Matches(const Reading& data) {
    return magic_planner::SameSelection(data,target.sample) && data.mp==target.sample.mp &&
        data.duration==target.sample.duration && data.remaining<=target.sample.remaining;
}
void Expire(const TrainerContext& c,uint64_t generation) {
    if(!token) return;
    if(!generation || target.generation!=generation || target.instance!=actor_lifetime::BridgeInstance() ||
       DWORD(GetTickCount()-target.sampled)>1000 || !Free() || !magic_planner::Scene(c,target.sample) ||
       PlayerField<int>(c.status,384)!=int(target.sample.mp) || PlayerField<int>(c.status,388)!=int(target.sample.maximum) ||
       PlayerField<float>(c.status,448)!=target.sample.duration ||
       PlayerField<float>(c.status,444)>target.sample.remaining || PlayerField<BYTE>(c.player,3416)) token=0;
}
void Snapshot(const TrainerContext& c,const gameplay_state::State& game,uint64_t generation,const Reading& data) {
    // Reuse the already cross-checked native sample. Do not hash the magic tables a second time each tick.
    Expire(c,generation);
    const auto instance=actor_lifetime::BridgeInstance();
    if(!generation || !instance || (!Applicable(Gift,data) && !Applicable(Half,data) && !Applicable(Boost,data)) ||
        !magic_pulse::Ready(c,game,data)) { token=0; return; }
    if(!token || !Matches(data)) {
        do { token=(instance+0x742ab01f00000ull+(++serial))&magic_planner::TicketMask; } while(!token);
    }
    target={data,generation,instance,GetTickCount()};
    SnapshotValue(Slot,static_cast<double>(token));
}
void Handle(const TrainerContext& c,const gameplay_state::State& game,uint64_t generation,
            const double args[8],TrainerResult& result) {
    result={40,L"MP request expired or no longer applies. Check the current gauge."};
    Expire(c,generation);
    if(!token || args[0]!=static_cast<double>(token)) return;
    token=0;
    if(!IsInteger(args[1],0,2)) return;
    for(unsigned i=2;i<8;i++) if(args[i]!=0) return;
    const auto action=static_cast<unsigned>(args[1]);
    Reading current{};
    if(!magic_planner::Stable(c,game,current) || !Matches(current) || !Applicable(action,current) ||
       !magic_pulse::Ready(c,game,current) || DWORD(GetTickCount()-target.sampled)>1000) return;
    const unsigned goal=action==Gift ? (current.maximum-current.mp<30 ? current.maximum : current.mp+30) :
        action==Half ? current.mp/2 : current.mp;
    const float left=action==Boost ? current.remaining*0.5f : 0.0f;
    if(PlayerField<int>(c.status,384)!=int(current.mp) || PlayerField<int>(c.status,388)!=int(current.maximum) ||
       PlayerField<float>(c.status,444)!=current.remaining || PlayerField<float>(c.status,448)!=current.duration) return;
    result={41,L"MP result not confirmed. Inspect the gauge before another action."};
    if(action==Boost) {
        // Positive, normal half avoids 3C0DE0's refill path. The original duration stays intact.
        Timer adjust=reinterpret_cast<Timer>(c.base+TimerRva);
#ifdef KH2_MAGIC_PULSE_TESTS
        adjust=testTimer;
        if(!adjust) return;
#endif
        adjust(c.status,-left);
    } else {
        // Effects off. A half always leaves >=1 MP, so the negative-balance branch is unreachable.
        Delta change=reinterpret_cast<Delta>(c.base+DeltaRva);
#ifdef KH2_MAGIC_PULSE_TESTS
        change=testDelta;
        if(!change) return;
#endif
        change(c.player,int(goal)-int(current.mp),0);
    }
    if(!magic_planner::Scene(c,current) || PlayerField<int>(c.status,384)!=int(goal) ||
       PlayerField<int>(c.status,388)!=int(current.maximum) || PlayerField<float>(c.status,444)!=left ||
       PlayerField<float>(c.status,448)!=current.duration) return;
    result={0,action==Boost ? L"Remaining MP recharge halved." :
        action==Gift ? L"MP gift applied up to the current maximum." : L"Current MP halved, rounded down."};
}
}
