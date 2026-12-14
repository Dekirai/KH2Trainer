#define KH2DEV_PAYLOAD_TESTS
#define KH2_SHORTCUT_PLANNER_TESTS
#include "../../src/KH2Trainer.Bridge/TrainerBridge.cpp"
#include "ShortcutSetup.inl"
#include <cstdio>

namespace shortcut_setup {
namespace sc=shortcut_planner;
int checks=0,failures=0;
void Check(bool ok,const char* why) {
    ++checks;
    if(!ok && ++failures<20) printf("FAIL %s\n",why);
}
bool Valid(unsigned i) { return (storage.validValues[i/64]&(1ull<<(i%64)))!=0; }
uint64_t Value(unsigned i) { return static_cast<uint64_t>(storage.values[i]); }
sc::Reading sample{};
bool Publish(uint64_t generation=42) {
    ZeroMemory(storage.validValues,sizeof storage.validValues); storage.hostHeartbeat=GetTickCount();
    SnapshotValue(2,At<int>(Status+384)); SnapshotValue(3,At<int>(Status+388));
    SnapshotValue(12,scene.form); SnapshotValue(23,At<float>(Status+444));
    SnapshotValue(66,At<BYTE>(0x717008)); SnapshotValue(67,At<BYTE>(0x717009));
    SnapshotValue(457,scene.role); SnapshotValue(461,scene.characterId); SnapshotValue(462,scene.form);
    magic_planner::Reading spells{};
    magic_planner::Snapshot(context,scene,generation,&spells);
    sample={};
    sc::Snapshot(context,scene,generation,spells,&sample);
    const bool ready=Valid(667);
    if(Valid(668)!=ready || Valid(669)!=ready || Valid(670)!=ready || (!ready && Valid(671)) ||
       (Valid(673) && !Valid(671)) || Valid(672) || (sample.spells.actor!=0)!=ready)
        Check(false,"incomplete shortcut publication");
    return ready;
}
double Offer(uint64_t generation=42) { return Publish(generation) && Valid(673) ? storage.values[673] : 0; }
LONG Apply(double ticket,double slot=0,double command=0,double swap=0,uint64_t generation=42,int bad=-1) {
    TrainerResult r{99,L"missing"};
    double args[8]{ticket,slot,command,swap};
    if(bad>=0) args[bad]=1;
    sc::Handle(context,scene,generation,args,r);
    return r.code;
}
uint64_t IDs(unsigned a,unsigned b,unsigned c,unsigned d) {
    return a|(uint64_t(b)<<10)|(uint64_t(c)<<20)|(uint64_t(d)<<30);
}
uint64_t SaveBlock() { return At<uint64_t>(Saved); }
constexpr uint64_t Default=49ull|(51ull<<16)|(23ull<<32);
void TestRead() {
    Setup(); sc::Capabilities();
    for(unsigned i=667;i<=673;++i)
        Check(bool(storage.supportedCapabilities[i/64]&(1ull<<(i%64)))==(i!=672),"exact advertised slots");
    Check(scene.controllable && Offer() && Value(667)==IDs(49,51,23,0) && Value(668)==Value(667) &&
          Value(669)==0x40000012 && Value(670)==12+4*128 && Value(671)==0x05000000 &&
          sample.amount[0]==1 && sample.amount[2]==2 && sample.amount[3]==1,
          "default four field entries and quantities");
    Check(sc::Runtime(g_base+Controller,sample) && !sc::Runtime(g_base+Controller+8,sample) &&
          !sc::Runtime(1,sample) && !sc::Runtime(g_base+Controller,sc::Reading{}),"only the verified controller");
    for(unsigned f=1;f<=6;f++) {
        Setup(f);
        Check(Publish() && !Valid(673) && Valid(671) && Value(667)==IDs(49,51,23,0) &&
              Value(668)==(f==3?IDs(698,701,23,683):Value(667)),"only Limit Form replaces non-items");
    }
    Setup(3);
    for(unsigned mask=0;mask<16;mask++) {
        const WORD ids[]{WORD(mask&1?23:0),WORD(mask&2?20:49),WORD(mask&4?21:52),WORD(mask&8?244:0)};
        Set(ids[0],ids[1],ids[2],ids[3]);
        Check(Publish() && Valid(671) && Value(668)==IDs(mask&1?23:698,mask&2?20:701,mask&4?21:704,mask&8?244:683) &&
              sample.amount[0]==(mask&1?2:1) && sample.amount[2]==(mask&4?0:1) && sample.amount[3]==(mask&8?0:1),
              "all 16 item masks in Limit Form");
    }
    for(unsigned f:{0u,10u}) { Setup(f,true); Check(Publish() && !Valid(673) && Value(667)==Value(668),"Roxas read only"); }
    Setup(); At<BYTE>(Status+431)=3; Check(Publish() && !Valid(673),"summon read only");
    Setup(); At<WORD>(magic_setup::Script+4)=0x800; Check(Publish() && !Valid(673),"map restriction read only");
    Setup(); scene.controllable=false; scene.blockers=gameplay_state::Menu;
    Check(Publish() && !Valid(673),"menu read only");
    Setup(); Check(Publish(0) && !Valid(673),"no actor generation");
    Setup(); sc::challengeRunning=true; Check(Publish() && Valid(671) && !Valid(673),"challenge blocks editing");
    Setup(); for(unsigned f=0;f<6;f++) Rank(f,0);
    Set(0,0,0,0); Check(Offer() && !Value(667) && !Value(668) && Value(671)==0x05050505,"no known spell needed");
    Setup(); memset(&At<BYTE>(Bag),99,7); At<BYTE>(Character+18)=8;
    for(unsigned n=0;n<8;n++) At<WORD>(Character+52+2*n)=1;
    Set(23,20,23,20);
    Check(Offer() && Value(669)==0x80000008 && Value(670)==99ull*0x40810204081ull &&
          sample.amount[0]==8 && sample.amount[1]==0 && sample.amount[2]==8 && sample.amount[3]==0,
          "eight equipped copies shared by two shortcuts, independent maximum bag counts");
    Setup(); At<BYTE>(Character+18)=0; At<WORD>(Character+68)=1; Set(23,20,242,244);
    Check(Offer() && Value(669)==0 && Value(671)==0x06060606,"bag and refill templates never supply a battle count");
    At<BYTE>(Row(2)+5)=5; At<BYTE>(Row(3)+5)=1;
    Check(Offer() && Value(671)==0x01050606,"group consumables allow submenu overrides");
    At<BYTE>(Row(0)+5)=5; Check(Publish() && !Valid(671) && !Valid(673),"normal empty item must be disabled");
}
void TestAllCommands() {
    constexpr WORD tiers[][3]{{49,119,120},{51,121,122},{50,123,124},{52,125,126},{174,175,176},{177,178,179}};
    constexpr WORD items[]{23,20,21,22,242,243,244};
    for(unsigned world:{2u,10u}) for(unsigned tier=1;tier<=3;tier++) {
        Setup(0,false,world);
        At<BYTE>(Character+18)=7;
        for(unsigned n=0;n<7;n++) At<WORD>(Character+52+2*n)=WORD(n+1);
        for(unsigned f=0;f<6;f++) Rank(f,tier);
        for(unsigned cmd=0;cmd<1024;cmd++) {
            bool recognized=!cmd;
            for(const auto item:items) if(cmd==item) recognized=true;
            for(const auto& family:tiers) if(cmd==family[tier-1]) recognized=true;
            Set(WORD(cmd),0,0,0);
            Check(Publish()==recognized && Valid(671)==recognized && Valid(673)==recognized,"whitelist every packed CMD");
            Set(0,0,0,0);
            const auto t=Offer();
            Check(t && Apply(t,3,cmd)==(recognized?0:43) && SaveBlock()==(recognized?uint64_t(cmd)<<48:0) &&
                  Apply(t,3,cmd)==42,"one use, no alternate Elixir or unlearned spell IDs");
        }
    }
    Setup(); Set(0,0,0,0); Rank(0,0);
    Check(Apply(Offer(),0,49)==43 && !SaveBlock(),"missing spell never granted");
    Setup(); At<BYTE>(Bag+2)=99; At<WORD>(Character+68)=3;
    Check(Apply(Offer(),0,21)==43 && SaveBlock()==Default,"bag and refill only cannot assign");
    Setup(); Set(0,0,0,0); At<BYTE>(Bag)=0;
    Check(Apply(Offer(),3,23)==0 && SaveBlock()==(23ull<<48),"last equipped copy with no bag stock");
    Setup(); Set(0xffff,0,0,0); Check(!Publish(),"wide unknown ID cannot be truncated");
}
void TestEdits() {
    Setup(); auto t=Offer();
    Check(t>0 && t<=double(magic_planner::TicketMask) && t==Offer(),"stable exact token");
    Check(!Apply(t,0,49) && Apply(t)==42 && SaveBlock()==Default,"no-op consumes ticket");
    const auto buffer=&At<BYTE>(progression::SaveRva);
    static BYTE copy[progression::SaveSize]{};
    for(unsigned a=0;a<4;a++) for(unsigned b=0;b<4;b++) {
        Setup(); Set(49,21,0,23);
        WORD entries[]{49,21,0,23};
        memcpy(copy,buffer,sizeof copy);
        memcpy(copy+0x36F8+2*a,entries+b,2);
        memcpy(copy+0x36F8+2*b,entries+a,2);
        t=Offer();
        Check(t && Apply(t,a,0,b+1)==(a==b?42:0) && !memcmp(buffer,copy,sizeof copy) &&
              Apply(t,a,0,b+1)==42,"all ordered swaps including empty item and blank, all other save bytes identical");
    }
    for(unsigned a=0;a<4;a++) {
        Setup(); Set(49,21,0,23);
        memcpy(copy,buffer,sizeof copy); memset(copy+0x36F8+2*a,0,2);
        Check(!Apply(Offer(),a) && !memcmp(buffer,copy,sizeof copy),"remove one entry only");
    }
    Setup(); BYTE original[128]{}; memcpy(original,&At<BYTE>(List),sizeof original);
    memcpy(copy,buffer,sizeof copy); copy[0x36FE]=23;
    Check(!Apply(Offer(),3,23) && !memcmp(buffer,copy,sizeof copy) && !memcmp(original,&At<BYTE>(List),sizeof original),
          "duplicate shares stock, no runtime write");
    Check(Publish() && !Valid(671) && !Valid(673),"wait for native runtime list refresh");
    Entry(3,23,2); Check(Offer() && Value(667)==IDs(49,51,23,23),"new ticket after refresh");
    Setup(); t=Offer(); At<unsigned>(Status+384)=0; At<float>(Status+444)=90; At<float>(Status+448)=240;
    Check(t==Offer() && !Apply(t,1,49) && At<float>(Status+444)==90 && !At<int>(Status+384),
          "current MP change alone cannot retarget a shortcut or affect recharge");
    Setup(); t=Offer(); Set(49,51,23,20);
    const auto fresh=Offer();
    Check(fresh && fresh!=t && Apply(t,0)==42 && !Apply(fresh,0) && At<WORD>(Saved+6)==20,"new publication replaces old token");
    Setup(); t=Offer(); Check(Apply(t,0,0,0,43)==42 && SaveBlock()==Default,"wrong generation");
    Setup(); t=Offer(); sc::target.sampled-=1001; Check(Apply(t)==42 && SaveBlock()==Default,"expired");
    for(int i=4;i<8;i++) { Setup(); t=Offer(); Check(Apply(t,0,0,0,42,i)==42 && Apply(t)==42 && SaveBlock()==Default,"reserved argument"); }
    for(double n:{-1.,1.5,4.,double(NAN)}) { Setup(); Check(Apply(Offer(),n)==42 && SaveBlock()==Default,"invalid slot"); }
    for(double n:{-1.,1.5,1024.,double(NAN)}) { Setup(); Check(Apply(Offer(),0,n)==42 && SaveBlock()==Default,"invalid command"); }
    for(double n:{-1.,1.5,5.,double(NAN)}) { Setup(); Check(Apply(Offer(),0,0,n)==42 && SaveBlock()==Default,"invalid swap"); }
    Setup(); Check(Apply(Offer(),0,51,2)==42 && SaveBlock()==Default,"cannot assign and swap simultaneously");
    Setup(); t=Offer(); sc::beforeExchange=[]{At<WORD>(Saved+6)=51;};
    Check(Apply(t)==42 && SaveBlock()==(Default|(51ull<<48)),"preserve concurrent sibling edit");
    Setup(); t=Offer(); sc::beforeExchange=[]{At<WORD>(Character+52)=0;};
    Check(Apply(t)==42 && SaveBlock()==Default,"equipment changed during validation");
    Setup(); t=Offer(); sc::beforeExchange=[]{At<BYTE>(0x717009)++;};
    Check(Apply(t)==42 && SaveBlock()==Default,"scene transition immediately before commit");
    Setup(); t=Offer(); sc::beforeExchange=[]{At<uintptr_t>(magic_planner::Selected)=0;};
    Check(Apply(t)==42 && SaveBlock()==Default,"active spell pointer changed immediately before commit");
    Setup(); t=Offer(); sc::beforeExchange=[]{At<WORD>(magic_setup::Script+4)=0x800;};
    Check(Apply(t)==42 && SaveBlock()==Default,"map restriction immediately before commit");
    Setup(); t=Offer(); sc::beforeExchange=[]{At<BYTE>(magic_setup::Commands+80)^=1;};
    Check(Apply(t)==42 && SaveBlock()==Default,"command changed immediately before commit");
    Setup(); t=Offer(); sc::afterExchange=[]{At<WORD>(Saved)=20;};
    Check(Apply(t)==44 && Apply(t)==42 && At<WORD>(Saved)==20,"no rollback, no retry after lost confirmation");
    Setup(); t=Offer(); DWORD old=0,ignored=0;
    auto word=&At<LONG64>(Saved);
    if(VirtualProtect(word,8,PAGE_READONLY,&old)) {
        Check(Apply(t)==42 && SaveBlock()==Default && Publish() && !Valid(673),"protected save page");
        Check(VirtualProtect(word,8,old,&ignored)!=0,"restore synthetic page");
    } else Check(false,"protect synthetic page");
}
void TestGuards() {
    for(auto pin:sc::Decisions) {
        Setup(); At<BYTE>(pin.rva)^=1; Check(!Publish(),"altered shortcut logic or constant");
    }
    for(unsigned i=0;i<4;i++) for(unsigned off:{0u,2u,4u,5u,6u,8u}) {
        Setup(); At<BYTE>(Row(i)+off)^=0x40;
        Check(Publish() && !Valid(671) && !Valid(673),"inconsistent runtime entry invalidates status and action");
    }
    for(unsigned off:{0u,8u,16u}) {
        Setup(); At<BYTE>(List+off)^=1;
        Check(Publish() && !Valid(671) && !Valid(673),"wrong runtime list identity, owner or count");
    }
    Setup(); At<uintptr_t>(Controller+3032)=1;
    Check(Publish() && !Valid(671) && !Valid(673),"native list rebuild skipped");
    Setup(); At<BYTE>(Character+18)=9; Check(!Publish(),"equipment count overflow");
    Setup(); At<WORD>(Character+52)=8; Check(!Publish(),"invalid equipped item");
    Setup(); At<BYTE>(Bag+6)=100; Check(!Publish(),"bag overflow");
    Setup(); At<BYTE>(magic_setup::Commands+80)^=2; Check(!Publish(),"modified command table");
    Setup(); At<BYTE>(magic_setup::Items+8)^=1; Check(!Publish(),"modified consumable table");
    Setup(); Rank(0,2); Check(!Publish(),"wait for native tier normalization");
    Setup(); sc::afterCapture=[]{At<WORD>(Saved+6)=23;}; Check(!Publish(),"sibling changed between captures");
    Setup(); sc::afterCapture=[]{At<BYTE>(Bag+5)=42;}; Check(!Publish(),"bag changed between captures");
    Setup(); sc::afterCapture=[]{At<WORD>(Character+54)=0;}; Check(!Publish(),"equipment changed between captures");
    for(unsigned rva:{0xABB878u,0xABB4B8u,0x2A0D628u,0x9A8738u,0x749807u,0x2A10504u,0x2A23A70u,
                      0x2A114E0u,0x2A115E0u,0x9AB582u}) {
        Setup(); auto t=Offer(); At<BYTE>(rva)=rva==0x9AB582?128:2;
        Check(t && Apply(t)==42 && SaveBlock()==Default && Publish() && !Valid(673),"alternative pause/menu gate");
    }
    Setup(); At<unsigned>(Player+396)=0x4000; Check(!Offer(),"actor menu lock");
    Setup(); At<uintptr_t>(Player+3424)=1; Check(!Offer(),"player combat target");
    Setup(); At<uintptr_t>(0x2A239B8)=g_base+0x170000; At<uintptr_t>(0x170000+3432)=1;
    Check(!Offer(),"last ally combat target");
    Setup(); At<uintptr_t>(0x2A239B0)=1; Check(!Offer(),"unverified party member");
    Setup(); auto t=Offer(); actor_lifetime::bridgeInstance++;
    Check(Apply(t)==42 && SaveBlock()==Default,"different bridge instance");
    Setup(); t=Offer(); sc::challengeRunning=true; Check(Apply(t)==42 && SaveBlock()==Default,"challenge began");
    Setup(); t=Offer(); At<BYTE>(0x9006B0)=1; Check(Apply(t)==42 && SaveBlock()==Default,"menu opened");
    Setup(); t=Offer(); At<BYTE>(Status+431)=3; Check(Apply(t)==42 && SaveBlock()==Default,"summon began");
    Setup(); t=Offer(); At<BYTE>(0x717009)++; Check(Apply(t)==42 && SaveBlock()==Default,"room changed");
    Setup(); t=Offer(); At<unsigned>(Player+3552)=3; Check(Apply(t)==42 && SaveBlock()==Default,"form changed");
    Setup(); t=Offer(); At<int>(Status)=0; Check(Apply(t)==42 && SaveBlock()==Default,"dead");
    Setup(); t=Offer(); Rank(5,2); Check(Apply(t)==42 && SaveBlock()==Default,"other spell changed");
    Setup(); t=Offer(); At<BYTE>(Bag+3)=17; Check(Apply(t)==42 && SaveBlock()==Default,"bag stock changed");
    Setup(); t=Offer(); At<BYTE>(Row(1)+6)=3; Check(Apply(t)==42 && SaveBlock()==Default,"runtime positions changed");
    Setup(); t=Offer(); storage.hostHeartbeat=0; Check(Apply(t)==42 && SaveBlock()==Default,"host expired");
    Setup(); t=Offer(); g_gameThread=0; Check(Apply(t)==42 && SaveBlock()==Default,"wrong thread");
}
}
int main() {
    g_base=reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr,0x2c00000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
    if(!g_base) return 2;
    shortcut_setup::TestRead(); shortcut_setup::TestAllCommands(); shortcut_setup::TestEdits(); shortcut_setup::TestGuards();
    VirtualFree(reinterpret_cast<void*>(g_base),0,MEM_RELEASE);
    printf("Shortcut planner: %d checks, %d failures. Synthetic memory only.\n",shortcut_setup::checks,shortcut_setup::failures);
    return shortcut_setup::failures?1:0;
}
