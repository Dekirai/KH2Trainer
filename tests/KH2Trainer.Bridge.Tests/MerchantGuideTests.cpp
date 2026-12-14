#define KH2DEV_PAYLOAD_TESTS
#include "../../src/KH2Trainer.Bridge/TrainerBridge.cpp"
#include "../../src/KH2Trainer.Bridge/MerchantGuideFeatures.inl"
#include <cstdio>

namespace {
SharedState transport{};
unsigned checks=0, failures=0;
void Expect(bool ok,const char* text) { ++checks; if(!ok){++failures; std::printf("FAIL: %s\n",text);} }
}

int main() {
    g_base=reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr,0x2C00000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
    if(!g_base)return 2;
    g_shared=&transport;
    TrainerContext c{g_base,g_base+0x200000,g_base+0x210000,true};
    gameplay_state::State state{};
    state.known=true; state.role=player_role::Sora; state.blockers=gameplay_state::Menu;
    const auto actorSave=progression::Character(c,1);
    At<uintptr_t>(0x2B0D720+8)=actorSave & ~uintptr_t(0x1ffffff);
    PlayerField<uint32_t>(c.status,592)=0x82000000u | uint32_t(actorSave & 0x1ffffff);
    At<uint64_t>(progression::SaveRva)=0x0000003A4A32484BULL;
    auto* flags=reinterpret_cast<uint32_t*>(g_base+0x9ABC40);
    constexpr unsigned slot=merchant_guide::StatusSlot;
    const auto sample=[&](){ZeroMemory(transport.validValues,sizeof(transport.validValues)); merchant_guide::Snapshot(c,state);
        return (transport.validValues[slot/64]&(uint64_t(1)<<(slot%64)))!=0;};
    unsigned packed=0;
    for(unsigned bit=0;bit<128;++bit) {
        ZeroMemory(flags,16);
        flags[bit/32]=uint32_t(1)<<(bit%32);
        const bool relevant=(bit>=41&&bit<=56)||(bit>=63&&bit<=66)||(bit>=72&&bit<=96);
        const uint64_t expected=relevant?uint64_t(1)<<packed:0;
        if(relevant) ++packed;
        Expect(sample() && uint64_t(transport.values[slot])==expected,"single-bit publication and neighbouring isolation");
        Expect(flags[bit/32]==(uint32_t(1)<<(bit%32)),"read leaves isolated source flag intact");
    }
    memset(flags,0xff,16);
    Expect(packed==45 && sample() && transport.values[slot]==double((uint64_t(1)<<45)-1),"all 45 flags preserve exact transport");
    state.blockers=gameplay_state::Transition;Expect(!sample(),"transition suppresses publication"); state.blockers=0;
    state.role=player_role::Mickey;Expect(!sample(),"different player does not publish Sora stock conditions");state.role=player_role::Sora;
    At<uint64_t>(progression::SaveRva)=0;Expect(!sample(),"invalid save identity rejected");
    VirtualFree(reinterpret_cast<void*>(g_base),0,MEM_RELEASE);
    std::printf("%u checks, %u failures. Synthetic merchant flags.\n",checks,failures);
    return failures?1:0;
}
