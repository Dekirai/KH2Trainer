#define KH2DEV_PAYLOAD_TESTS
#define KH2_ABILITY_TESTS
#include "../../src/KH2Trainer.Bridge/TrainerBridge.cpp"
#include <cstdio>

namespace {
#include "AbilityFixture.inl"
namespace ap=ability_planner;
constexpr uintptr_t Player=0x100000, Status=0x110000, Items=0x120000, Levels=0x130000,
    Params=0x140000, Character=0x9abda0;
SharedState storage{};
TrainerContext context{};
gameplay_state::State scene{};
int checks=0, failures=0, calls=0;
void Check(bool ok,const char* why) {
    ++checks;
    if(!ok) { if(++failures<20) printf("FAIL %s\n",why); }
}
uint32_t Pack(uintptr_t rva) {
    auto p=g_base+rva;
    unsigned slot=unsigned((p>>25)&63);
    At<uintptr_t>(0x2b0d720+8*slot)=p&~uintptr_t(0x1ffffff);
    return 0x80000000u|(slot<<25)|uint32_t(p&0x1ffffff);
}
WORD& Learned(unsigned index) { return At<WORD>(Character+84+2*index); }
void Confirm(const TrainerContext& c,const progression::RefreshSet& refresh) {
    ++calls;
    Check(c.status==g_base+Status && refresh.count==1 && refresh.status[0]==c.status,"refresh addresses");
    ZeroMemory(&At<BYTE>(Status+464),32);
    progression::ItemTable items{g_base+Items+8,535};
    for(unsigned i=0;i<80;i++) if(Learned(i)&0x8000) {
        const auto row=progression::FindItem(items,Learned(i)&0x7fff);
        if(!row) continue;
        unsigned n=*reinterpret_cast<const WORD*>(row+4);
        At<unsigned>(Status+464+4*(n/32))|=1u<<(n%32);
    }
}
void Setup() {
    ZeroMemory(&storage,sizeof storage); g_shared=&storage;
    context={g_base,g_base+Player,g_base+Status,true};
    scene={}; scene.known=scene.controllable=true; scene.blockers=0;
    scene.characterId=1; scene.form=0; scene.role=player_role::Sora;
    ZeroMemory(&At<BYTE>(Character),276); ZeroMemory(&At<BYTE>(Status),632);
    At<uint64_t>(0x9A98B0)=0x0000003A4A32484BULL;
    At<BYTE>(0x717008)=2; At<BYTE>(0x717009)=1; At<BYTE>(0x9BA8D0)=1;
    At<int>(0x716884)=1; At<BYTE>(0x9BA8D1)=At<BYTE>(0x9ACDD4)=At<BYTE>(0x9006B0)=0;
    At<uintptr_t>(0x9BA920)=123; At<uintptr_t>(0x716868)=234; At<uintptr_t>(0x2A17180)=345;
    At<uintptr_t>(0x2A0FF68)=456; At<uintptr_t>(0x2AE9FA8)=At<uintptr_t>(0x9BA928)=0;
    At<uintptr_t>(0x2A239B0)=At<uintptr_t>(0x2A239B8)=0;
    At<uintptr_t>(0x2A105D0)=context.player; At<uintptr_t>(Player+1472)=context.status;
    At<unsigned>(Player+3552)=0;
    At<uint32_t>(Status+616)=Pack(Player);
    At<uint32_t>(Status+592)=At<uint32_t>(Status+620)=Pack(Character);
    At<unsigned>(Status+608)=1; At<BYTE>(Status+431)=1;
    At<int>(Status)=50; At<int>(Status+4)=100;
    At<unsigned>(0x9ABD48)=1;
    At<uintptr_t>(0x2AE58A8)=g_base+Levels;
    memcpy(&At<BYTE>(Levels),party_levels::OriginalTable,sizeof party_levels::OriginalTable);
    At<uintptr_t>(0x2A25370)=g_base+Items;
    At<uintptr_t>(0x2AEA8A0)=g_base+Items+ap::StatOffset;
    At<uintptr_t>(0x2AE5760)=g_base+Params;
    static_assert(sizeof OriginalAbilityItems==ap::ItemBytes);
    memcpy(&At<BYTE>(Items),OriginalAbilityItems,sizeof OriginalAbilityItems);
    PutAbilityDecisions(reinterpret_cast<BYTE*>(g_base));
    At<BYTE>(Character+15)=1; At<BYTE>(Character+8)=10;
    At<WORD>(Status+398)=At<WORD>(Status+406)=10;
    Learned(0)=WORD(0x8000+407); Learned(1)=407; Learned(79)=407;
    actor_lifetime::bridgeInstance=0xbadc0ffee1242424ull;
    drive_features::trainerFormInFlight=false; drive_features::queue={};
    storage.hostHeartbeat=GetTickCount(); g_gameThread=GetCurrentThreadId();
    ap::token=0; ap::afterCapture=nullptr; ap::refreshForTest=Confirm; calls=0;
}
bool ValidAP(unsigned i) { return (storage.validValues[i/64]&(1ull<<(i%64)))!=0; }
uint64_t Value(unsigned i) { return static_cast<uint64_t>(storage.values[i]); }
bool Publish(uint64_t generation=42) {
    ZeroMemory(storage.validValues,sizeof storage.validValues); storage.hostHeartbeat=GetTickCount();
    ap::Snapshot(context,scene,generation);
    const bool ready=ValidAP(579);
    for(unsigned i=580;i<=595;++i) if(ValidAP(i)!=ready) Check(false,"partial sample");
    if(!ready && ValidAP(596)) Check(false,"ticket without sample");
    return ready;
}
double Offer(uint64_t generation=42) { return Publish(generation) && ValidAP(596) ? storage.values[596] : 0; }
LONG Apply(double ticket,double index=79,double id=407,uint64_t generation=42,int bad=0) {
    TrainerResult r{99,L"missing"};
    double args[8]{ticket,index,id};
    if(bad) args[bad]=1;
    ap::Handle(context,scene,generation,args,r);
    return r.code;
}
void TestPacking() {
    Setup(); ap::Capabilities();
    for(unsigned i=579;i<=596;i++)
        Check((storage.supportedCapabilities[i/64]&(1ull<<(i%64)))!=0,"capability");
    unsigned supported=0;
    for(unsigned n=1;n<_countof(ap::Skills);n++) {
        const auto& skill=ap::Skills[n];
        if(skill.support) ++supported;
        Setup(); Learned(0)=Learned(1)=0; Learned(79)=WORD(skill.id|0x8000);
        const auto row=progression::FindItem({g_base+Items+8,535},skill.id);
        Check(row && row[2]==19 && row[6]==skill.kind && row[7]==skill.cost && ap::CodesById[skill.id]==n,
              "retail ability row, code and cost");
        Check(Publish() && ((Value(579)>>32)&511)==skill.cost && Value(595)==(uint64_t(n|256)<<36) &&
              !ValidAP(596),"last enabled copy alone, including zero-cost skills");
        Setup(); Learned(79)=skill.id;
        const double ticket=Offer();
        Check(ticket>0 && ((Apply(ticket,79,skill.id)==0)==skill.support) && calls==int(skill.support),
              "only the selected support allowlist can activate");
    }
    Check(supported>0,"support list populated");
    for(unsigned i=0;i<80;i++) {
        Setup(); Learned(0)=Learned(1)=Learned(79)=0; Learned(i)=407;
        const auto ticket=Offer();
        Check(ticket && Value(580+i/5)==(uint64_t(ap::CodesById[407])<<(9*(i%5))) &&
              !Apply(ticket,i) && Learned(i)==WORD(407|0x8000) && calls==1,"all slot positions");
    }
    Setup(); Learned(0)=0x8000|162; Learned(1)=398; Learned(2)=0x8000|94;
    Learned(3)=0x8000|259; Learned(79)=0x8000|162;
    Check(Publish() && ((Value(579)>>32)&511)==4,"duplicate, disabled, free and late slots");
    Setup(); for(unsigned i=0;i<80;i++) Learned(i)=0x8000|407;
    Check(Publish() && ((Value(579)>>32)&511)==400 && !ValidAP(596),"over budget, nine-bit total");
    for(unsigned level=1;level<=99;++level) for(unsigned difficulty=0;difficulty<4;++difficulty) {
        Setup(); At<BYTE>(Character+15)=BYTE(level); At<unsigned>(0x9ABD48)=difficulty;
        const unsigned p=At<BYTE>(Levels+68+16*(level-1)+7);
        const auto base=WORD(100+(difficulty==3?3*p/2:p));
        At<BYTE>(Character+8)=100; At<BYTE>(Character+17)=8;
        for(unsigned i=0;i<8;i++) At<WORD>(Character+36+2*i)=599;
        At<WORD>(Status+398)=WORD(base+240); At<WORD>(Status+406)=base;
        const auto expected=(100ull<<45)|(5ull<<32)|(uint64_t(base)<<16)|(base+240);
        Check(Publish() && Value(579)==expected,"all AP levels/difficulties and up to eight accessories");
    }
    Setup(); At<BYTE>(Character+17)=1; At<WORD>(Character+36)=63;
    Check(Publish() && (Value(579)&65535)==10 && ((Value(579)>>32)&511)==5,"equipment grant costs no further AP");
    Setup(); scene.characterId=14; scene.role=player_role::Roxas; At<unsigned>(Status+608)=14;
    Check(Publish() && (Value(579)&(1ull<<44)) && !ValidAP(596),"Roxas read only");
    scene.form=10; At<unsigned>(Player+3552)=10; At<uint32_t>(Status+596)=Pack(Character+3588+56*9);
    Check(Publish() && ((Value(579)>>41)&7)==7 && !ValidAP(596),"Roxas alternative form");
    for(unsigned form=1;form<=6;++form) {
        Setup(); scene.form=int(form); At<unsigned>(Player+3552)=form; At<BYTE>(Status+431)=2;
        At<uint32_t>(Status+596)=Pack(Character+3588+56*(form-1)); Learned(0)=0x8000|94;
        Check(Publish() && ((Value(579)>>41)&7)==form && ((Value(579)>>32)&511)==2 && !ValidAP(596),
              "Drive or Anti keeps base spent amount, no token");
        At<uint32_t>(Status+596)=0; Check(!Publish(),"missing form data");
    }
}
void TestRefusal() {
    for(auto pin:ap::Decisions) {
        Setup(); At<BYTE>(pin.rva)^=1; Check(!Publish(),"modified menu or refresh code");
    }
    Setup(); At<BYTE>(Items+ap::ItemBytes-1)^=1; Check(!Publish(),"modified stats");
    Setup(); At<uintptr_t>(0x2A25370)=1; Check(!Publish(),"unreadable table");
    Setup(); At<uintptr_t>(0x2AEA8A0)+=16; Check(!Publish(),"detached stat block");
    Setup(); At<BYTE>(Levels+20500)^=1; Check(!Publish(),"modified level table");
    Setup(); At<unsigned>(0x9ABD48)=4; Check(!Publish(),"unknown difficulty");
    Setup(); At<BYTE>(Character+15)=0; Check(!Publish(),"invalid level");
    Setup(); At<BYTE>(Character+8)=101; Check(!Publish(),"bad boost");
    Setup(); At<BYTE>(Character+17)=9; Check(!Publish(),"too many accessories");
    Setup(); At<BYTE>(Character+17)=1; At<WORD>(Character+36)=407; Check(!Publish(),"wrong equipment type");
    Setup(); At<WORD>(Status+406)++; Check(!Publish(),"base mismatch");
    Setup(); At<WORD>(Status+398)++; Check(!Publish(),"maximum mismatch");
    Setup(); Learned(0)=0x8000; Check(!Publish(),"empty enabled slot");
    Setup(); Learned(1)=1; Check(!Publish(),"unrecognized learned ability");
    Setup(); Learned(1)=0xffff; Check(!Publish(),"invalid ID");
    Setup(); At<uint32_t>(Status+592)=Pack(Character+276); Check(!Publish(),"different save identity");
    Setup(); scene.blockers=gameplay_state::Transition; Check(!Publish(),"transition");
    Setup(); scene.role=player_role::Mickey; Check(!Publish(),"other actor");
    Setup(); scene.form=7; Check(!Publish(),"other form");
    Setup(); ap::afterCapture=[]{Learned(0)=0x8000|398;}; Check(!Publish(),"two passes detect same cost, different ability");
    Setup(); ap::afterCapture=[]{At<BYTE>(0x717009)++;}; Check(!Publish(),"room changed during capture");
    Setup(); At<BYTE>(Status+431)=3; Check(Publish() && !ValidAP(596),"summon read only");
    Setup(); scene.controllable=false; Check(Publish() && !ValidAP(596),"no input");
    Setup(); At<float>(Status+444)=-1; Check(!Offer(),"negative timer");
    Setup(); At<float>(Status+448)=15301; Check(!Offer(),"timer would overflow a save byte");
    Setup(); At<float>(Status+448)=NAN; Check(!Offer(),"nonfinite timer");
    Setup(); At<uint32_t>(Status+620)=Pack(Character+276); Check(!Offer(),"wrong Drive record");
    Setup(); At<uintptr_t>(0x2AE5760)=0; Check(!Offer(),"stat rebuild data missing");
    Setup(); At<int>(Status)=0; Check(!Offer(),"dead actor");
    Setup(); Check(!Offer(0),"no actor generation");
    Setup(); At<uintptr_t>(0x2A239B0)=g_base+Player+0x8000;
    At<uintptr_t>(Player+0x8000+1472)=g_base+Status+0x8000;
    memcpy(&At<BYTE>(Status+0x8000),&At<BYTE>(Status),632);
    At<uint32_t>(Status+0x8000+616)=Pack(Player+0x8000); Check(!Offer(),"two statuses bound to one character");
}
void TestAction() {
    Setup(); double t=Offer();
    Check(t>0 && t==Offer() && t<=double(ap::TicketMask),"stable exactly represented ticket");
    WORD expected[80]; memcpy(expected,&Learned(0),sizeof expected); expected[79]|=0x8000;
    Check(!Apply(t) && !memcmp(&Learned(0),expected,sizeof expected) && calls==1,"one selected copy, exact fit");
    Check(Apply(t) && !Offer() && calls==1,"no replay or more AP");
    Setup(); t=Offer(); Check(Apply(t,0) && !calls,"already active");
    Setup(); t=Offer(); Check(Apply(t,22) && !calls,"unlearned");
    Setup(); t=Offer(); Check(Apply(t,79,398) && !calls,"mismatched ID");
    Setup(); Learned(1)=162; At<BYTE>(Character+8)=7; At<WORD>(Status+406)=At<WORD>(Status+398)=7;
    Check(!Offer(),"no affordable support copy");
    Setup(); Learned(1)=392; At<BYTE>(Character+8)=7; At<WORD>(Status+406)=At<WORD>(Status+398)=7;
    t=Offer(); Check(t && Apply(t)==35 && !calls,"too expensive despite another valid candidate");
    for(int i=3;i<8;i++) { Setup(); t=Offer(); Check(Apply(t,79,407,42,i) && Apply(t) && !calls,"extra argument consumes ticket"); }
    for(double v:{-1.,79.5,80.,double(NAN)}) { Setup(); t=Offer(); Check(Apply(t,v) && !calls,"bad index"); }
    for(double v:{0.,407.5,65535.,double(NAN)}) { Setup(); t=Offer(); Check(Apply(t,79,v) && !calls,"bad ID"); }
    Setup(); t=Offer(); Check(Apply(t+1) && Apply(t,79,407,43) && !calls,"wrong ticket or generation");
    Setup(); t=Offer(); ap::target.sampled-=1001; Check(Apply(t) && !calls,"expired");
    Setup(); t=Offer(); At<BYTE>(0x717009)++; Check(Apply(t) && !calls,"scene changed");
    Setup(); t=Offer(); Learned(1)=398; Check(Apply(t) && !calls && Learned(79)==407,"sibling changed");
    Setup(); t=Offer(); Learned(1)=398; Check(Offer()!=t && Apply(t) && !calls,"new snapshot invalidates previous token");
    Setup(); t=Offer(); At<BYTE>(Status+431)=3; Check(Apply(t) && !calls,"summon started");
    Setup(); t=Offer(); At<uint32_t>(Status+596)=Pack(Character+3588); Check(Apply(t) && !calls,"form started");
    Setup(); t=Offer(); At<uintptr_t>(0x2AE9FA8)=1; Check(Apply(t) && !calls,"transition started");
    Setup(); t=Offer(); storage.hostHeartbeat=0; Check(Apply(t) && !calls,"expired host");
    Setup(); t=Offer(); g_gameThread=0; Check(Apply(t) && !calls,"wrong game thread");
    Setup(); t=Offer(); actor_lifetime::bridgeInstance++; Check(Apply(t) && !calls,"new bridge");
    Setup(); t=Offer(); ap::afterCapture=[]{Learned(79)=398;}; Check(Apply(t) && Learned(79)==398 && !calls,"slot changed while validating");
    Setup(); t=Offer(); ap::afterCapture=[]{At<BYTE>(Items+42)^=1;}; Check(Apply(t) && !calls,"table changed while validating");
    Setup(); t=Offer(); DWORD old=0,ignored=0;
    auto savePage=&At<BYTE>(Character);
    if(VirtualProtect(savePage,276,PAGE_READONLY,&old)) {
        Check(Apply(t) && !calls && Learned(79)==407,"read-only save");
        Check(VirtualProtect(savePage,276,old,&ignored)!=0,"restore synthetic page");
    } else Check(false,"protect synthetic page");
    Setup(); t=Offer(); ap::refreshForTest=[](const TrainerContext&,const progression::RefreshSet&){++calls;};
    Check(Apply(t)==36 && Apply(t) && calls==1,"missing runtime bit, no retry");
    Setup(); t=Offer(); ap::refreshForTest=[](const TrainerContext& c,const progression::RefreshSet& r){Confirm(c,r);Learned(79)=407;};
    Check(Apply(t)==36 && Apply(t) && calls==1,"save slot not confirmed, no retry");
}
}
int main() {
    g_base=reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr,0x2c00000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
    if(!g_base) return 2;
    TestPacking(); TestRefusal(); TestAction();
    VirtualFree(reinterpret_cast<void*>(g_base),0,MEM_RELEASE);
    printf("Ability planner: %d checks, %d failures. Synthetic memory only.\n",checks,failures);
    return failures?1:0;
}
