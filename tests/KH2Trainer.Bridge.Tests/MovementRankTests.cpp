#define KH2DEV_PAYLOAD_TESTS
#define KH2_MOVEMENT_RANK_TESTS
#include "../../src/KH2Trainer.Bridge/TrainerBridge.cpp"
#include <cstdio>

namespace {
#include "MovementRankFixture.inl"
namespace mr=movement_ranks;
constexpr uintptr_t Player=0x100000,Status=0x110000,Object=0x120000,Params=0x130000,
                    Table=0x140000,Character=0x9ABDA0;
constexpr unsigned Bits[]{2,6,10,14,181};
constexpr float Heights[]{0,235,310,385,585,585};
SharedState storage{};
TrainerContext context{};
gameplay_state::State scene{};
int checks=0,failures=0;
void Check(bool ok,const char* why) {
    ++checks;
    if(!ok && ++failures<20) printf("FAIL %s\n",why);
}
uint32_t Pack(uintptr_t rva) {
    const auto p=g_base+rva;
    const unsigned slot=unsigned((p>>25)&63);
    At<uintptr_t>(0x2B0D720+8*slot)=p&~uintptr_t(0x1ffffff);
    return 0x80000000u|(slot<<25)|uint32_t(p&0x1ffffff);
}
void Setup(unsigned form=0,bool roxas=false) {
    ZeroMemory(&storage,sizeof storage); g_shared=&storage;
    context={g_base,g_base+Player,g_base+Status,true};
    scene={}; scene.known=true; scene.blockers=0; scene.controllable=true;
    scene.characterId=roxas?14:1; scene.form=int(form); scene.role=roxas?player_role::Roxas:player_role::Sora;
    ZeroMemory(&At<BYTE>(Status),632);
    At<uintptr_t>(0x2A105D0)=context.player; At<uintptr_t>(Player+1472)=context.status;
    At<uintptr_t>(0x2A0FF68)=123; At<uintptr_t>(0x716868)=234; At<uintptr_t>(0x2A17180)=345;
    At<uintptr_t>(0x2AE9FA8)=At<uintptr_t>(0x9BA928)=0;
    At<BYTE>(0x9BA8D0)=1; At<BYTE>(0x9BA8D1)=0;
    At<BYTE>(0x717008)=2; At<BYTE>(0x717009)=1; At<BYTE>(0x9ACDD4)=BYTE(roxas?5:form);
    At<unsigned>(0x2A11400)=0;
    At<uint32_t>(Player)=Pack(0x750300); At<uint32_t>(Player+8)=Pack(Object);
    At<uint32_t>(Player+12)=Pack(Params); At<unsigned>(Params+12)=0;
    At<unsigned>(Player+1736)=0x1000084; At<unsigned>(Player+3552)=form;
    At<float>(Player+304)=127.25f;
    At<WORD>(Object+76)=WORD(scene.characterId); At<BYTE>(Object+87)=BYTE(form);
    At<int>(Status)=50; At<uintptr_t>(Status+504)=context.status;
    At<uint32_t>(Status+592)=Pack(Character);
    At<uint32_t>(Status+596)=form ? Pack(Character+3588+56*(form-1)) : 0;
    At<unsigned>(Status+608)=scene.characterId; At<uint32_t>(Status+616)=Pack(Player);
    At<uintptr_t>(0x2AE5778)=g_base+Table;
    memcpy(&At<BYTE>(Table),mr::OriginalTable,sizeof mr::OriginalTable);
    PutMovementDecisions(reinterpret_cast<BYTE*>(g_base));
    mr::afterCapture=nullptr;
}
void SetMask(unsigned group,unsigned mask) {
    unsigned highest=0;
    for(unsigned i=0;i<4;i++) {
        const unsigned bit=Bits[group]+i;
        auto& byte=At<BYTE>(Status+464+bit/8);
        const auto value=BYTE(1u<<(bit%8));
        if(mask&(1u<<i)) { byte|=value; highest=i+1; }
        else byte&=BYTE(~value);
    }
    At<BYTE>(Status+496+group)=BYTE(highest);
}
bool Valid(unsigned i) { return (storage.validValues[i/64]&(1ull<<(i%64)))!=0; }
bool Publish(int corrupt=-1,bool previous=true) {
    ZeroMemory(storage.validValues,sizeof storage.validValues);
    SnapshotValue(12,scene.form); SnapshotValue(66,At<BYTE>(0x717008)); SnapshotValue(67,At<BYTE>(0x717009));
    SnapshotValue(457,scene.role); SnapshotValue(461,scene.characterId); SnapshotValue(462,scene.form);
    if(previous) SnapshotValue(347,At<float>(Player+304));
    if(corrupt>=0) storage.values[corrupt]++;
    mr::Snapshot(context,scene);
    if(Valid(597)!=Valid(598) || Valid(597)!=Valid(599)) Check(false,"partial sample");
    return Valid(597);
}
bool Match(unsigned packed,float base,float selected) {
    return Publish() && storage.values[597]==packed && storage.values[598]==base && storage.values[599]==selected;
}
void TestAllRanks() {
    Setup(); mr::Capabilities();
    for(unsigned i=597;i<=599;++i)
        Check((storage.supportedCapabilities[i/64]&(1ull<<(i%64)))!=0,"advertised movement capability");
    for(unsigned combination=0;combination<3125;++combination) {
        unsigned value=combination, packed=1u<<24;
        for(unsigned g=0;g<5;++g) {
            unsigned rank=value%5;
            value/=5;
            SetMask(g,rank ? 1u<<(rank-1) : 0);
            packed|=rank<<(3*g);
        }
        const unsigned jump=combination%5;
        if(jump) packed|=3u<<22;
        Check(Match(packed,127.25f,jump?Heights[jump]:127.25f),"all 5^5 rank combinations");
    }
    for(unsigned g=0;g<5;g++) for(unsigned mask=0;mask<16;mask++) {
        Setup(); SetMask(g,mask);
        unsigned rank=mask>=8?4:mask>=4?3:mask>=2?2:mask?1:0;
        Check(Publish() && ((unsigned(storage.values[597])>>(3*g))&7)==rank,"highest bit wins");
        At<BYTE>(Status+496+g)=BYTE((rank+1)%5);
        Check(!Publish(),"rank byte differs from bits");
        At<BYTE>(Status+496+g)=5; At<unsigned>(0x2A11400)=0x2000;
        Check(!Publish(),"special case never stores rank five");
    }
    Setup(); At<BYTE>(Status+464)=1; Check(!Publish(),"reserved bit zero");
    Setup(); At<unsigned>(Status+476)=0x100000; Check(Publish(),"unrelated effect bit");
}
void TestSelector() {
    for(unsigned rank=0;rank<=4;++rank) for(unsigned flags=0;flags<16;++flags) {
        Setup(); SetMask(0,(1u<<rank)-1);
        const bool room=(flags&1)!=0, overrideFlag=(flags&2)!=0, actor=(flags&4)!=0, blocked=(flags&8)!=0;
        if(room) { At<BYTE>(0x717008)=18; At<BYTE>(0x717009)=23; }
        if(overrideFlag) At<unsigned>(0x2A11400)=0x2000;
        if(!actor) { At<unsigned>(Player+1736)&=~4u; At<uint32_t>(Player+12)=0; }
        if(blocked) At<unsigned>(Params+12)=0x800;
        const unsigned effective=room||overrideFlag ? 5 : rank;
        const bool use=actor && !blocked && effective;
        const unsigned packed=rank|((flags&3)<<15)|(unsigned(actor)<<24)|(unsigned(actor && blocked)<<25)|
                              (use?3u<<22:0);
        Check(Match(packed,127.25f,use?Heights[effective]:127.25f),"both jump selectors and both override causes");
    }
    Setup(); At<BYTE>(0x717008)=18; At<BYTE>(0x717009)=22;
    Check(Match(1u<<24,127.25f,127.25f),"adjacent room");
    Setup(); At<BYTE>(0x717008)=17; At<BYTE>(0x717009)=23; At<unsigned>(0x2A11400)=0x1000;
    Check(Match(1u<<24,127.25f,127.25f),"adjacent world and unrelated flag");
    Setup(); At<float>(Player+304)=235; SetMask(0,1);
    Check(Match((1u<<24)|(3u<<22)|1,235,235),"equal numeric values still use motion 201");
    Setup(); At<float>(Player+304)=0; Check(Match(1u<<24,0,0),"zero base from trainer");
    At<float>(Player+304)=1000; Check(Match(1u<<24,1000,1000),"upper bound");
    for(float f:{-1.f,1000.25f,float(NAN),float(INFINITY)}) {
        At<float>(Player+304)=f; Check(!Publish(),"invalid base");
    }
    Setup(); At<uint32_t>(Player+12)=0; Check(!Publish(),"missing gate object when actor bit is set");
    Setup(); At<uint32_t>(Player+12)=Pack(Params+1); Check(!Publish(),"misaligned gate");
    Setup(); At<uint32_t>(Player+12)=Pack(Params+1); At<unsigned>(Player+1736)&=~4u;
    Check(Match(0,127.25f,127.25f),"short-circuit never touches inactive parameter");
}
void TestGuards() {
    for(unsigned form=0;form<=6;++form) {
        Setup(form); Check(Match((1u<<24)|(form<<17),127.25f,127.25f),"Sora forms");
        At<BYTE>(0x9ACDD4)++; Check(!Publish(),"mismatched Sora active form");
    }
    for(unsigned form:{0u,10u}) {
        Setup(form,true); Check(Match((1u<<24)|(1u<<21)|(form<<17),127.25f,127.25f),"Roxas, independent of Sora save form");
    }
    Setup(7); Check(!Publish(),"unsupported Sora form");
    Setup(1,true); Check(!Publish(),"unsupported Roxas form");
    Setup(); scene.role=player_role::Mickey; Check(!Publish(),"Mickey is outside scope");
    Setup(); scene.characterId=14; Check(!Publish(),"wrong character for role");
    Setup(); At<unsigned>(Player+3552)=1; Check(!Publish(),"actor form");
    Setup(); At<BYTE>(Object+87)=1; Check(!Publish(),"object form");
    Setup(); At<WORD>(Object+76)=14; Check(!Publish(),"object identity");
    Setup(); At<uintptr_t>(Status+504)=0; Check(!Publish(),"ability owner");
    Setup(); At<uint32_t>(Status+592)=Pack(Character+276); Check(!Publish(),"save owner");
    Setup(1); At<uint32_t>(Status+596)=Pack(Character+3588+56); Check(!Publish(),"wrong form record");
    Setup(); At<uint32_t>(Status+616)=Pack(Player+8); Check(!Publish(),"status points elsewhere");
    Setup(); At<int>(Status)=0; Check(!Publish(),"dead");
    Setup(); At<uintptr_t>(0x2AE9FA8)=1; Check(!Publish(),"transition");
    Setup(); At<uintptr_t>(0x2AE5778)=1; Check(!Publish(),"invalid table pointer");
    Setup(); At<unsigned>(Table+4)=0; Check(!Publish(),"invalid first offset");
    Setup(); At<BYTE>(Table+363)^=1; Check(!Publish(),"non-height byte changed");
    Setup(); scene.known=false; Check(!Publish(),"unknown");
    Setup(); scene.blockers=gameplay_state::Transition; Check(!Publish(),"unstable gameplay state");
    Setup(); scene.blockers=gameplay_state::Menu; scene.controllable=false;
    Check(Publish(-1,false),"read-only without the older base-height control");
    Setup(); for(int i:{12,66,67,347,457,461,462}) Check(!Publish(i),"mismatched companion field");
    for(auto pin:mr::Decisions) {
        Setup(); At<BYTE>(pin.rva)^=1;
        Check(!Publish(),"modified native decision");
    }
    Setup(); mr::afterCapture=[]{At<BYTE>(0x717009)++;}; Check(!Publish(),"room changed");
    Setup(); mr::afterCapture=[]{At<uintptr_t>(0x2A0FF68)++;}; Check(!Publish(),"map changed");
    Setup(); mr::afterCapture=[]{At<unsigned>(0x2A11400)^=0x2000;}; Check(!Publish(),"override changed");
    Setup(); mr::afterCapture=[]{SetMask(4,4);}; Check(!Publish(),"rank changed");
    Setup(); mr::afterCapture=[]{At<unsigned>(Params+12)^=0x800;}; Check(!Publish(),"parameter changed");
    Setup(); mr::afterCapture=[]{At<float>(Player+304)++;}; Check(!Publish(),"base changed");
    Setup(); mr::afterCapture=[]{At<BYTE>(Table+24)^=1;}; Check(!Publish(),"table changed");
    Setup(); mr::afterCapture=[]{At<BYTE>(mr::Decisions[0].rva)^=1;}; Check(!Publish(),"code changed");
    Setup(); SetMask(0,3); DWORD old=0,ignored=0;
    auto memory=&At<BYTE>(Player);
    if(VirtualProtect(memory,Table-Player+4096,PAGE_READONLY,&old)) {
        Check(Publish(),"read-only actor, status, parameters and table");
        Check(VirtualProtect(memory,Table-Player+4096,old,&ignored)!=0,"restore synthetic pages");
    } else Check(false,"protect synthetic pages");
}
}
int main() {
    g_base=reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr,0x2c00000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
    if(!g_base) return 2;
    TestAllRanks(); TestSelector(); TestGuards();
    VirtualFree(reinterpret_cast<void*>(g_base),0,MEM_RELEASE);
    printf("Movement ranks: %d checks, %d failures. Synthetic memory only.\n",checks,failures);
    return failures?1:0;
}
