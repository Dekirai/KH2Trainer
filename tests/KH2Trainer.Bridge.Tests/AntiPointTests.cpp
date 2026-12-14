#define KH2DEV_PAYLOAD_TESTS
#include "../../src/KH2Trainer.Bridge/TrainerBridge.cpp"
#include <cstdio>
#include <limits>

namespace {
SharedState shared{};
unsigned checks = 0, failures = 0;
void Check(bool accepted, const char* name) {
    ++checks;
    if (!accepted) { ++failures; std::printf("FAIL: %s\n", name); }
}
}

int main() {
    using namespace anti_points;
    g_base = reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr, 0x2C00000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (!g_base) return 2;
    g_shared = &shared;
    TrainerContext c{g_base, g_base + 0x200000, g_base + 0x210000, true};
    gameplay_state::State state{};
    state.known = true; state.role = player_role::Sora; state.characterId = 1; state.form = 0;
    state.blockers = 0; state.controllable = true;
    const uintptr_t sora = progression::Character(c,1);
    At<uintptr_t>(0x2B0D720 + 8) = sora & ~uintptr_t(0x1ffffff);
    const auto packed = uint32_t(0x82000000u | (sora & 0x1ffffff));
    PlayerField<uint32_t>(c.status,592) = packed;
    constexpr uint64_t header = 0x0000003A4A32484BULL;
    At<uint64_t>(progression::SaveRva) = header;
    auto& counter = At<int32_t>(CounterRva);
    const auto command = [&](unsigned slot, double first, double extra = 0) {
        double args[8]{first, extra}; TrainerResult result{}; Handle(c,state,slot,args,result); return result.code;
    };
    const auto snapshot = [&] { ZeroMemory(shared.validValues,sizeof(shared.validValues)); Snapshot(c,state); };
    const auto valid = [&](unsigned slot) { return (shared.validValues[slot/64] & (uint64_t(1) << (slot%64))) != 0; };

    At<uint32_t>(CounterRva-4) = 0xabcdef10; At<uint32_t>(CounterRva+4) = 0x65743210;
    for (int initial : {0, 4, 5, 9}) {
        counter=initial; Check(command(RaiseSlot,0)==0 && counter==10, "lower native tier raised to ten");
        Check(command(RaiseSlot,0)!=0 && counter==10, "replayed wager at ten rejected");
    }
    for (int initial : {10,11,54,INT_MAX}) {
        counter=initial; snapshot();
        Check(valid(SetSlot) && shared.values[SetSlot]==initial, "natural value displayed without cap");
        Check(command(RaiseSlot,0)!=0 && counter==initial, "high natural counter preserved by wager");
    }
    for (int low : {0, 1, 4}) {
        counter = low;
        Check(command(ClearSlot,0) != 0 && counter == low, "ward preserves low points including a changed tier");
    }
    for (int high : {5, 9, 10, INT_MAX}) {
        counter = high;
        Check(command(ClearSlot,1) != 0 && command(ClearSlot,0,1) != 0 && counter == high, "ward rejects arguments");
        Check(command(ClearSlot,0) == 0 && counter == 0, "ward clears only an active ordinary risk tier");
        Check(command(ClearSlot,0) != 0 && counter == 0, "ward replay is refused");
    }
    for (int requested=0; requested<=10; ++requested) Check(command(SetSlot,requested)==0 && counter==requested, "manual absolute edit");
    for (double bad : {-1.0, 0.5, 11., std::numeric_limits<double>::quiet_NaN()})
        Check(command(SetSlot,bad)!=0 && counter==10,"out-of-range input rejected");
    counter=7;
    Check(command(SetSlot,3,1)!=0 && command(RaiseSlot,3)!=0 && command(RaiseSlot,0,1)!=0 && counter==7, "extra arguments rejected");
    Check(At<uint32_t>(CounterRva-4)==0xabcdef10 && At<uint32_t>(CounterRva+4)==0x65743210, "adjacent saved fields retained");
    snapshot(); Check(valid(MissionFactorSlot) && shared.values[MissionFactorSlot]==1, "no mission gives neutral factor");
    const auto mission = g_base + mission_features::kStorage, resource = g_base+0x220000;
    At<uintptr_t>(mission_features::kMission)=mission;
    At<uintptr_t>(mission_features::kDescriptor)=resource;
    *reinterpret_cast<uintptr_t*>(mission+8)=resource;
    constexpr BYTE factors[] = {0,1,3,255};
    for (BYTE factor : factors) {
        *reinterpret_cast<BYTE*>(resource+14)=factor; snapshot();
        Check(valid(MissionFactorSlot) && shared.values[MissionFactorSlot]==factor, "mission byte read, including zero and maximum");
    }
    At<uintptr_t>(mission_features::kDescriptor)=resource+8; snapshot();
    Check(!valid(MissionFactorSlot),"stale resource suppressed");
    At<uintptr_t>(mission_features::kMission)=g_base+0x230000; snapshot();
    Check(!valid(MissionFactorSlot),"foreign mission suppressed");
    const auto itemTable = g_base + 0x240000, parameters = g_base + 0x250000;
    At<uintptr_t>(0x2A25370) = itemTable;
    *reinterpret_cast<int*>(itemTable+4) = 1;
    auto* row = reinterpret_cast<BYTE*>(itemTable+8);
    *reinterpret_cast<uint16_t*>(row) = 29; row[2]=21; row[3]=1;
    *reinterpret_cast<uint16_t*>(row+18)=4;
    At<uintptr_t>(0x2AE5760) = parameters;
    auto param = [&](int n) -> float& { return *reinterpret_cast<float*>(parameters+n); };
    param(152)=3; param(156)=3; param(160)=75;
    using namespace final_unlock;
    auto& count = At<int32_t>(AttemptsRva);
    auto& ownership = At<BYTE>(progression::SaveRva + progression::Unique);
    const auto noFinal = [&] {
        snapshot();
        const int before = count;
        return !valid(AttemptsSlot) && !valid(ThresholdSlot) && !valid(BoostSlot) &&
               command(BoostSlot,0) != 0 && count == before;
    };
    count = 0; Check(noFinal(), "story requirement preserved"); At<uint32_t>(StoryWordRva)=StoryMask;
    const int thresholds[] = {3,9,27,75,75};
    for (int i=0;i<4;i++) {
        snapshot();
        Check(valid(AttemptsSlot) && shared.values[AttemptsSlot]==i && valid(ThresholdSlot) &&
              shared.values[ThresholdSlot]==thresholds[i] && valid(BoostSlot) &&
              shared.values[BoostSlot]==thresholds[i+1]-thresholds[i], "conditional Final threshold and improvement");
        const int before=count;
        Check(command(BoostSlot,1)!=0 && command(BoostSlot,0,1)!=0 && count==before, "Final boost takes no arguments");
        Check((command(BoostSlot,0)==0)==(i<3) && count==(i<3?i+1:i), "one step until the actual cap");
    }
    ownership=0x10; count=97; Check(noFinal() && count==97, "an owned Final Form keeps its actual experience"); ownership=0;
    count=INT_MAX; snapshot(); Check(valid(ThresholdSlot) && shared.values[ThresholdSlot]==75 && shared.values[BoostSlot]==0 &&
        command(BoostSlot,0)!=0 && count==INT_MAX, "saturated count cannot overflow");
    count=-1; Check(noFinal(),"invalid negative counter"); count=0;
    param(152)=0.5f; param(156)=2; param(160)=1.25f; snapshot();
    Check(valid(ThresholdSlot) && shared.values[ThresholdSlot]==0.5 && shared.values[BoostSlot]==0.5, "loaded parameters determine the actual threshold");
    param(156)=0.5f; snapshot(); Check(valid(ThresholdSlot) && shared.values[BoostSlot]==0 && command(BoostSlot,0)!=0, "descending curve never grants a negative boost");
    param(152)=std::numeric_limits<float>::quiet_NaN(); Check(noFinal(),"nonfinite threshold"); param(152)=3; param(156)=3; param(160)=75;
    row[3]=0; Check(noFinal(),"foreign ownership model"); row[3]=1;
    *reinterpret_cast<uint16_t*>(row+18)=256; Check(noFinal(),"ownership bit outside the save bitmap"); *reinterpret_cast<uint16_t*>(row+18)=4;
    At<uintptr_t>(0x2AE5760)=1; Check(noFinal(),"unreadable parameters"); At<uintptr_t>(0x2AE5760)=parameters;
    const auto reject = [&] { return command(SetSlot,1)!=0 && command(RaiseSlot,0)!=0 && command(ClearSlot,0)!=0 &&
        command(BoostSlot,0)!=0 && counter==7 && count==0; };
    for(auto role : {player_role::Roxas,player_role::Mickey,player_role::Other}) {
        state.role=role; snapshot(); Check(!valid(SetSlot) && reject(), "alternate playable character rejected");
    }
    state.role=player_role::Sora; state.form=1; Check(reject(), "Drive form rejected"); state.form=0;
    state.controllable=false; Check(reject(),"lost control or defeated player rejected"); state.controllable=true;
    state.known=false; Check(reject(),"unknown role rejected"); state.known=true;
    state.blockers=gameplay_state::Transition; snapshot(); Check(!valid(SetSlot) && reject(),"transition hides value and rejects mutation"); state.blockers=0;
    c.sceneReady=false; snapshot(); Check(!valid(SetSlot) && reject(),"unloaded scene rejected"); c.sceneReady=true;
    At<BYTE>(0x9ACDD4)=2; Check(reject(),"save and active base form mismatch rejected"); At<BYTE>(0x9ACDD4)=0;
    drive_features::queue.phase=drive_features::WaitingForBase; Check(reject(),"pending transformation rejected"); drive_features::queue.phase=drive_features::Idle;
    At<uintptr_t>(rescue_features::GameOverRva)=1; Check(reject(),"game over rejected"); At<uintptr_t>(rescue_features::GameOverRva)=0;
    PlayerField<uint32_t>(c.status,592)=0; snapshot(); Check(!valid(SetSlot) && reject(),"unbound Sora save rejected"); PlayerField<uint32_t>(c.status,592)=packed;
    At<uint64_t>(progression::SaveRva)=0; snapshot(); Check(!valid(SetSlot) && reject(),"invalid save header rejected"); At<uint64_t>(progression::SaveRva)=header;
    counter=-1; snapshot(); Check(!valid(SetSlot) && command(SetSlot,1)!=0 && command(RaiseSlot,0)!=0 && command(ClearSlot,0)!=0 && counter==-1,"negative saved counter rejected");
    VirtualFree(reinterpret_cast<void*>(g_base),0,MEM_RELEASE);
    std::printf("%u checks, %u failures. Synthetic memory only.\n",checks,failures);
    return failures ? 1 : 0;
}
