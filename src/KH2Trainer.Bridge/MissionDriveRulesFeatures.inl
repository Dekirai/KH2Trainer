// Mission rule affects normal Drive gain AND normal party admission above1.0.
// It is one local atomic change, not a permanent default or delayed lease.
#pragma once
namespace runtime_rules { namespace mission_rules {
#include "MissionDriveRulesPins.inl"
#ifdef KH2_RUNTIME_RULES_TESTS
DWORD testMemoryType=MEM_IMAGE;bool testForeignAllocation=false;void(*testBeforeCas)()=nullptr;unsigned testReads=0,testWrites=0;
#endif
bool CodeReady(){if(!g_base)return false;for(const auto& p:kPins)
    if(!Range(g_base+p.rva,p.size)||memcmp(reinterpret_cast<void*>(g_base+p.rva),p.bytes,p.size))return false;return true;}
struct View {mission_features::View mission{};float factor=0;};
bool Stable(const TrainerContext& c,const mission_features::View& v){
    return Identity(c)&&mission_features::LivingPlayer(c)&&v.phase==1&&(v.flags&1)&&!(v.flags&0x14)&&
        At<int>(0x716884)==1&&!At<BYTE>(0x9006B0)&&!At<uintptr_t>(0xAC0F48)&&!At<BYTE>(0xABAC58)&&
        !At<BYTE>(0xABAC59)&&!At<BYTE>(0xABADE0)&&!At<uintptr_t>(0x2A11478)&&!At<uintptr_t>(0x2AE8050)&&
        !At<uintptr_t>(0x2AE9FA8)&&!(At<unsigned>(0x2A10504)&2)&&!(At<unsigned>(0x2A11400)&0x20);
}
bool Read(const TrainerContext& c,View& out){
#ifdef KH2_RUNTIME_RULES_TESTS
    ++testReads;
#endif
    out={};if(!mission_features::ReadView(c,out.mission)||!Stable(c,out.mission))return false;
    out.factor=Field<float>(out.mission.mission,1704);return isfinite(out.factor)&&out.factor>=0&&out.factor<=16;
}
bool Cell(uintptr_t address){MEMORY_BASIC_INFORMATION m{};
    if(address!=g_base+mission_features::kStorage+1704||(address&3)||!VirtualQuery(reinterpret_cast<void*>(address),&m,sizeof(m)))return false;
#ifdef KH2_RUNTIME_RULES_TESTS
    m.Type=testMemoryType;if(testForeignAllocation)m.AllocationBase=reinterpret_cast<void*>(g_base+4096);
#endif
    return m.State==MEM_COMMIT&&m.Type==MEM_IMAGE&&m.AllocationBase==reinterpret_cast<void*>(g_base)&&Writable(reinterpret_cast<void*>(address),4);
}
bool Set(const TrainerContext& c,const double a[8],TrainerResult& r){
    unsigned nonce=0;r={2,L"Use a mission Drive-rule factor between 0.25 and 4."};
    if(!Arguments(a,nonce)||!isfinite(a[0])||a[0]<.25||a[0]>4)return true;
    r={3,L"Use an active field mission with a living player and valid native mission rules."};
    if(!Identity(c))return true;if(Replay(MissionDrive,nonce,r))return true;
    const float desired=float(a[0]);View before{},fresh{};
    if(!Read(c,before)||!CodeReady()||desired==before.factor||!Cell(before.mission.mission+1704)||
       !Read(c,fresh)||!mission_features::SameView(before.mission,fresh.mission)||before.factor!=fresh.factor)return true;
    Next(MissionDrive,nonce,before.factor);LONG expected=0,next=0;memcpy(&expected,&before.factor,4);memcpy(&next,&desired,4);
#ifdef KH2_RUNTIME_RULES_TESTS
    if(testBeforeCas)testBeforeCas();
#endif
    // Recheck the current mission immediately before the local CAS. Execution is
    // on the game thread; this is not an atomic lock against unrelated writers.
    if(!Read(c,fresh)||!mission_features::SameView(before.mission,fresh.mission)){receipt.outcome=SceneEnded;return true;}
    if(fresh.factor!=before.factor){receipt.outcome=Changed;return true;}
#ifdef KH2_RUNTIME_RULES_TESTS
    ++testWrites;
#endif
    if(InterlockedCompareExchange(reinterpret_cast<volatile LONG*>(fresh.mission.mission+1704),next,expected)!=expected){receipt.outcome=Changed;return true;}
    View after{};if(!Read(c,after)||!mission_features::SameView(before.mission,after.mission)){receipt.outcome=SceneEnded;return true;}
    if(after.factor!=desired){receipt.outcome=Changed;return true;}
    receipt.after=desired;receipt.outcome=Completed;r={0,L"Mission Drive rule changed until native mission reinitialization. It scales normal Drive gains; values above 1 also bypass the verified normal Drive-party checks."};return true;
}
struct Cache {bool known=false,valid=false,ready=false;DWORD at=0;uint64_t key[20]{};float factor=0;}cache;
unsigned Observe(const TrainerContext& c){
    const bool identity=Identity(c);uint64_t key[20]{};
    if(identity){key[0]=command_challenge::bridge;key[1]=c.sceneReady;key[2]=c.player;key[3]=c.status;
        key[4]=At<uintptr_t>(mission_features::kMission);key[5]=At<uintptr_t>(mission_features::kDescriptor);
        key[6]=At<uintptr_t>(0x716868);key[7]=At<unsigned>(0x716884);key[8]=At<uintptr_t>(0x9BA920);key[9]=At<uintptr_t>(0x9BA888);
        key[10]=At<uint64_t>(0x717008);key[11]=At<unsigned short>(0x717010);
        key[12]=At<unsigned>(0x2A10504);key[13]=At<unsigned>(0x2A11400);
        key[14]=At<BYTE>(0x9006B0)||At<uintptr_t>(0xAC0F48)||At<BYTE>(0xABAC58)||At<BYTE>(0xABAC59)||At<BYTE>(0xABADE0)||At<uintptr_t>(0x2A11478)||At<uintptr_t>(0x2AE8050)||At<uintptr_t>(0x2AE9FA8);
        if(key[4]==g_base+mission_features::kStorage){key[15]=Field<uint64_t>(uintptr_t(key[4]));key[16]=Field<unsigned>(uintptr_t(key[4]),1072);key[17]=Field<unsigned>(uintptr_t(key[4]),1704);}
        if(Range(c.status,632))key[18]=(Field<int>(c.status)>0?1:0)|(uint64_t(Field<unsigned>(c.status,616))<<32);
        if(Range(c.player,2492))key[19]=(Field<uintptr_t>(c.player,1472)==c.status?1:0)|(uint64_t(Field<unsigned>(c.player,2488)&4)<<32);}
    const DWORD now=GetTickCount();if(!identity||!cache.known||memcmp(key,cache.key,sizeof(key))||DWORD(now-cache.at)>=500){
        cache={};cache.known=true;cache.at=now;memcpy(cache.key,key,sizeof(key));View v{};
        if(identity&&Read(c,v)&&CodeReady()){cache.valid=true;cache.factor=v.factor;cache.ready=Cell(v.mission.mission+1704);}}
    if(identity&&cache.valid)SnapshotValue(888,cache.factor);return identity&&cache.ready?4:0;
}
}}

bool RuntimeRulesHandle(const TrainerContext& c,unsigned slot,const double a[8],TrainerResult& r){
    if(slot<880||slot>896)return false;r={1,L"Runtime-rule observations are read-only."};if(slot>882)return true;
    const unsigned before=runtime_rules::receipt.serial;
    __try{
        if(slot==880)return runtime_rules::ship_rules::ChangeFormation(c,a,r);
        if(slot==881)return runtime_rules::ship_rules::Repair(c,a,r);
        return runtime_rules::mission_rules::Set(c,a,r);
    }__finally{
        if(runtime_rules::receipt.serial!=before){
            if(runtime_rules::receipt.outcome==runtime_rules::Accepted)runtime_rules::receipt.outcome=runtime_rules::Changed;
            runtime_rules::ship_rules::Invalidate();runtime_rules::mission_rules::cache={};
        }
    }
}
void RuntimeRulesCapabilities(){for(unsigned i=880;i<=896;++i)SupportCapability(i);}
void RuntimeRulesSnapshot(const TrainerContext& c){
    using namespace runtime_rules;ClearBridge(c);const bool identity=Identity(c);
    SnapshotValue(883,ship_rules::Observe(c)|mission_rules::Observe(c));
    SnapshotValue(889,receipt.serial);SnapshotValue(890,receipt.outcome);SnapshotValue(891,receipt.kind);SnapshotValue(892,receipt.nonce);
    SnapshotValue(893,receipt.before);SnapshotValue(894,receipt.after);const uint64_t bridge=identity?command_challenge::bridge:0;
    SnapshotValue(895,uint32_t(bridge));SnapshotValue(896,uint32_t(bridge>>32));
}
void RuntimeRulesTick(const TrainerContext&){/* Synchronous one-shots; no pending work or idle scans. */}
void RuntimeRulesReset(const TrainerContext&){runtime_rules::ship_rules::Invalidate();runtime_rules::mission_rules::cache={};}
