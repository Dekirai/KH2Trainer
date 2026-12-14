#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define KH2_MECHANICS_ATTACK_TESTS
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>
namespace {
uintptr_t g_base=0;DWORD g_gameThread=0;
namespace kh2dev{constexpr uintptr_t kImageSize=0x2F00000;}
struct TrainerContext{uintptr_t base=0,player=0,status=0;bool sceneReady=false;};
struct TrainerResult{LONG code;const wchar_t* text;};
template<class T>T& At(uintptr_t rva){return *reinterpret_cast<T*>(g_base+rva);}
bool Readable(const void* pointer,SIZE_T bytes){uintptr_t p=reinterpret_cast<uintptr_t>(pointer);if(!p||bytes>UINTPTR_MAX-p)return false;
    const uintptr_t end=p+bytes;while(p<end){MEMORY_BASIC_INFORMATION m{};
        if(!VirtualQuery(reinterpret_cast<void*>(p),&m,sizeof(m))||m.State!=MEM_COMMIT||(m.Protect&(PAGE_GUARD|PAGE_NOACCESS)))return false;
        const DWORD mode=m.Protect&255;if(mode!=PAGE_READONLY&&mode!=PAGE_READWRITE&&mode!=PAGE_WRITECOPY&&mode!=PAGE_EXECUTE_READ&&mode!=PAGE_EXECUTE_READWRITE&&mode!=PAGE_EXECUTE_WRITECOPY)return false;
        const uintptr_t next=reinterpret_cast<uintptr_t>(m.BaseAddress)+m.RegionSize;if(next<=p)return false;p=next;}return true;}
bool Writable(const void* pointer,SIZE_T bytes){if(!Readable(pointer,bytes))return false;uintptr_t p=reinterpret_cast<uintptr_t>(pointer),end=p+bytes;
    while(p<end){MEMORY_BASIC_INFORMATION m{};if(!VirtualQuery(reinterpret_cast<void*>(p),&m,sizeof(m)))return false;
        const DWORD mode=m.Protect&255;if(mode!=PAGE_READWRITE&&mode!=PAGE_WRITECOPY&&mode!=PAGE_EXECUTE_READWRITE&&mode!=PAGE_EXECUTE_WRITECOPY)return false;
        p=reinterpret_cast<uintptr_t>(m.BaseAddress)+m.RegionSize;}return true;}
uintptr_t DecodePacked(uint32_t value){return value?(At<uintptr_t>(0x2B0D720+8*((value&0x7fffffffU)>>25))|(value&0x1ffffffU)):0;}
bool IsInteger(double x,double lo,double hi){return isfinite(x)&&floor(x)==x&&x>=lo&&x<=hi;}
double values[1024]{};bool valid[1024]{},supported[1024]{};
void SnapshotValue(unsigned i,double v){values[i]=v;valid[i]=true;}
void SupportCapability(unsigned i){supported[i]=true;}
namespace command_challenge{uint64_t bridge=0xABCDEF0112345678ULL;uintptr_t bridgeBase=0;}
#include "../../src/KH2Trainer.Bridge/MechanicsAttackFeatures.inl"
using namespace mechanics_attack;
constexpr uintptr_t BarRva=0x2A30000,TableRva=BarRva+256;
unsigned checks=0,failures=0;
void Check(bool ok,const char* why){++checks;if(!ok){++failures;printf("FAIL: %s\n",why);}}
TrainerContext Context(){return {g_base,g_base+0x10000,g_base+0x20000,true};}
uintptr_t Row(unsigned i){return g_base+TableRva+8+SIZE_T(i)*48;}
uint16_t& Coef(unsigned i){return Field<uint16_t>(Row(i),6);}
uint16_t& Timer(unsigned i){return Field<uint16_t>(Row(i),38);}
void Setup(){
    memset(reinterpret_cast<void*>(g_base+BarRva-16),0,0x30010);
    for(unsigned i=0;i<3;++i){leases[i]={};retiredOwners[i]=0;}
    lastPoll=0;testNow=100000;testControlled=testHost=testIdentity=true;
    testFullScans=testSpanReads=testCasCalls=testFailCasAt=0;g_gameThread=GetCurrentThreadId();
    testForeignCasAddress=0;testForeignCasValue=0;
    At<uintptr_t>(0x9BA920)=g_base+0x18000;At<uintptr_t>(0x716868)=g_base+0x19000;
    memset(reinterpret_cast<void*>(g_base+0x717008),0,10);
    command_challenge::bridgeBase=g_base;memset(values,0,sizeof(values));memset(valid,0,sizeof(valid));memset(supported,0,sizeof(supported));
    for(unsigned i=0;i<64;++i)At<uintptr_t>(0x2B0D720+8*i)=g_base+(uintptr_t(i)<<25);
    for(const auto& p:mechanics_attack_pins::Pins)memcpy(reinterpret_cast<void*>(g_base+p.rva),p.bytes,p.size);
    At<uintptr_t>(mechanics_attack_table::BarGlobal)=g_base+BarRva;At<uintptr_t>(mechanics_attack_table::TableGlobal)=g_base+TableRva;
    At<unsigned>(BarRva-16)=0x30000;At<unsigned>(BarRva-12)=0x23234141;At<unsigned>(BarRva-8)=1;
    At<unsigned>(BarRva)=0x01524142;At<int>(BarRva+4)=1;At<uint32_t>(BarRva+8)=BarRva;
    At<uint16_t>(BarRva+16)=2;At<unsigned>(BarRva+20)=mechanics_attack_table::Tag;At<uint32_t>(BarRva+24)=TableRva;
    At<unsigned>(BarRva+28)=8+2713*48+256;At<unsigned>(TableRva)=6;At<unsigned>(TableRva+4)=2713;
    for(unsigned i=0;i<2713;++i)Field<unsigned>(Row(i))=i<958?i+1:i<963?628u<<16:i<1058?(631u<<16)+i-963:(675u<<16)+i-1060;
    for(const auto& r:mechanics_attack_pins::Rows)memcpy(reinterpret_cast<void*>(Row(r.index)),r.bytes,48);
}
TrainerResult StartCommand(unsigned kind,unsigned main,unsigned follow,unsigned spacing=100,unsigned seconds=0,uint64_t owner=0,uint64_t bridge=0){
    double a[8]={double(main),double(follow),double(spacing),double(seconds),double(uint32_t(owner)),double(uint32_t(owner>>32)),double(uint32_t(bridge)),double(uint32_t(bridge>>32))};
    TrainerResult r{};Check(MechanicsAttackHandle(Context(),720+2*kind,a,r),"start command dispatched");return r;}
TrainerResult StopCommand(unsigned kind,uint64_t owner=0,uint64_t bridge=0){
    double a[8]={double(uint32_t(owner)),double(uint32_t(owner>>32)),double(uint32_t(bridge)),double(uint32_t(bridge>>32))};
    TrainerResult r{};Check(MechanicsAttackHandle(Context(),721+2*kind,a,r),"stop command dispatched");return r;}
void Advance(unsigned ms=101){testNow+=ms;MechanicsAttackTick(Context());}
bool EmptyFields(unsigned at){for(unsigned i=0;i<7;++i)if(values[at+i]!=0)return false;return true;}
}
int main(){
    void* allocation=VirtualAlloc(nullptr,0x5000000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
    if(!allocation)return 2;g_base=(reinterpret_cast<uintptr_t>(allocation)+0x1ffffff)&~uintptr_t(0x1ffffff);
    Setup();Span s;Check(ReadSpan(s),"real packed decoder admits image-arena battle table");Check(FullOrder(s),"bounded key stream and fixed selected row positions admitted");
    Check(mechanics_attack_table::RowMember(s,Row(958))&&!mechanics_attack_table::RowMember(s,Row(958)+1)&&!mechanics_attack_table::RowMember(s,Row(2713)),"membership rejects unaligned row and string tail");
    MechanicsAttackCapabilities();for(unsigned i=0;i<1024;++i)Check(supported[i]==(i>=720&&i<=749),"exact capability range");
    MechanicsAttackSnapshot(Context());Check(values[749]==7,"all three original families ready");Check(EmptyFields(726)&&EmptyFields(733)&&EmptyFields(740),"empty leases publish entirely zero blocks");
    const unsigned scans=testFullScans,reads=testSpanReads;for(unsigned i=0;i<600;++i)Advance();Check(testFullScans==scans&&testSpanReads==reads,"idle tick performs no table scans");
    Check(StartCommand(0,50,5,50).code==0,"manual brush tuning accepted");Check(Coef(1058)==50&&Coef(1059)==5&&Timer(1058)==4&&Timer(1059)==4,"brush primary, alternating and spacing fields tuned");
    BYTE probe[48];memcpy(probe,reinterpret_cast<void*>(Row(1060)),48);
    Check(StartCommand(1,120,60,200).code==0&&StartCommand(2,40,10,25).code==0,"three independent profiles coexist");
    Check(Coef(960)==120&&Coef(961)==60&&Timer(960)==32&&Timer(961)==32&&Coef(962)==200&&Timer(962)==16,"dice primary/follow tuning and next-phase spacing preserve next-phase damage");
    Check(Coef(958)==40&&Coef(959)==10&&Timer(958)==1&&Timer(959)==1&&!memcmp(probe,reinterpret_cast<void*>(Row(1060)),48),"card tuning preserves complete probe675 row");
    MechanicsAttackSnapshot(Context());Check(values[749]==0&&values[726]==1&&values[733]==1&&values[740]==1,"active families not advertised as free");
    Check(StopCommand(0).code==0&&leases[0].state==Empty&&leases[1].state==Active&&leases[2].state==Active,"manual stop affects only matching family");
    Check(Coef(1058)==25&&Coef(1059)==0&&Timer(1058)==8,"brush exact original values restored");
    MechanicsAttackReset(Context());Check(Coef(960)==100&&Coef(961)==50&&Timer(962)==8&&Coef(958)==25&&Coef(959)==0,"reset restores all three owned families");

    const uint64_t owner=0x1020304050607080ULL,foreign=0x1020304050607081ULL,bridge=command_challenge::bridge;
    Setup();Check(StartCommand(1,150,75,75,30,owner,bridge).code==0,"owned timed profile accepted");
    const DWORD initial=leases[1].started;Advance(5000);
    Check(StartCommand(1,150,75,75,30,owner,bridge).code==0&&leases[1].started==initial,"same-owner retry is idempotent without extending deadline");
    Check(StartCommand(1,160,75,75,30,owner,bridge).code!=0,"same-owner changed request cannot replace reward");
    Check(StartCommand(1,150,75,75,30,foreign,bridge).code!=0&&StartCommand(1,150,75).code!=0,"foreign reward and manual cannot steal occupied family");
    Check(StopCommand(1,foreign,bridge).code==0&&StopCommand(1).code==0&&leases[1].owner==owner,"foreign and manual stop preserve owned reward");
    Check(StopCommand(1,owner,bridge+1).code!=0&&leases[1].state==Active,"wrong bridge cannot stop same owner");
    MechanicsAttackSnapshot(Context());Check(values[734]==uint32_t(owner&0xffffffffULL)&&values[735]==uint32_t(owner>>32)&&values[736]==25,"snapshot carries owner and remaining deadline");
    Advance(25000);Check(leases[1].state==Empty&&Coef(960)==100&&Timer(962)==8,"native deadline restores even without host stop");
    Check(StartCommand(1,150,75,75,30,owner,bridge).code!=0&&leases[1].state==Empty,"late duplicate owner cannot revive expired profile");
    Setup();Check(StartCommand(0,75,5).code==0&&StartCommand(0,60,6,200).code==0&&Coef(1058)==60&&Timer(1059)==16,"manual profile can be edited with owned restore/reapply");
    testHost=false;Advance();Check(leases[0].state==Empty&&Coef(1058)==25,"heartbeat loss restores tuning");
    Setup();StartCommand(2,75,5);testControlled=false;Advance();Check(leases[2].state==Empty&&Coef(958)==25,"loading or noncontrollable scene restores tuning");
    Setup();StartCommand(0,75,5);g_gameThread=GetCurrentThreadId()+1;MechanicsAttackReset(Context());Check(leases[0].state==Active&&Coef(1058)==75,"wrong thread performs no cleanup write");g_gameThread=GetCurrentThreadId();MechanicsAttackReset(Context());
    for(unsigned changed=0;changed<14;++changed){Setup();StartCommand(0,75,5);Advance();TrainerContext moved=Context();
        if(changed<10)At<BYTE>(0x717008+changed)=1;
        else if(changed==10)At<uintptr_t>(0x9BA920)+=16;
        else if(changed==11)At<uintptr_t>(0x716868)+=16;
        else if(changed==12)moved.player+=16;else moved.status+=16;
        ++testNow;MechanicsAttackTick(moved);
        Check(leases[0].state==Empty&&Coef(1058)==25,"every scene identity component restores even inside 100ms interval");}

    Setup();StartCommand(0,75,5);Coef(1058)=99;Advance();Check(leases[0].state==Empty&&Coef(1058)==99&&Coef(1059)==0&&Timer(1058)==8,"foreign cell survives while other owned cells are restored");
    Setup();StartCommand(0,75,5);Field<BYTE>(Row(1058),10)^=1;Advance();Check(leases[0].state==Restoring&&Coef(1058)==75&&Coef(1059)==0,"foreign row schema retains unresolved ownership without writing it");
    Field<BYTE>(Row(1058),10)^=1;Advance();Check(leases[0].state==Empty&&Coef(1058)==25,"pending row restoration completes when validated binding returns");
    Setup();StartCommand(0,75,5);const uintptr_t page=Row(1058)&~uintptr_t(4095);DWORD protection=0;
    VirtualProtect(reinterpret_cast<void*>(page),4096,PAGE_READONLY,&protection);StopCommand(0);Check(leases[0].state==Restoring&&Coef(1058)==75,"read-only owned row remains pending");
    VirtualProtect(reinterpret_cast<void*>(page),4096,protection,&protection);Advance();Check(leases[0].state==Empty&&Coef(1058)==25,"pending protection failure retries restoration");
    Setup();StartCommand(0,75,5);At<uintptr_t>(mechanics_attack_table::BarGlobal)=0;StopCommand(0);Check(leases[0].state==Restoring&&Coef(1058)==75,"absent current binding never dereferences old row for cleanup");
    At<uintptr_t>(mechanics_attack_table::BarGlobal)=g_base+BarRva;Advance();Check(leases[0].state==Empty&&Coef(1058)==25,"same validated binding can finish pending cleanup");
    Setup();StartCommand(0,75,5);At<BYTE>(BarRva+12)=1;StopCommand(0);Check(leases[0].state==Empty&&Coef(1058)==75,"replaced BAR identity relinquishes without writing old container");
    Setup();StartCommand(0,75,5,200);for(const auto& r:mechanics_attack_pins::Rows)memcpy(reinterpret_cast<void*>(Row(r.index)),r.bytes,48);
    {const unsigned cas=testCasCalls;Advance();Check(leases[0].state==Empty&&Coef(1058)==25&&Timer(1058)==8&&testCasCalls==cas,"same-address same-header original reload relinquishes without writing replacement rows");}
    Setup();StartCommand(0,25,0,100);{const unsigned cas=testCasCalls;StopCommand(0);Check(leases[0].state==Empty&&testCasCalls==cas,"unchanged baseline cells are never claimed or restored");}
    Setup();testFailCasAt=3;Check(StartCommand(1,150,75,200).code!=0&&leases[1].state==Empty&&Coef(960)==100&&Timer(960)==16&&Coef(961)==50,"partial commit rolls back prior successful cells");
    Setup();testFailCasAt=3;testForeignCasAddress=Row(961)+6;testForeignCasValue=75;
    Check(StartCommand(1,150,75,200).code!=0&&leases[1].state==Empty&&Coef(960)==100&&Timer(960)==16&&Coef(961)==75,"failed commit never adopts or restores an uncommitted foreign desired value");
    Setup();StartCommand(0,75,5);testFailCasAt=testCasCalls+1;StopCommand(0);Check(leases[0].state==Restoring&&Coef(1058)==75,"failed CAS retaining own value remains pending");Advance();Check(leases[0].state==Empty&&Coef(1058)==25,"CAS cleanup retries only retained own value");
    Setup();testNow=0xfffffff0u;StartCommand(0,75,5,100,1);Advance(1001);Check(leases[0].state==Empty,"deadline arithmetic handles DWORD clock wrap");

    Setup();for(const auto& p:mechanics_attack_pins::Pins)for(SIZE_T i=0;i<p.size;++i){At<BYTE>(p.rva+i)^=1;
        Check(StartCommand(0,75,5).code!=0&&leases[0].state==Empty,"every native pin byte rejects mismatch");At<BYTE>(p.rva+i)^=1;}
    Setup();for(const auto& row:mechanics_attack_pins::Rows)for(unsigned i=0;i<48;++i){if(i==6||i==7||i==38||i==39)continue;
        Field<BYTE>(Row(row.index),i)^=1;
        Span now;Check(ReadSpan(now)&&!FullOrder(now),"every immutable selected row byte is rejected");Field<BYTE>(Row(row.index),i)^=1;}
    Setup();Coef(1058)=26;Check(StartCommand(0,75,5).code!=0&&Coef(1058)==26,"new profile refuses foreign coefficient baseline");
    Setup();Timer(962)=9;Check(StartCommand(1,75,5).code!=0&&Timer(962)==9,"dice refuses foreign next-phase timer baseline");
    Setup();Field<unsigned>(Row(957))=0xffffffffu;Check(StartCommand(0,75,5).code!=0,"unsigned order and signed comparator overflow are rejected");
    Setup();Field<unsigned>(Row(1061))=674u<<16;Check(StartCommand(0,75,5).code!=0,"extra occurrence of owned key is rejected");
    Setup();At<unsigned>(TableRva+4)=2714;Check(!ReadSpan(s),"wrong table count rejected");At<unsigned>(TableRva+4)=2713;
    At<unsigned>(TableRva)=7;Check(!ReadSpan(s),"wrong table version rejected");At<unsigned>(TableRva)=6;
    At<unsigned>(BarRva-12)=0;Check(!ReadSpan(s),"missing allocation magic rejected");At<unsigned>(BarRva-12)=0x23234141;
    At<unsigned>(BarRva-8)=2;Check(!ReadSpan(s),"wrong allocation kind rejected");At<unsigned>(BarRva-8)=1;
    At<unsigned>(BarRva-16)=0xffffffffu;Check(!ReadSpan(s),"oversized allocation rejected");At<unsigned>(BarRva-16)=0x30000;
    At<uint32_t>(BarRva+8)=0;Check(!ReadSpan(s),"invalid BAR self pointer rejected");At<uint32_t>(BarRva+8)=BarRva;
    At<uint32_t>(BarRva+24)=TableRva+1;Check(!ReadSpan(s),"misaligned payload rejected");At<uint32_t>(BarRva+24)=TableRva;
    At<uintptr_t>(mechanics_attack_table::TableGlobal)=g_base+TableRva+48;Check(!ReadSpan(s),"payload must match installed pointer");At<uintptr_t>(mechanics_attack_table::TableGlobal)=g_base+TableRva;
    At<unsigned>(BarRva+28)=47;Check(!ReadSpan(s),"undersized table payload rejected");At<unsigned>(BarRva+28)=8+2713*48+256;
    At<int>(BarRva+4)=2;memcpy(reinterpret_cast<void*>(g_base+BarRva+32),reinterpret_cast<void*>(g_base+BarRva+16),16);At<uint32_t>(BarRva+24)=0;
    Check(!ReadSpan(s),"valid duplicate cannot repair invalid first matching BAR entry");
    Setup();Check(StartCommand(0,401,0).code==2&&StartCommand(0,25,401).code==2&&StartCommand(0,25,0,24).code==2&&StartCommand(0,25,0,401).code==2&&StartCommand(0,25,0,100,121).code==2,"input bounds enforced before writes");
    Check(StartCommand(0,25,0,100,0,owner,bridge).code==2&&StartCommand(0,25,0,100,30,owner,0).code!=0,"owned requests need bounded TTL and matching bridge");
    double bad[8]={NAN,0,100,0};TrainerResult result{};MechanicsAttackHandle(Context(),720,bad,result);Check(result.code==2,"NaN strength rejected");bad[0]=25;bad[4]=0.5;MechanicsAttackHandle(Context(),720,bad,result);Check(result.code==2,"fractional owner rejected");
    Setup();testIdentity=false;MechanicsAttackSnapshot(Context());Check(values[749]==0&&StartCommand(0,50,0).code!=0,"missing bridge identity neither advertises nor starts profile");
    Setup();for(unsigned i=0;i<1000;++i){if(i>=720&&i<=749)continue;Check(!MechanicsAttackHandle(Context(),i,bad,result),"unrelated slots are untouched");}
    VirtualFree(allocation,0,MEM_RELEASE);printf("MechanicsAttackTests: %u checks, %u failures\n",checks,failures);return failures?1:0;
}
