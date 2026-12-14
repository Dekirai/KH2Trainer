// Owned tuning of the original M_EX950 attack parameter families.
// No native attack creation, actor pointers, hooks, save writes or Probe675 edits.
#pragma once
#include "MechanicsAttackTableSupport.inl"
#include "MechanicsAttackPins.inl"
namespace mechanics_attack {
using mechanics_attack_table::Field;using mechanics_attack_table::Range;using mechanics_attack_table::Span;
constexpr unsigned FirstSlot=720,LastSlot=749;
enum State:unsigned{Empty=0,Active=1,Restoring=2};
struct Cell{unsigned row=0,offset=0;uint16_t before=0,expected=0;bool owned=false;};
struct Scene{uintptr_t player=0,status=0,heap=0,scheduler=0;BYTE room[10]{};};
struct Lease{State state=Empty;uint64_t owner=0;Span binding{};Scene scene{};DWORD started=0,duration=0;
    unsigned main=0,follow=0,spacing=0;Cell cells[6]{};unsigned count=0;};
Lease leases[3]{};DWORD lastPoll=0;uint64_t retiredOwners[3]{};
#ifdef KH2_MECHANICS_ATTACK_TESTS
DWORD testNow=100000;bool testControlled=true,testHost=true,testIdentity=true;
unsigned testFullScans=0,testSpanReads=0,testCasCalls=0;unsigned testFailCasAt=0;
uintptr_t testForeignCasAddress=0;uint16_t testForeignCasValue=0;
#endif
DWORD Now(){
#ifdef KH2_MECHANICS_ATTACK_TESTS
    return testNow;
#else
    return GetTickCount();
#endif
}
bool Thread(){return g_base&&g_gameThread&&GetCurrentThreadId()==g_gameThread;}
bool Identity(const TrainerContext& c){
#ifdef KH2_MECHANICS_ATTACK_TESTS
    return Thread()&&c.base==g_base&&testIdentity;
#else
    return command_challenge::Identity(c);
#endif
}
uint64_t Bridge(){return command_challenge::bridge;}
bool HostFresh(){
#ifdef KH2_MECHANICS_ATTACK_TESTS
    return Thread()&&testHost;
#else
    return script_expansion::HostFresh();
#endif
}
bool Controlled(const TrainerContext& c){
#ifdef KH2_MECHANICS_ATTACK_TESTS
    return HostFresh()&&c.base==g_base&&c.sceneReady&&testControlled;
#else
    return script_expansion::Controlled(c);
#endif
}
bool WritableRange(uintptr_t p,SIZE_T n){return Range(p,n)&&Writable(reinterpret_cast<void*>(p),n);}
bool CaptureScene(const TrainerContext& c,Scene& out){
    if(c.base!=g_base||!Range(g_base+0x9BA920,8)||!Range(g_base+0x716868,8)||!Range(g_base+0x717008,10))return false;
    out={c.player,c.status,At<uintptr_t>(0x9BA920),At<uintptr_t>(0x716868),{}};
    memcpy(out.room,reinterpret_cast<void*>(g_base+0x717008),10);return true;
}
bool SameScene(const Scene& saved,const TrainerContext& c){Scene now;
    return CaptureScene(c,now)&&saved.player==now.player&&saved.status==now.status&&saved.heap==now.heap&&
        saved.scheduler==now.scheduler&&!memcmp(saved.room,now.room,10);
}
bool CodeReady(){for(const auto& p:mechanics_attack_pins::Pins)
    if(!Range(g_base+p.rva,p.size)||memcmp(reinterpret_cast<void*>(g_base+p.rva),p.bytes,p.size))return false;return true;}
bool ReadBinding(Span& s){
#ifdef KH2_MECHANICS_ATTACK_TESTS
    ++testSpanReads;
#endif
    return mechanics_attack_table::ReadSpan(s);
}
uintptr_t RowAddress(const Span& s,unsigned row){return s.table+8+SIZE_T(mechanics_attack_pins::Rows[row].index)*48;}
bool RowShape(const Span& s,unsigned row){
    if(row>=_countof(mechanics_attack_pins::Rows))return false;
    const uintptr_t p=RowAddress(s,row);
    if(!mechanics_attack_table::RowMember(s,p))return false;
    // Exactly our WORD fields are mutable. All key, threshold, reaction,
    // category, flags and name-offset bytes retain their original meaning.
    for(unsigned i=0;i<48;++i)if(i!=6&&i!=7&&i!=38&&i!=39&&
        Field<BYTE>(p,i)!=mechanics_attack_pins::Rows[row].bytes[i])return false;
    return true;
}
bool FullOrder(const Span& s){
#ifdef KH2_MECHANICS_ATTACK_TESTS
    ++testFullScans;
#endif
    // Only explicit Start scans the complete key stream. Duplicate leading
    // DWORDs are valid parity rows; extra occurrences of our fixed keys are not.
    unsigned previous=0,seen[7]{};
    for(unsigned i=0;i<s.rows;++i){const uintptr_t r=s.table+8+SIZE_T(i)*48;const unsigned key=Field<unsigned>(r);
        if(key>0x7fffffffU||(i&&key<previous))return false;previous=key;
        const unsigned word=Field<uint16_t>(r,2);const BYTE sub=Field<BYTE>(r,1);
        if(sub||!(word==674||word==629||word==630||word==628))continue;
        bool known=false;for(unsigned j=0;j<_countof(mechanics_attack_pins::Rows);++j)
            if(mechanics_attack_pins::Rows[j].index==i){++seen[j];known=true;break;}
        if(!known)return false;
    }
    for(unsigned i=0;i<_countof(seen);++i)if(seen[i]!=1||!RowShape(s,i))return false;
    return true;
}
unsigned FirstRow(unsigned kind){return kind==0?0:kind==1?2:5;}
unsigned RowCount(unsigned kind){return kind==1?3:2;}
bool FamilyReady(const Span& s,unsigned kind){
    if(kind>=3)return false;
    for(unsigned n=0;n<RowCount(kind);++n){const unsigned row=FirstRow(kind)+n;const uintptr_t p=RowAddress(s,row);
        if(!RowShape(s,row)||!WritableRange(p+6,2)||!WritableRange(p+38,2))return false;
        // Admission preserves other mods: a new profile starts only from its
        // exact original coefficient/timer, and never adopts a foreign value.
        const auto& original=mechanics_attack_pins::Rows[row];
        if(Field<uint16_t>(p,6)!=*reinterpret_cast<const uint16_t*>(original.bytes+6)||
            Field<uint16_t>(p,38)!=*reinterpret_cast<const uint16_t*>(original.bytes+38))return false;
    }return true;
}
bool CompareSwap(uintptr_t address,uint16_t expected,uint16_t desired){
#ifdef KH2_MECHANICS_ATTACK_TESTS
    if(++testCasCalls==testFailCasAt){if(testForeignCasAddress)Field<uint16_t>(testForeignCasAddress)=testForeignCasValue;return false;}
#endif
    return InterlockedCompareExchange16(reinterpret_cast<volatile SHORT*>(address),static_cast<SHORT>(desired),static_cast<SHORT>(expected))==static_cast<SHORT>(expected);
}
bool AnyOwned(const Lease& l){for(unsigned i=0;i<l.count;++i)if(l.cells[i].owned)return true;return false;}
void Forget(Lease& l){if(l.owner)retiredOwners[&l-leases]=l.owner;l={};}
void Cleanup(Lease& l){
    if(l.state==Empty)return;l.state=Restoring;if(!Thread())return;
    Span current;if(!ReadBinding(current))return;
    if(!mechanics_attack_table::Same(current,l.binding)){Forget(l);return;} // Never write an old/replaced container.
    for(unsigned i=0;i<l.count;++i){auto& cell=l.cells[i];if(!cell.owned)continue;
        if(!RowShape(current,cell.row))continue;
        const uintptr_t p=RowAddress(current,cell.row)+cell.offset;
        const uint16_t actual=Field<uint16_t>(p);
        if(actual!=cell.expected||cell.before==cell.expected){cell.owned=false;continue;}
        if(!WritableRange(p,2))continue;
        if(CompareSwap(p,cell.expected,cell.before)){cell.owned=false;continue;}
        // A foreign replacement is final relinquishment; a protection/race
        // failure retaining our exact value remains pending and is retried.
        if(Range(p,2)&&Field<uint16_t>(p)!=cell.expected)cell.owned=false;
    }
    if(!AnyOwned(l))Forget(l);
}
bool SameRequest(const Lease& l,unsigned main,unsigned follow,unsigned spacing,unsigned seconds){return l.main==main&&l.follow==follow&&l.spacing==spacing&&l.duration==seconds*1000;}
bool Intact(const Lease& l){Span s;if(!ReadBinding(s)||!mechanics_attack_table::Same(s,l.binding))return false;
    for(unsigned i=0;i<l.count;++i){const auto& cell=l.cells[i];
        if(!RowShape(s,cell.row)||Field<uint16_t>(RowAddress(s,cell.row),cell.offset)!=cell.expected)return false;}
    return true;}
void Add(Lease& l,const Span& s,unsigned row,unsigned offset,uint16_t desired){
    auto& cell=l.cells[l.count++];cell={row,offset,Field<uint16_t>(RowAddress(s,row),offset),desired,false};
}
bool Start(const TrainerContext& c,unsigned kind,unsigned main,unsigned follow,unsigned spacing,unsigned seconds,uint64_t owner){
    if(kind>=3||main>400||follow>400||spacing<25||spacing>400||seconds>120||(owner&&!seconds)||
        !Identity(c)||!Controlled(c)||!CodeReady())return false;
    Lease& l=leases[kind];
    if(l.state==Active&&((l.duration&&static_cast<DWORD>(Now()-l.started)>=l.duration)||!SameScene(l.scene,c)||!Intact(l)))Cleanup(l);
    if(l.state==Empty&&owner&&retiredOwners[kind]==owner)return false;
    if(l.state!=Empty){
        if(l.owner!=owner)return false;
        if(l.state==Active&&SameRequest(l,main,follow,spacing,seconds))return true; // Never extend TTL on retry.
        if(owner)return false;Cleanup(l);if(l.state!=Empty)return false;
    }
    Span s;Scene scene;if(!CaptureScene(c,scene)||!ReadBinding(s)||!FullOrder(s)||!FamilyReady(s,kind))return false;
    l={};l.state=Restoring;l.owner=owner;l.binding=s;l.scene=scene;l.started=Now();l.duration=seconds*1000;
    l.main=main;l.follow=follow;l.spacing=spacing;
    for(unsigned n=0;n<RowCount(kind);++n){const unsigned row=FirstRow(kind)+n;const uintptr_t p=RowAddress(s,row);
        if(n<2)Add(l,s,row,6,static_cast<uint16_t>(n?follow:main));
        const unsigned timer=Field<uint16_t>(p,38);const unsigned changed=(timer*spacing+50)/100;
        Add(l,s,row,38,static_cast<uint16_t>(changed?changed:1));
    }
    // Metadata exists before the first write, including partial-failure cleanup.
    // Original consumers run outside this game-thread command transaction.
    for(unsigned i=0;i<l.count;++i){auto& cell=l.cells[i];
        if(!CompareSwap(RowAddress(s,cell.row)+cell.offset,cell.before,cell.expected)){Cleanup(l);return false;}
        cell.owned=cell.before!=cell.expected;}
    l.state=Active;return true;
}
void Poll(const TrainerContext& c,bool force=false){
    if(!Thread())return;bool any=false;for(const auto& l:leases)any|=l.state!=Empty;if(!any)return;
    // Scene identity is cheap and checked on every update. Table admission and
    // code/row checks remain throttled, with no key-stream scan here.
    for(auto& l:leases)if(l.state==Active&&!SameScene(l.scene,c))Cleanup(l);
    const DWORD now=Now();if(!force&&static_cast<DWORD>(now-lastPoll)<100)return;lastPoll=now;
    const bool playable=Controlled(c);Span current;const bool binding=ReadBinding(current);
    for(auto& l:leases){if(l.state==Empty)continue;
        bool unchanged=binding&&mechanics_attack_table::Same(current,l.binding);
        if(unchanged)for(unsigned i=0;i<l.count;++i){const auto& cell=l.cells[i];
            if(!RowShape(current,cell.row)||Field<uint16_t>(RowAddress(current,cell.row),cell.offset)!=cell.expected){unchanged=false;break;}}
        if(l.state==Restoring||!playable||!CodeReady()||!unchanged||
            (l.duration&&static_cast<DWORD>(now-l.started)>=l.duration))Cleanup(l);
    }
}
bool OwnerArgs(const double args[8],unsigned p,uint64_t& owner,uint64_t& bridge){
    for(unsigned i=p;i<p+4;++i)if(!IsInteger(args[i],0,4294967295.0))return false;
    owner=uint32_t(args[p])|(uint64_t(uint32_t(args[p+1]))<<32);
    bridge=uint32_t(args[p+2])|(uint64_t(uint32_t(args[p+3]))<<32);return true;
}
}
bool MechanicsAttackHandle(const TrainerContext& c,unsigned slot,const double args[8],TrainerResult& result){
    using namespace mechanics_attack;if(slot<FirstSlot||slot>LastSlot)return false;
    if(slot>725){result={1,L"Attack profile status is read-only."};return true;}
    const bool start=(slot&1)==0;const unsigned kind=(slot-720)/2;uint64_t owner=0,bridge=0;
    if(!OwnerArgs(args,start?4:0,owner,bridge)){result={2,L"Invalid attack-profile ownership token."};return true;}
    if(!Identity(c)||(owner?bridge!=Bridge():bridge!=0)){result={3,L"This attack profile belongs to another trainer session."};return true;}
    if(!start){auto& l=leases[kind];if(l.state!=Empty&&l.owner==owner)Cleanup(l);
        result={0,L"Matching attack-profile cleanup requested; foreign profiles were preserved."};return true;}
    if(!IsInteger(args[0],0,400)||!IsInteger(args[1],0,400)||!IsInteger(args[2],25,400)||
        !IsInteger(args[3],owner?1:0,120)){result={2,L"Use strengths 0–400, spacing 25–400 percent, and duration 0–120 seconds (owned rewards require a duration)."};return true;}
    const bool okay=Start(c,kind,unsigned(args[0]),unsigned(args[1]),unsigned(args[2]),unsigned(args[3]),owner);
    result=okay?TrainerResult{0,L"Original M_EX950 attack profile active. Coefficients are not fixed HP damage; changes apply to these shared attack rows."}:
        TrainerResult{3,L"Attack profile unavailable: use a playable scene with original battle data and a free profile; pending cleanup remains owned."};return true;
}
void MechanicsAttackTick(const TrainerContext& c){mechanics_attack::Poll(c);}
void MechanicsAttackReset(const TrainerContext& c){if(!mechanics_attack::Thread()||c.base!=g_base)return;for(auto& l:mechanics_attack::leases)mechanics_attack::Cleanup(l);}
void MechanicsAttackSnapshot(const TrainerContext& c){
    using namespace mechanics_attack;const bool identity=Identity(c);
    const uint64_t bridge=command_challenge::bridgeBase==g_base?Bridge():0;
    SnapshotValue(747,uint32_t(bridge));SnapshotValue(748,uint32_t(bridge>>32));
    Span s;const bool ready=identity&&Controlled(c)&&CodeReady()&&ReadBinding(s);unsigned mask=0;
    for(unsigned i=0;i<3;++i){const auto& l=leases[i];const unsigned at=726+7*i;
        for(unsigned j=0;j<7;++j)SnapshotValue(at+j,0);
        if(l.state!=Empty){SnapshotValue(at,l.state);SnapshotValue(at+1,uint32_t(l.owner));SnapshotValue(at+2,uint32_t(l.owner>>32));
            const DWORD elapsed=static_cast<DWORD>(Now()-l.started);
            SnapshotValue(at+3,l.state==Active&&l.duration&&elapsed<l.duration?(l.duration-elapsed+999)/1000:0);
            SnapshotValue(at+4,l.main);SnapshotValue(at+5,l.follow);SnapshotValue(at+6,l.spacing);
        }else if(ready&&FamilyReady(s,i))mask|=1u<<i;
    }SnapshotValue(749,mask);
}
void MechanicsAttackCapabilities(){for(unsigned i=720;i<=749;++i)SupportCapability(i);}
