#define KH2DEV_PAYLOAD_TESTS
#include "../../src/KH2Trainer.Bridge/TrainerBridge.cpp"
#include <cstdio>
#include <limits>

namespace {
#include "../../src/KH2Trainer.Bridge/MoogleCrateFeatures.inl"
SharedState crateShared{};
unsigned checks=0, failures=0;
void Expect(bool ok, const char* text) {
    ++checks;
    if (!ok) { ++failures; std::printf("FAIL: %s\n",text); }
}
}

int main() {
    using namespace moogle_crate;
    g_base=reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr,0x2C00000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
    if (!g_base) return 2;
    g_shared=&crateShared;
    TrainerContext c{g_base,g_base+0x200000,g_base+0x210000,true};
    gameplay_state::State state{};
    state.known=true; state.controllable=true; state.blockers=0; state.role=player_role::Sora;
    const auto actorSave=progression::Character(c,1);
    At<uintptr_t>(0x2B0D720+8)=actorSave & ~uintptr_t(0x1ffffff);
    PlayerField<uint32_t>(c.status,592)=0x82000000u | uint32_t(actorSave & 0x1ffffff);
    At<uint64_t>(progression::SaveRva)=0x0000003A4A32484BULL;
    const auto table=g_base+0x220000;
    At<uintptr_t>(0x2A25370)=table;
    *reinterpret_cast<int*>(table+4)=535;
    for (const auto& item : items) {
        auto* row=reinterpret_cast<BYTE*>(table+8+24*item.row);
        *reinterpret_cast<uint16_t*>(row)=static_cast<uint16_t>(item.id); row[2]=static_cast<BYTE>(item.type);
        *reinterpret_cast<uint16_t*>(row+8)=item.name;
        *reinterpret_cast<uint16_t*>(row+18)=static_cast<uint16_t>(item.stock);
    }
    auto* stocks=reinterpret_cast<BYTE*>(g_base+progression::SaveRva+progression::Stock);
    const auto mask=[&]() {
        ZeroMemory(crateShared.validValues,sizeof(crateShared.validValues));
        Snapshot(c,state);
        return crateShared.validValues[MaskSlot/64] & (uint64_t(1)<<(MaskSlot%64)) ?
            int(crateShared.values[MaskSlot]) : -1;
    };
    const auto grant=[&](double id,double extra=0.) {
        const double args[8]={id,extra};
        TrainerResult result{};
        Handle(c,state,args,result);
        return result.code;
    };
    BYTE before[320]{};
    for (unsigned available=0; available<=15; ++available) {
        memset(stocks,37,320);
        for (unsigned i=0; i<4; ++i) stocks[items[i].stock]=(available & (1u<<i)) ? 98 : 99;
        memcpy(before,stocks,320);
        Expect(mask()==int(available),"all four stock bits are accurate");
        Expect((grant(0)==0)==(available!=0),"random grant succeeds exactly when room exists");
        unsigned changed=0;
        for (unsigned i=0; i<320; ++i) if (stocks[i]!=before[i]) {
            ++changed; bool eligible=false;
            for (unsigned j=0; j<4; ++j) if (i==items[j].stock && (available & (1u<<j))) eligible=true;
            Expect(eligible && before[i]==98 && stocks[i]==99,"only an eligible stack gained exactly one");
        }
        Expect(changed==(available ? 1u : 0u),"at most one bag byte changed");
    }
    memset(stocks,0,320);
    for (const auto& item : items) {
        Expect(grant(item.id)==0 && stocks[item.stock]==1,"fixed choice gets its own stock");
        Expect(mask()==15,"free room before dispatch");
        stocks[item.stock]=99;
        Expect(grant(item.id)!=0 && stocks[item.stock]==99,"an intervening fill prevents the selected grant");
        stocks[item.stock]=52;
        Expect(grant(item.id)==0 && stocks[item.stock]==53,"current stock used after ordinary player change");
    }
    memcpy(before,stocks,320);
    for (double bad : {-1.,1.,7.,9.,66.,79.,8.5,std::numeric_limits<double>::quiet_NaN()})
        Expect(grant(bad)!=0,"unsupported or invalid item rejected");
    Expect(grant(8,1)!=0 && !memcmp(before,stocks,320),"malformed actions leave bag intact");
    stocks[7]=100; Expect(mask()==-1 && grant(78)!=0,"corrupt stock never becomes a grant"); stocks[7]=1;
    auto* row=reinterpret_cast<BYTE*>(table+8+24*items[0].row);
    for (unsigned offset : {0u,2u,3u,8u,18u}) {
        row[offset]^=1; Expect(mask()==-1 && grant(8)!=0,"wrong ID, type, unique flag, name or stock alias rejected"); row[offset]^=1;
    }
    *reinterpret_cast<int*>(table+4)=320; Expect(mask()==-1 && grant(0)!=0,"short item table rejected");
    *reinterpret_cast<int*>(table+4)=535;
    At<uint64_t>(progression::SaveRva)=0; Expect(mask()==-1 && grant(0)!=0,"missing save rejected");
    At<uint64_t>(progression::SaveRva)=0x0000003A4A32484BULL;
    At<uintptr_t>(rescue_features::GameOverRva)=1; Expect(mask()==-1 && grant(8)!=0,"game over rejected");
    At<uintptr_t>(rescue_features::GameOverRva)=0;
    state.role=player_role::Roxas; Expect(mask()==-1 && grant(0)!=0,"a different controlled actor is rejected");
    state.role=player_role::Sora; state.controllable=false; Expect(mask()==-1 && grant(0)!=0,"menu and control loss rejected");
    VirtualFree(reinterpret_cast<void*>(g_base),0,MEM_RELEASE);
    std::printf("%u checks, %u failures\n",checks,failures);
    return failures ? 1 : 0;
}
