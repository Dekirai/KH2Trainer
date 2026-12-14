// Included from FormTrainingTests.cpp. Replace only the final two KH2 calls.
// The production PlayerHandle validation and the shared original tables remain in use.
namespace {
namespace tg=training_gifts;
unsigned giftCalls=0, giftExp=0;
uintptr_t giftActor=0;
bool commitGift=true;
void TestGrantExp(uintptr_t actor,int amount) {
    ++giftCalls; giftExp=unsigned(amount); giftActor=actor;
    if(!commitGift) return;
    unsigned form=actor?PlayerField<unsigned>(actor,3552):0;
    uintptr_t row=ft::FormRecords+(form?56*(form-1):0);
    auto& level=At<BYTE>(form?row+2:0x9ACDD6);
    auto& exp=At<unsigned>(form?row+4:0x9ACF94);
    exp+=amount;
    if(level<7 && exp>=ft::Expected[form][level-1].exp) {
        exp-=ft::Expected[form][level-1].exp;
        ++level;
    }
}
uint32_t Packed(uintptr_t addr) {
    // Separate map entry so fixtures also work across a 32 MiB region boundary.
    for(unsigned i=1;i<64;i++) {
        auto& p=At<uintptr_t>(0x2B0D720+8*i);
        const auto block=addr&~uintptr_t(0x1ffffff);
        if(!p || p==block) { p=block; return 0x80000000u|(i<<25)|uint32_t(addr&0x1ffffff); }
    }
    return 0;
}
void GiftSetup(unsigned form=1,unsigned level=2,unsigned xp=3) {
    SetUp();
    giftCalls=giftExp=0; giftActor=0; commitGift=true;
    drive_features::trainerFormInFlight=false; drive_features::queue={};
    game.form=int(form); game.controllable=true;
    actor_lifetime::bridgeInstance=0xABCDEF1234567890ull;
    storage.hostHeartbeat=GetTickCount(); g_gameThread=GetCurrentThreadId();
    At<int>(0x716884)=1; At<BYTE>(0x9ACDD4)=BYTE(form);
    At<uintptr_t>(0x9BA920)=123; At<uintptr_t>(0x716868)=234; At<uintptr_t>(0x2A17180)=345;
    At<uintptr_t>(0x2AE9FA8)=0; At<uintptr_t>(0x9BA928)=0;
    At<BYTE>(0x717008)=3; At<uintptr_t>(0x2A11678)=g_base+0x200000;
    At<uintptr_t>(0x2AE5760)=g_base+0x260000;
    At<uintptr_t>(0x2AEA8A0)=g_base+0x261000; At<int>(0x261004)=1;
    At<uintptr_t>(0x2AE58A8)=g_base+0x262000;
    At<int>(0x262004)=2; At<int>(0x26200c)=4; At<int>(0x262010)=1;
    for(unsigned i=0;i<3;i++) At<BYTE>(0x230008+8*(42+i))=BYTE(0x61+i);
    unsigned pos=0x250008;
    for(const auto& rows:ft::Expected) for(const auto& r:rows) if(r.grant) {
        At<WORD>(pos)=r.grant; At<BYTE>(pos+2)=19; pos+=24;
    }
    for(const auto& group:ft::Growth) for(auto id:group) if(id) {
        At<WORD>(pos)=id; At<BYTE>(pos+2)=19; pos+=24;
    }
    const auto save=progression::Character(c,1);
    PlayerField<BYTE>(save,15)=1;
    memset(reinterpret_cast<void*>(save+84),0,160);
    PlayerField<uint32_t>(c.status,620)=Packed(save);
    PlayerField<uint32_t>(c.status,616)=Packed(c.player);
    PlayerField<BYTE>(c.status,431)=form?2:1;
    PlayerField<float>(c.status,436)=5; PlayerField<float>(c.status,440)=10;
    PlayerField<int>(c.status,0)=100; PlayerField<int>(c.status,4)=100;
    PlayerField<unsigned>(c.player,3552)=form;
    if(form) {
        const auto record=ft::FormRecords+56*(form-1);
        PlayerField<uint32_t>(c.status,596)=Packed(g_base+record);
        At<BYTE>(record+2)=BYTE(level); At<unsigned>(record+4)=xp;
        memset(&At<BYTE>(record+8),0,48);
        const auto rank=ft::Expected[form][level-1].growth;
        At<WORD>(record+8)=ft::Growth[form-1][rank]|0x8000;
        if(rank>1) PlayerField<WORD>(save,84)=ft::Growth[form-1][rank-1];
    } else {
        PlayerField<uint32_t>(c.status,596)=0;
        At<BYTE>(0x9ACDD6)=BYTE(level); At<unsigned>(0x9ACF94)=xp;
    }
    tg::token=0;
}
double Offer(uint64_t generation=42) {
    ft::Reading data{};
    if(!ft::Snapshot(c,game,&data)) return 0;
    tg::Publish(c,game,generation,data);
    return static_cast<double>(tg::token);
}
LONG Redeem(double ticket,unsigned form=1,unsigned level=2,uint64_t generation=42,unsigned slot=0,double extra=0) {
    TrainerResult r{99,L"no result"};
    double args[8]{ticket,double(form),double(level),extra};
    tg::Handle(c,game,generation,slot?slot:(form?tg::Drive:tg::Summon),args,r);
    return r.code;
}
void TestGifts() {
    for(unsigned form=0; form<=5; ++form) for(unsigned level=1;level<7; ++level) {
        unsigned cost=ft::Expected[form][level-1].exp;
        for(unsigned exp:{0u,cost-1}) {
            GiftSetup(form,level,exp);
            double offer=Offer();
            Check(offer>0 && offer==Offer(),"stable publication and actor");
            Check(!Redeem(offer,form,level) && giftCalls==1 && giftActor==(form?c.player:0) && giftExp==cost-exp,
                  "one matching native EXP call with exact deficit");
            Check(Redeem(offer,form,level) && giftCalls==1,"consumed ticket cannot be replayed");
        }
    }
    GiftSetup(); double request=Offer();
    At<unsigned>(ft::FormRecords+4)=159;
    Check(request==Offer() && !Redeem(request) && giftExp==1,"current EXP takes precedence over stale amount");
    GiftSetup(); request=Offer();
    Check(Redeem(request,1,2,42,tg::Summon) && Redeem(request,2) && Redeem(request,1,3) &&
          Redeem(request,1,2,42,0,9) && !giftCalls,"cross-route or caller-supplied amount rejected");
    GiftSetup(); request=Offer(); drive_features::trainerFormInFlight=true;
    Check(Redeem(request) && !Offer() && !giftCalls,"forced form is ineligible even when owned");
    GiftSetup(); request=Offer(); SetOwned(511^16);
    Check(Redeem(request) && !Offer() && !giftCalls,"unlock withdrawn");
    GiftSetup(5); SetOwned(255); Check(!Offer(),"locked Final cannot gain a level");
    GiftSetup(1,3,0); SetOwned(16); Check(!Offer(),"first form stops at three");
    GiftSetup(0,5,0); SetOwned(7); Check(!Offer(),"three charms stop at five");
    GiftSetup(0,6,0); SetOwned(15); request=Offer();
    Check(request && !Redeem(request,0,6) && giftExp==98,"fourth charm permits level seven");
    GiftSetup(0,7,0); Check(!Offer(),"no summon progress at maximum");
    GiftSetup(2,7,0); Check(!Offer(),"no form progress at maximum");
    GiftSetup(); request=Offer(); At<BYTE>(0x717008)=7;
    Check(Redeem(request) && !giftCalls,"room changed");
    GiftSetup(); request=Offer(); At<uintptr_t>(0x2AE9FA8)=1;
    Check(Redeem(request) && !giftCalls,"Drive transition began");
    GiftSetup(); request=Offer(); game.form=2; PlayerField<int>(c.player,3552)=2;
    Check(Redeem(request) && !giftCalls,"other form now active");
    GiftSetup(); request=Offer(); Check(Redeem(request,1,2,43) && !giftCalls,"same address different actor generation");
    GiftSetup(); request=Offer(); tg::sampled-=1001;
    Check(Redeem(request) && !giftCalls,"expired publication");
    GiftSetup(); request=Offer(); At<unsigned>(ft::FormRecords+4)=0; At<BYTE>(ft::FormRecords+2)=3;
    Check(Redeem(request) && !giftCalls,"natural promotion cannot receive a second level");
    GiftSetup(); request=Offer(); At<WORD>(ft::FormRecords+8)=0;
    Check(Redeem(request) && !giftCalls,"missing growth predecessor");
    GiftSetup(1,4,0); request=Offer(); At<WORD>(0x9ABDA0+84)=0;
    Check(Redeem(request,1,4) && !giftCalls,"removed Sora prerequisite");
    GiftSetup(); request=Offer(); At<uintptr_t>(0x2AE5760)=0;
    Check(Redeem(request) && !giftCalls,"unchanged original PlayerHandle data guard");
    GiftSetup(); request=Offer(); At<WORD>(0x230012)^=1;
    Check(Redeem(request) && !giftCalls,"modified grant table");
    GiftSetup(); request=Offer(); game.controllable=false;
    Check(Redeem(request) && !giftCalls,"lost player control");
    GiftSetup(); request=Offer(); commitGift=false;
    Check(Redeem(request)==33 && Redeem(request) && giftCalls==1,"no confirmation means no success and no second call");
}
}
