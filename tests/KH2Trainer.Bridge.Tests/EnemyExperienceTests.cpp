#define KH2DEV_PAYLOAD_TESTS
#define KH2_ENEMY_XP_TESTS
#include "../../src/KH2Trainer.Bridge/TrainerBridge.cpp"
#include <cstdio>
#include <chrono>
namespace {
#include "EnemyExperienceFixture.inl"
namespace xp=enemy_exp;
constexpr uintptr_t P=0x100000,E=0x110000,S=0x2A17290,T=S+632,Objects=0x120000,
    Enemies=0x130000,Levels=0x140000,Settings=0x150000,Map=0x160000,Lock=combat::LockRva;
SharedState storage{};
TrainerContext context{};
gameplay_state::State scene{};
int checks=0,failures=0;
void Check(bool ok,const char* why){++checks;if(!ok){++failures;printf("FAIL %s\n",why);}}
uint32_t Pack(uintptr_t rva) {
    auto p=g_base+rva;unsigned slot=unsigned((p>>25)&63);
    At<uintptr_t>(0x2b0d720+8*slot)=p&~uintptr_t(0x1ffffff);
    return 0x80000000u|(slot<<25)|uint32_t(p&0x1ffffff);
}
void Level(unsigned n) {
    At<unsigned>(0x2AE5970)=n;
    At<uintptr_t>(0x2AE5980)=g_base+Levels+12*(n-1);
}
void Setup() {
    ZeroMemory(&storage,sizeof(storage)); g_shared=&storage;
    g_disabled=0;g_gameThread=GetCurrentThreadId();
    context={g_base,g_base+P,g_base+S,true};
    scene={};scene.known=true;scene.blockers=0;scene.characterId=1;scene.form=0;scene.role=player_role::Sora;
    At<BYTE>(0x9BA8D0)=1;At<BYTE>(0x9BA8D1)=0;At<int>(0x716884)=1;At<uintptr_t>(0x716868)=g_base+0x90000;
    At<uintptr_t>(0x2A105D0)=At<uintptr_t>(0x2A171C8)=context.player;
    At<uint32_t>(P+2704)=Pack(E);
    At<uintptr_t>(P+1472)=context.status;At<unsigned>(P+1736)=0x1000080;
    At<uintptr_t>(E+1472)=g_base+T;At<unsigned>(E+1736)=0x12;
    At<uintptr_t>(P+3528)=g_base+Lock;At<uintptr_t>(Lock+56)=context.player;
    At<int>(Lock)=2;At<uint32_t>(Lock+4)=Pack(E);
    for(auto offset:{S,T}) {
        At<int>(offset)=50;At<int>(offset+4)=100;At<int>(offset+612)=1;
        At<uint32_t>(offset+616)=Pack(offset==S?P:E);
    }
    At<uint64_t>(0x9A98B0)=0x0000003A4A32484BULL;
    At<unsigned>(0x9ACF90)=620;
    At<unsigned>(S+608)=1;At<BYTE>(S+515)=2;At<unsigned>(S+476)=0;
    At<uintptr_t>(0x2A25030)=g_base+Objects;At<int>(Objects+4)=3;
    At<unsigned>(Objects+8)=84;At<WORD>(Objects+8+76)=1;
    At<unsigned>(Objects+104)=302;At<WORD>(Objects+104+76)=1001;
    At<unsigned>(Objects+200)=330;At<WORD>(Objects+200+76)=14;
    At<WORD>(0x2A25300)=84;
    At<uint32_t>(P+8)=Pack(Objects+8);At<uint32_t>(E+8)=Pack(Objects+104);
    At<uintptr_t>(0x2AE57C0)=g_base+Enemies;At<unsigned>(Enemies)=2;At<int>(Enemies+4)=229;
    for(unsigned i=0;i<229;++i) {
        const auto row=Enemies+8+92*i;
        At<WORD>(row)=WORD(xp::RateRows[i]>>16);
        At<WORD>(row+86)=WORD(xp::RateRows[i]);
    }
    At<uint32_t>(T+624)=Pack(Enemies+8+92);
    At<uintptr_t>(0x2AE5978)=g_base+Levels;
    for(unsigned i=0;i<99;++i)At<WORD>(Levels+12*i+10)=xp::BaseExp[i];
    Level(50);At<unsigned>(0x9ABD48)=1;
    At<uintptr_t>(0x2AE5760)=g_base+Settings;At<float>(Settings+324)=0.5f;
    At<uintptr_t>(0x2A0FF68)=g_base+Map;At<uintptr_t>(Map+8)=g_base+Map+128;At<WORD>(Map+132)=0;
    unsigned offset=0;
    for(auto pin:xp::Decisions) {
        memcpy(reinterpret_cast<void*>(g_base+pin.rva),EnemyExpBytes+offset,pin.length);
        offset+=pin.length;
    }
    xp::afterCapture=nullptr;
}
bool Sample(int offset=0) {
    ZeroMemory(storage.validValues,sizeof(storage.validValues));
    SnapshotValue(81,At<unsigned>(0x9ACF90)+offset);
    const auto target=DamageTuningSnapshot(context);
    xp::Snapshot(context,scene,target);
    return (storage.validValues[xp::Slot/64]&(1ull<<(xp::Slot%64)))!=0;
}
uint64_t Word(){return static_cast<uint64_t>(storage.values[xp::Slot]);}
}
int main() {
    g_base=reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr,0x2c00000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
    if(!g_base)return 2;
    Setup();
    const auto first=DamageTuningSnapshot(context);
    xp::Reading firstReading{};
    Check(first.row==g_base+Enemies+8+92,"damage inspector retains its resolved row");
    Check(xp::OriginalCode(),"original reward functions match the executable");
    Check(xp::Capture(context,scene,first,firstReading),"verified award inputs");
    Check(Sample() && Word()==(302ull|(50ull<<16)|(150ull<<23)|(2ull<<33)|(1ull<<42)),"manual target, half HP included");
    Check(!Sample(1),"different EXP in earlier progression publication");
    xp::afterCapture=[]{storage.values[294]++;};Check(!Sample(),"different parameter in damage publication");
    xp::afterCapture=nullptr;
    for(unsigned i=0;i<229;++i) {
        At<uint32_t>(T+624)=Pack(Enemies+8+92*i);
        Check(Sample() && ((Word()>>23)&1023)==WORD(xp::RateRows[i]) &&
              storage.values[294]==(xp::RateRows[i]>>16),"all retail ENMP rows preserve their own rate and id");
        At<WORD>(Enemies+8+92*i+86)^=1;Check(!Sample(),"modified enmp");At<WORD>(Enemies+8+92*i+86)^=1;
    }
    Setup();
    for(unsigned i=1;i<=99;++i){
        Level(i);Check(Sample() && ((Word()>>16)&127)==i,"active LVPM pointer");
        At<WORD>(Levels+12*(i-1)+10)++;Check(!Sample(),"modified XP base");
    }
    Setup();At<unsigned>(S)=51;At<unsigned>(0x9ABD48)=3;Check(Sample() && (Word()>>41)==1,"Critical, outside low HP");
    At<WORD>(Map+132)=0x400;At<unsigned>(S+476)=0x100000;Check(Sample() && (Word()>>43)==3,"map and No Experience independent");
    At<WORD>(0x2A25300)=330;Check(Sample() && (Word()>>45)==1,"different party character");
    Setup();At<WORD>(0x2A25300)=330;At<uint32_t>(P+8)=Pack(Objects+200);At<unsigned>(S+608)=14;
    scene.characterId=14;scene.role=player_role::Roxas;
    Check(Sample() && !(Word()>>45),"regular Roxas with corresponding lead");
    scene.role=player_role::Mickey;Check(!Sample(),"rescue role excluded");
    Setup();At<int>(Lock)=1;Check(!Sample(),"auto-lock rejected");
    Setup();At<int>(T)=0;Check(!Sample(),"dead enemy");
    Setup();At<unsigned>(0x9ABD48)=4;Check(!Sample(),"unknown difficulty");
    Setup();At<uintptr_t>(0x2A0FF68)=0;Check(Sample(),"no current mission");
    At<uintptr_t>(0x2A0FF68)=1;Check(!Sample(),"invalid existing map");
    Setup();At<BYTE>(S+515)=0;Check(!Sample(),"no invented boost when the factor is absent");
    Setup();At<WORD>(0x2A25300)=566;Check(!Sample(),"ambiguous costume alias");
    Setup();At<uintptr_t>(0x2AE5980)+=12;Check(!Sample(),"active pointer differs");
    Setup();At<float>(Settings+324)=0.6f;Check(!Sample(),"modified HP threshold");
    Setup();At<uint32_t>(E+8)=Pack(Objects+106);Check(!Sample(),"invalid target object row");
    Setup();At<unsigned>(0x9ACF90)=10000000;Check(!Sample(),"corrupt current experience");
    Setup();scene.blockers=gameplay_state::Loading;Check(!Sample(),"loading");
    for(auto pin:xp::Decisions){Setup();At<BYTE>(pin.rva)^=1;Check(!Sample(),"unverified native logic");}
    Setup();xp::afterCapture=[]{At<unsigned>(S)=52;};Check(!Sample(),"HP changed during observation");
    Setup();xp::afterCapture=[]{At<uint32_t>(Lock+4)=0;};Check(!Sample(),"lock-on lost");
    Setup();xp::afterCapture=[]{At<uint32_t>(T+624)=Pack(Enemies+8);};Check(!Sample(),"ENMP record replaced");
    Setup();xp::afterCapture=[]{At<BYTE>(S+515)=3;};Check(!Sample(),"boost changed");
    Setup();xp::afterCapture=[]{At<unsigned>(0x9ACF90)++;};Check(!Sample(),"experience changed");
    Setup();const auto target=DamageTuningSnapshot(context);
    auto start=std::chrono::steady_clock::now();
    for(unsigned i=0;i<1000;++i)xp::Snapshot(context,scene,target);
    printf("Additional cost per publication (synthetic): %.6f ms\n",std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()/1000);
    VirtualFree(reinterpret_cast<void*>(g_base),0,MEM_RELEASE);
    printf("%d checks, %d failures. Synthetic manual lock only.\n",checks,failures);
    return failures?1:0;
}
