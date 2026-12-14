#define KH2DEV_PAYLOAD_TESTS
#define KH2_FORM_TRAINING_TESTS
#define KH2_TRAINING_GIFT_TESTS
#include "../../src/KH2Trainer.Bridge/TrainerBridge.cpp"
#include <cstdio>
#include <chrono>
namespace {
namespace ft=form_training;
SharedState storage{};
TrainerContext c{};
gameplay_state::State game{};
int checks=0,failures=0;
void Check(bool pass,const char* why){++checks;if(!pass){++failures;printf("FAIL %s\n",why);}}
void SetOwned(unsigned mask) {
    for(unsigned i=0;i<9;++i) {
        const auto slot=ft::Items[i].slot;
        auto& byte=At<BYTE>(progression::SaveRva+progression::Unique+slot/8);
        byte=BYTE((byte&~(1u<<(slot%8)))|(((mask>>i)&1u)<<(slot%8)));
    }
}
void SetUp() {
    c={g_base,g_base+0x200000,g_base+0x210000,true};
    game={}; game.role=player_role::Sora; game.known=true; game.blockers=0; game.form=0;
    At<BYTE>(0x9BA8D0)=1; At<BYTE>(0x9BA8D1)=0; At<uintptr_t>(0x2A105D0)=c.player;
    At<uint64_t>(progression::SaveRva)=0x0000003A4A32484BULL;
    PlayerField<uintptr_t>(c.player,1472)=c.status;PlayerField<int>(c.player,3552)=0;
    PlayerField<unsigned>(c.status,608)=1;PlayerField<BYTE>(c.status,431)=1;
    auto save=progression::Character(c,1);
    At<uintptr_t>(0x2B0D728)=save&~uintptr_t(0x1ffffff);
    PlayerField<uint32_t>(c.status,592)=0x82000000u|uint32_t(save&0x1ffffff);
    At<uintptr_t>(ft::Levels)=g_base+0x230000;At<uint64_t>(0x230000)=45ull<<32|2;
    memcpy(&At<BYTE>(0x230008),ft::Expected,sizeof(ft::Expected));
    memcpy(&At<BYTE>(0x5C9030),ft::Growth,sizeof(ft::Growth));
    At<uintptr_t>(ft::Summons)=g_base+0x240000;At<uint64_t>(0x240000)=4ull<<32|2;
    At<uintptr_t>(0x2A25370)=g_base+0x250000;At<uint64_t>(0x250000)=535ull<<32|6;
    for(unsigned i=0;i<9;++i) {
        unsigned pos=0x250008+24*(148+i);
        const auto item=ft::Items[i];
        At<WORD>(pos)=item.id;At<BYTE>(pos+2)=BYTE(i<4?20:21);At<BYTE>(pos+3)=1;At<WORD>(pos+18)=item.slot;
        if(i<4)At<WORD>(0x24000a+64*i)=item.id;
        else At<WORD>(0x5C5D0A+2*(i-4))=item.id;
    }
    At<BYTE>(0x9ACDD6)=3; At<unsigned>(0x9ACF94)=22;
    for(unsigned i=0;i<5;++i){
        At<BYTE>(ft::FormRecords+56*i+2)=2;
        At<uint32_t>(ft::FormRecords+56*i+4)=i+1;
    }
    SetOwned(511);At<uintptr_t>(0x2A0FF68)=0;
    ft::afterSample=nullptr;
}
bool Sample() {
    ZeroMemory(storage.validValues,sizeof(storage.validValues));
    ft::Snapshot(c,game);
    unsigned bits=unsigned(storage.validValues[171/64]>>(171%64))&3;
    Check(bits==0 || bits==3,"atomic pair");return bits==3;
}
uint64_t Word(unsigned i){return static_cast<uint64_t>(storage.values[171+i]);}
}
#include "TrainingGiftsTests.inl"
int main() {
    g_base=reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr,0x2c00000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
    if(!g_base)return 2;
    g_shared=&storage;SetUp();
    for(unsigned mask=0;mask<512;++mask) {
        SetOwned(mask);
        Check(Sample(),"publish all original item combinations");
        const auto header=mask|(6u<<9)|4096u;
        Check((Word(0)>>39)==header && (Word(1)>>39)==header,"same exact activity and ownership bits");
        for(unsigned i=0;i<6;++i) {
            unsigned value=(mask&(i?1u<<(i+3):15u)) ? (i ? 2+(i<<3) : 3+(22<<3)) : 0;
            Check(((Word(i/3)>>(13*(i%3)))&8191)==value,"correct record and shift without cross-talk");
        }
    }
    At<uint32_t>(0x9ACC88)=999999;SetOwned(255);
    Check(Sample() && ((Word(1)>>26)&8191)==0,"locked Final attempts never look like EXP");
    SetOwned(511);Check(!Sample(),"impossible Final EXP");
    SetUp(); game.form=5;PlayerField<int>(c.player,3552)=5;PlayerField<BYTE>(c.status,431)=2;
    Check(Sample() && ((Word(0)>>48)&7)==5,"Final active");
    PlayerField<BYTE>(c.status,431)=3;Check(Sample() && ((Word(1)>>48)&7)==0,"summon active");
    At<uintptr_t>(0x2A0FF68)=g_base+0x280000;At<uintptr_t>(0x280008)=g_base+0x281000;
    At<WORD>(0x281004)=0x400;Check(Sample() && !(Word(0)>>51),"experience blocked");
    SetUp();At<WORD>(0x230012)^=1;Check(!Sample(),"modified grant");
    SetUp();At<WORD>(0x24000a)^=1;Check(!Sample(),"modified charm");
    SetUp();At<WORD>(0x5C9032)^=1;Check(!Sample(),"modified growth");
    SetUp();At<WORD>(0x250008+24*156+18)=255;Check(!Sample(),"modified unlock bit");
    SetUp();game.role=player_role::Roxas;Check(!Sample(),"Roxas not Sora");
    SetUp();game.blockers=gameplay_state::Loading;Check(!Sample(),"loading");
    SetUp();ft::afterSample=[]{At<BYTE>(0x9ACDD6)=4;};Check(!Sample(),"changing save");
    SetUp();ft::afterSample=[]{At<uintptr_t>(ft::Levels)=0;};Check(!Sample(),"table swap");
    SetUp();ft::afterSample=[]{At<BYTE>(0x9BA8D1)=1;};Check(!Sample(),"transition");
    TestGifts();
    SetUp();auto start=std::chrono::steady_clock::now();
    for(unsigned i=0;i<1000;++i)Sample();
    printf("Mean %.6f ms over 1000 synthetic publications.\n",std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()/1000);
    VirtualFree(reinterpret_cast<void*>(g_base),0,MEM_RELEASE);
    printf("%d checks, %d failures. Synthetic gameplay memory only.\n",checks,failures);
    return failures?1:0;
}
