#define KH2DEV_PAYLOAD_TESTS
#define KH2_COMBAT_EXPANSION_TESTS
#define KH2_SHORTCUT_ROUND_TESTS
#include "../../src/KH2Trainer.Bridge/TrainerBridge.cpp"
#include "ShortcutSetup.inl"
#include <cstdio>

namespace {
namespace sr=shortcut_round;
namespace ce=combat_expansion;
namespace s=shortcut_setup;
unsigned checks=0, failures=0, calls=0, pair=0;
int testCase=0;
void Check(bool ok,const char* why) {
    ++checks;
    if(!ok && ++failures<16) printf("FAIL %s\n",why);
}
bool Has(unsigned i) {return (s::storage.validValues[i/64]&(1ull<<(i%64)))!=0;}
BYTE& Tag(unsigned i) {return At<BYTE>(s::Row(i)+6);}
BYTE& StatusByte(unsigned i) {return At<BYTE>(s::Row(i)+5);}
uintptr_t __fastcall Original(uintptr_t controller) {
    ++calls;
    if(testCase==1 || testCase==2) {
        for(unsigned i=0;i<4;i++) {
            const unsigned a=pair/4,b=pair%4;
            const unsigned slot=(testCase==1?(i==a?b:i==b?a:i):i);
            Check(Tag(i)==slot+1,"only the two requested button tags change");
            Check(StatusByte(i)==(testCase==1?i:5),"lock only changes the status");
            Check(At<WORD>(s::Row(i)+2)==At<WORD>(s::Saved+2*i),"command words are unchanged");
            Check(At<uint64_t>(0x5C4EE0+8*i)==(1ull<<(24+i)),"global button table is unchanged");
        }
    }
    if(testCase==3) Tag(0)=4;
    if(testCase==4) RaiseException(0xe0050001,0,0,nullptr);
    if(testCase==5) {
        testCase=1;
        Check(ce::CommandFrame(controller)==555,"reentry forwards once");
    }
    return 555;
}
void Reset() {
    sr::Reset();
    s::Setup();
    At<uintptr_t>(0x5C4C68+32)=g_base+0x3F22E0;
    At<uint64_t>(s::Pad+8)=0x01000000;
    s::Set(49,51,23,20);
    for(unsigned i=0;i<4;++i) StatusByte(i)=BYTE(i);
    ce::testCommand=Original;
    command_challenge::lease={};
    ce::pending={};
    sr::testGeneration=7; calls=0; testCase=0;
    s::storage.hostHeartbeat=GetTickCount();
}
double Publish(uint64_t generation=7) {
    ZeroMemory(s::storage.validValues,sizeof s::storage.validValues);
    auto scene=gameplay_state::Inspect(s::context);
    magic_planner::Reading spells{};
    shortcut_planner::Reading data{};
    if(magic_planner::Stable(s::context,scene,spells))
        shortcut_planner::Snapshot(s::context,scene,generation,spells,&data);
    sr::Snapshot(s::context,scene,generation,data);
    return Has(679)?s::storage.values[679]:0;
}
LONG Start(double mode,double ticket,double selected,bool twitch=false,unsigned who=45,bool release=false) {
    TrainerResult r{};
    const auto id=actor_lifetime::BridgeInstance();
    double a[8]{mode,ticket,selected};
    if(twitch) {
        a[0]=!release; a[1]=mode; a[2]=who; a[3]=11; a[4]=uint32_t(id);
        a[5]=uint32_t(id>>32); a[6]=ticket; a[7]=selected;
    }
    sr::Handle(s::context,7,twitch,a,r);
    return r.code;
}
void Basic() {
    Reset();
    const auto t=Publish();
    Check(t>0 && t==Publish() && Has(674) && !s::storage.values[674],"fresh stable idle offer");
    Check(Start(1,t,1)==0 && !Publish() && !Has(673),"manual ownership disallows editing and additional offers");
    Check(At<uintptr_t>(ce::CommandSlot)==reinterpret_cast<uintptr_t>(ce::CommandFrame),"existing menu callback borrowed");
    Check((unsigned(s::storage.values[674])&64)==0,"ack is not effective before a real callback");
    Check(Start(2,t,0,true)!=0,"no takeover");
    ce::Tick(s::context);
    Check(ce::shortcutFilter && ce::CommandOwned(At<uintptr_t>(ce::CommandSlot)),"idle combat cleanup retains owned filter");
    Check(!Start(0,0,0) && !ce::shortcutFilter && !shortcut_planner::challengeRunning,"manual stop");
    Check(At<uintptr_t>(ce::CommandSlot)==g_base+0x3F2470,"original callback restored");
    Check(Start(1,t,1)!=0,"offer not replayable");
    Check(!Start(2,Publish(),0,true),"Twitch start");
    Check(Start(0,0,0)!=0 && !Start(2,0,0,true,99,true) && sr::current.mode==sr::Lock,"manual and foreign releases do not own Twitch");
    Check(!Start(2,0,0,true,45,true) && !sr::current.mode,"matching release succeeds");
}
void Permutations() {
    for(unsigned a=0;a<4;a++) for(unsigned b=a+1;b<4;b++) for(int own=0;own<2;++own) {
        Reset();
        pair=4*a+b;
        BYTE rows[48]; memcpy(rows,&At<BYTE>(s::Row(0)),48);
        const auto saved=At<uint64_t>(s::Saved);
        Check(!Start(1,Publish(),pair,own),"usable pair admitted");
        testCase=1;
        At<unsigned>(s::Controller+36)=2;
        Check(ce::CommandFrame(g_base+s::Controller)==555 && calls==1,"original callback result retained");
        Check(At<uint64_t>(s::Saved)==saved && !memcmp(rows,&At<BYTE>(s::Row(0)),48),"full list and layout unchanged outside callback");
        Publish();
        Check(s::storage.values[674]==double(1u|(a<<2)|(b<<4)|64u|((own+1)<<8)),"effective pair published after callback");
        sr::Reset();
        Check(!Start(2,Publish(),0,own),"lock admitted");
        testCase=2; ce::CommandFrame(g_base+s::Controller);
        Check(At<uint64_t>(s::Saved)==saved && !memcmp(rows,&At<BYTE>(s::Row(0)),48),"status restored after lock");
    }
}
void Invalid() {
    for(int reason=0;reason<16;++reason) {
        Reset();
        const auto t=Publish();
        double choice=1;
        switch(reason) {
        case 0: StatusByte(1)=4; break;
        case 1: Tag(2)=2; break;
        case 2: At<WORD>(s::Controller+2590)=1; break;
        case 3: At<WORD>(s::Saved)=0; break;
        case 4: choice=4; break;
        case 5: choice=1.5; break;
        case 6: choice=5; break;
        case 7: sr::offer.sampled-=1500; break;
        case 8: At<uintptr_t>(ce::CommandSlot)++; break;
        case 9: command_challenge::lease.state=command_challenge::Active; break;
        case 10: ce::pending.kind=ce::Reaction; break;
        case 11: At<BYTE>(0x3B11E0)^=1; break;
        case 12: At<BYTE>(0x5C4EE0)^=1; break;
        case 13: At<int>(s::Status)=0; break;
        case 14: s::Set(49,49,23,20); break;
        case 15: At<unsigned>(s::Player+3552)=3; break;
        }
        Check(Start(1,reason==14?Publish():t,choice)!=0 && !sr::current.mode,"invalid choice or binding fails closed");
    }
    for(int reason=0;reason<9;++reason) {
        Reset();
        Check(!Start(1,Publish(),1),"lifetime setup");
        switch(reason) {
        case 0: sr::current.started-=30001; break;
        case 1: s::storage.hostHeartbeat=0; break;
        case 2: At<BYTE>(0x717008)++; break;
        case 3: At<uintptr_t>(ce::CommandSlot)=123; break;
        case 4: At<WORD>(s::Saved)=0; break;
        case 5: At<int>(s::Status)=0; break;
        case 6: At<unsigned>(s::Player+3552)=3; break;
        case 7: At<uintptr_t>(s::Controller+2792)++; break;
        }
        sr::Tick(s::context,reason==8?8:7);
        Check(!sr::current.mode && !ce::shortcutFilter,"ownership ends with binding");
        if(reason==3) Check(At<uintptr_t>(ce::CommandSlot)==123,"foreign callback is retained");
    }
}
void Interrupts() {
    Reset();
    Check(!Start(1,Publish(),1),"interruption setup");
    pair=1;
    At<uint64_t>(s::Pad+8)=0;
    ce::CommandFrame(g_base+s::Controller);
    Check(sr::current.effective && sr::current.checked && Tag(0)==1,"idle callback establishes readiness without a temporary edit");
    const DWORD last=sr::current.last;
    for(int i=0;i<60;i++) ce::CommandFrame(g_base+s::Controller);
    Check(sr::current.last==last && calls==61,"idle frames forward without repeated inspections");
    At<uint64_t>(s::Pad+8)=0x01000000;
    calls=0;
    testCase=5; ce::CommandFrame(g_base+s::Controller);
    Check(calls==2 && Tag(0)==1 && Tag(1)==2,"no double swap on reentry");
    testCase=4;
    __try { ce::CommandFrame(g_base+s::Controller); }
    __except(EXCEPTION_EXECUTE_HANDLER) { Check(!sr::inside && Tag(0)==1 && Tag(1)==2,"exception-safe restore"); }
    testCase=3; ce::CommandFrame(g_base+s::Controller);
    Check(Tag(0)==4 && Tag(1)==2 && sr::current.invalid,"foreign replacement not overwritten");
    Reset();
    Check(!Start(2,Publish(),0,true),"pause setup");
    At<unsigned>(s::Controller+36)=1;
    ce::CommandFrame(g_base+s::Controller);
    Check(!sr::current.effective && sr::current.mode==sr::Lock,"input blocker pauses");
    At<unsigned>(s::Controller+36)=0;
    ce::CommandFrame(g_base+s::Controller);
    Check(sr::current.effective,"resumes under same owner");
    At<BYTE>(0x3B11E0)^=1;
    Publish();
    ce::CommandFrame(g_base+s::Controller);
    Check(!sr::current.effective,"failed publication withdraws old permission immediately");
    At<BYTE>(0x3B11E0)^=1;
    Publish();
    ce::CommandFrame(g_base+s::Controller);
    Check(sr::current.effective,"fresh validated list re-enables lease");
    sr::testGeneration=8;
    ce::CommandFrame(g_base+s::Controller);
    Check(!sr::current.effective && sr::current.invalid,"generation checked inside forwarded callback");
    sr::Reset();
}
}
int main() {
    g_base=reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr,0x2c00000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
    if(!g_base) return 2;
    Basic(); Permutations(); Invalid(); Interrupts();
    VirtualFree(reinterpret_cast<void*>(g_base),0,MEM_RELEASE);
    printf("Shortcut rounds: %u checks, %u failures. Synthetic memory only.\n",checks,failures);
    return failures?1:0;
}
