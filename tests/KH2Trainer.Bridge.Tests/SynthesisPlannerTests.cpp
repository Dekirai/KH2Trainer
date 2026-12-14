#define KH2DEV_PAYLOAD_TESTS
#include "../../src/KH2Trainer.Bridge/TrainerBridge.cpp"
#include <cstdio>

namespace {
#include "../../src/KH2Trainer.Bridge/SynthesisPlannerFeatures.inl"
SharedState plannerShared{};
unsigned checks=0, failures=0;
void Expect(bool ok,const char* text) { ++checks; if(!ok){++failures; std::printf("FAIL: %s\n",text);} }
}
int main() {
    using namespace synthesis_planner;
    g_base=reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr,0x2C00000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
    if(!g_base)return 2;
    g_shared=&plannerShared;
    TrainerContext c{g_base,g_base+0x200000,g_base+0x210000,true};
    gameplay_state::State state{};
    state.known=true; state.role=player_role::Sora; state.blockers=gameplay_state::Menu;
    const auto actorSave=progression::Character(c,1);
    At<uintptr_t>(0x2B0D720+8)=actorSave & ~uintptr_t(0x1ffffff);
    PlayerField<uint32_t>(c.status,592)=0x82000000u | uint32_t(actorSave & 0x1ffffff);
    At<uint64_t>(progression::SaveRva)=0x0000003A4A32484BULL;
    const auto table=g_base+0x220000;
    At<uintptr_t>(0x2A25370)=table;
    *reinterpret_cast<int*>(table+4)=535;
    const auto row=[&](unsigned i){return reinterpret_cast<BYTE*>(table+8+24*(17+i*7));};
    for(unsigned i=0;i<60;++i){auto* r=row(i);*reinterpret_cast<uint16_t*>(r)=Materials[i];r[2]=16;}
    auto* stocks=reinterpret_cast<uint32_t*>(g_base+progression::SaveRva+0x4A34);
    auto* learned=reinterpret_cast<uint32_t*>(g_base+progression::SaveRva+0x4A04);
    At<uint32_t>(progression::SaveRva+0x4A28)=0xffff;
    learned[0]=0xaaaaaaaa; learned[1]=0xaaaaaaaa;
    learned[0]|=1; learned[1]|=1u<<26;
    BYTE savedBefore[0x4c3c]{};
    for (unsigned i=0;i<60;++i){stocks[i]=(i*19+3)%1000; stocks[i+64]=900;} stocks[59]=999;
    memcpy(savedBefore,reinterpret_cast<void*>(g_base+progression::SaveRva),sizeof(savedBefore));
    const auto valid=[&](unsigned slot){return (plannerShared.validValues[slot/64]&(uint64_t(1)<<(slot%64)))!=0;};
    const auto sample=[&](){ZeroMemory(plannerShared.validValues,sizeof(plannerShared.validValues));Snapshot(c,state);};
    const auto empty=[&](){sample(); for(unsigned i=0;i<13;++i)if(valid(MetaSlot+i))return false; return true;};
    sample();
    Expect(valid(MetaSlot)&&uint64_t(plannerShared.values[MetaSlot])==((uint64_t(1)<<39)|(uint64_t(1)<<10)|1023),"only base registration bits and ten workshop perks");
    for(unsigned i=0;i<60;++i) {
        const auto val=uint64_t(plannerShared.values[FirstStockSlot+i/5]);
        Expect(valid(FirstStockSlot+i/5)&&((val>>(10*(i%5)))&1023)==stocks[i],"all 60 live workshop fields survive packed transport");
    }
    Expect(!memcmp(savedBefore,reinterpret_cast<void*>(g_base+progression::SaveRva),sizeof(savedBefore)),"observation leaves complete save prefix intact");
    stocks[59]=1000; Expect(empty(),"malformed last material suppresses the complete publication"); stocks[59]=999;
    auto* first=row(0); *reinterpret_cast<uint16_t*>(first)=318; Expect(empty(),"reordered catalogue fails closed"); *reinterpret_cast<uint16_t*>(first)=317;
    first[2]=15; Expect(empty(),"missing type-16 item fails closed"); first[2]=16;
    auto* extra=reinterpret_cast<BYTE*>(table+8+24*534);extra[2]=16; Expect(empty(),"extra type-16 item fails closed"); extra[2]=0;
    At<uintptr_t>(0x2A25370)=1;Expect(empty(),"bad table pointer rejected");At<uintptr_t>(0x2A25370)=table;
    state.blockers=gameplay_state::Transition;Expect(empty(),"save transition clears data");state.blockers=0;
    state.role=player_role::Mickey;Expect(empty(),"unrelated live character rejected");state.role=player_role::Sora;
    At<uint64_t>(progression::SaveRva)=0;Expect(empty(),"invalid save identity rejected");
    VirtualFree(reinterpret_cast<void*>(g_base),0,MEM_RELEASE);
    std::printf("%u checks, %u failures. Synthetic save and material data.\n",checks,failures);
    return failures?1:0;
}
