#define KH2DEV_PAYLOAD_TESTS
#define KH2_ACCESSORY_TESTS
#include "../../src/KH2Trainer.Bridge/TrainerBridge.cpp"
#include <cstdio>
namespace {
namespace ap=accessory_ap;
constexpr uintptr_t P=0x100000,S=0x110000,Items=0x140000,Stats=0x160000,
    Char=0x9ABDA0,Bag=0x9A98B0+13696;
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
void Setup() {
    ZeroMemory(&storage,sizeof(storage)); g_shared=&storage;
    context={g_base,g_base+P,g_base+S,true};
    scene={};scene.known=true;scene.blockers=0;scene.characterId=1;scene.form=0;scene.role=player_role::Sora;
    At<uintptr_t>(0x2A105D0)=context.player;At<uintptr_t>(P+1472)=context.status;
    At<uint32_t>(S+616)=Pack(P);At<unsigned>(S+608)=1;At<unsigned>(S+476)=0;
    At<uint64_t>(0x9A98B0)=0x0000003A4A32484BULL;
    At<uint32_t>(S+592)=Pack(Char); At<uint32_t>(S+596)=0;
    At<uintptr_t>(0x2A25370)=g_base+Items; At<uintptr_t>(0x2AEA8A0)=g_base+Stats;
    ZeroMemory(&At<BYTE>(Char),276); ZeroMemory(&At<BYTE>(Bag),320);
    At<BYTE>(Char+17)=2; At<WORD>(Char+36)=8;
    At<WORD>(S+406)=20; At<WORD>(S+398)=21;
    At<BYTE>(Bag+309)=1;
    ap::afterCapture=nullptr;
#include "AccessoryFixture.inl"
}
uint64_t Word(unsigned i){return static_cast<uint64_t>(storage.values[i]);}
bool Sample() {
    ZeroMemory(storage.validValues,sizeof(storage.validValues));
    ap::Snapshot(context,scene);
    unsigned count=0;
    for(unsigned i=641;i<=647;++i)count+=unsigned((storage.validValues[i/64]>>(i%64))&1);
    if(count && count!=7){++failures;puts("FAIL partial publication");}
    return count==7;
}
}
int main() {
    g_base=reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr,0x2c00000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
    if(!g_base)return 2;
    Setup();ap::Capabilities();
    Check((storage.supportedCapabilities[10]&0x1ff)==0xfe,"only slots 641 to 647");
    Check(Sample() && Word(646)==(2ull<<48|1) && Word(642)==128 && Word(647)==(20ull|21ull<<16),
        "one equipped ring plus a spare Executive's Ring");
    for(unsigned n=0;n<33;++n){
        Setup();const auto& r=ap::Catalog[n]; At<BYTE>(Bag+r.stock)=99;
        At<WORD>(Char+36)=WORD(r.item); At<WORD>(S+398)=WORD(20+(r.stat>>56));
        Check(Sample() && (Word(646)&63)==n+1 && ((Word(641+n/7)>>(7*(n%7)))&127)==99,"original accessory mapping");
        At<BYTE>(Bag+r.stock)=100;Check(!Sample(),"invalid stock");At<BYTE>(Bag+r.stock)=0;
        At<WORD>(Items+8+r.index*24+18)^=1;Check(!Sample(),"changed bag link");
        At<WORD>(Items+8+r.index*24+18)^=1;At<BYTE>(Stats+8+r.statIndex*16+7)^=1;
        Check(!Sample(),"changed AP contribution");
    }
    Setup();At<BYTE>(Char+17)=8;At<WORD>(S+406)=199;At<WORD>(S+398)=439;
    for(unsigned n=0;n<8;++n)At<WORD>(Char+36+2*n)=599;
    Check(Sample() && (Word(646)>>48)==8 && ((Word(647)>>16)&65535)==439,"all eight slots and AP beyond 255");
    Setup();for(unsigned i=0;i<535;++i){
        auto row=Items+8+i*24;
        if(At<BYTE>(row+2)!=19 || !At<BYTE>(row+7))continue;
        At<WORD>(Char+84)=At<WORD>(row)|0x8000;At<WORD>(Char+86)=At<WORD>(row);
        Check(Sample() && Word(647)>>32==At<BYTE>(row+7),"active ability cost only");
    }
    Setup();At<WORD>(Char+84)=0x8008;Check(!Sample(),"equipped non-ability");
    Setup();At<BYTE>(Char+17)=9;Check(!Sample(),"closed slots");
    Setup();At<WORD>(Char+36)=999;Check(!Sample(),"invalid equipped item");
    Setup();At<WORD>(S+398)=22;Check(!Sample(),"status has not caught up");
    Setup();At<uint32_t>(S+592)=Pack(Char+276);Check(!Sample(),"wrong player record");
    Setup();scene.characterId=14;scene.role=player_role::Roxas;At<unsigned>(S+608)=14;Check(Sample(),"Roxas shares index one");
    scene.role=player_role::Mickey;Check(!Sample(),"rescue role");
    Setup();scene.form=1;Check(!Sample(),"Drive form");
    Setup();scene.blockers=gameplay_state::Loading;Check(!Sample(),"loading");
    for(auto pin:ap::Decisions){Setup();At<BYTE>(pin.rva)^=1;Check(!Sample(),"changed code window");}
    Setup();ap::afterCapture=[]{At<BYTE>(Bag+309)++;};Check(!Sample(),"stock changed");
    Setup();ap::afterCapture=[]{At<BYTE>(Char+17)=1;};Check(!Sample(),"slot count changed");
    Setup();ap::afterCapture=[]{At<WORD>(Char+36)=12;};Check(!Sample(),"same AP but changed gear");
    Setup();ap::afterCapture=[]{At<WORD>(Char+84)=5;};Check(!Sample(),"ability list changed");
    Setup();ap::afterCapture=[]{At<WORD>(S+398)++;At<WORD>(S+406)++;};Check(!Sample(),"both AP values changed");
    VirtualFree(reinterpret_cast<void*>(g_base),0,MEM_RELEASE);
    printf("%d checks, %d failures. Synthetic memory only.\n",checks,failures);
    return failures?1:0;
}
