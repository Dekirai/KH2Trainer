// Runtime rules are explicit one-shots. No persistent hook, delayed restoration
// or profile replay. Include after GummiMechanics and MissionFeatures.
#pragma once
namespace runtime_rules {
enum Outcome:unsigned { Never,Accepted,Completed,Changed,SceneEnded,TimedOut,Rejected };
enum Kind:unsigned { NoKind,Formation,AutoRepair,MissionDrive };
struct Receipt { unsigned serial=0,outcome=0,kind=0,nonce=0;double before=0,after=0;uint64_t bridge=0; } receipt;
template<class T>T& Field(uintptr_t p,SIZE_T n=0){return *reinterpret_cast<T*>(p+n);}
bool Range(uintptr_t p,SIZE_T n){return p&&n<=UINTPTR_MAX-p&&Readable(reinterpret_cast<void*>(p),n);}
bool Identity(const TrainerContext& c){return c.base==g_base&&gummi::HostAndThreadReady()&&command_challenge::Identity(c);}
void Next(unsigned kind,unsigned nonce,double before){if(++receipt.serial==0)++receipt.serial;
    receipt={receipt.serial,Accepted,kind,nonce,before,before,command_challenge::bridge};}
bool Replay(unsigned kind,unsigned nonce,TrainerResult& r){
    if(!nonce||receipt.nonce!=nonce||receipt.bridge!=command_challenge::bridge)return false;
    const bool complete=receipt.kind==kind&&receipt.outcome==Completed;
    r={complete?0:3,complete?L"This exact runtime-rule request was already confirmed; it was not repeated.":L"This runtime-rule nonce was already used; no action was repeated."};return true;
}
bool Arguments(const double a[8],unsigned& nonce){if(!a||!IsInteger(a[1],0,4294967295.))return false;
    for(unsigned i=2;i<8;++i)if(a[i]!=0)return false;nonce=unsigned(a[1]);return true;}
void ClearBridge(const TrainerContext& c){if(Identity(c)&&receipt.bridge&&receipt.bridge!=command_challenge::bridge)receipt={};}
namespace ship_rules {
#include "GummiRulesPins.inl"
template<SIZE_T N>bool Match(const Pin(&pins)[N]){if(!g_base)return false;for(const auto& p:pins)
    if(!Range(g_base+p.rva,p.size)||memcmp(reinterpret_cast<void*>(g_base+p.rva),p.bytes,p.size))return false;return true;}
using AddRepairFn=void(__fastcall*)(uintptr_t,int);
using FormationFn=void(__fastcall*)(uintptr_t,int);
#ifdef KH2_RUNTIME_RULES_TESTS
AddRepairFn testRepair=nullptr;FormationFn testFormation=nullptr;unsigned testContextReads=0,testRepairCalls=0,testFormationCalls=0,testPartVisits=0;
#endif
struct RepairView {gummi::Context context{};uintptr_t table=0,row=0;int amount=0;float period=0,timer=0;};
bool Base(const TrainerContext& host,gummi::Context& c){
#ifdef KH2_RUNTIME_RULES_TESTS
    ++testContextReads;
#endif
    return Identity(host)&&gummi::BuildContext(c)&&gummi::ActionReady(c);
}
bool ReadRepair(const TrainerContext& host,RepairView& out,const gummi::Context* shared=nullptr){
    out={};auto& c=out.context;
    if(shared)c=*shared;else if(!Base(host,c))return false;
    const uintptr_t table=At<uintptr_t>(0xAEF508),row=Field<uintptr_t>(c.player,1376);
    if(!Range(table,8))return false;const int count=Field<int>(table,4);
    if(count<=0||count>512||table>UINTPTR_MAX-8-128*SIZE_T(count)||!Range(table+8,128*SIZE_T(count))||
       row<table+8||row>table+8+128*SIZE_T(count-1)||(row-table-8)%128||Field<int>(row)!=0)return false;
    // The constructor obtains the first systemparam row whose ID is zero.
    for(uintptr_t p=table+8;p<row;p+=128)if(Field<int>(p)==0)return false;
    const int amount=Field<int>(c.state,76);const float period=Field<float>(row,88),timer=Field<float>(c.player,1524);
    if(amount<0||amount>999||!isfinite(period)||period<=0||period>36000||!isfinite(timer)||timer< -36000||timer>36000)return false;
    out.table=table;out.row=row;out.amount=amount;out.period=period;out.timer=timer;return true;
}
bool SameRepair(const RepairView& a,const RepairView& b){return gummi::SameLifetime(a.context,b.context)&&a.table==b.table&&a.row==b.row&&
    a.amount==b.amount&&a.period==b.period&&a.timer==b.timer&&a.context.maxHp==b.context.maxHp;}
bool Repair(const TrainerContext& host,const double a[8],TrainerResult& r){
    unsigned nonce=0;r={2,L"Set a whole repair amount from 0 to 999, no greater than the ship's maximum HP."};
    if(!Arguments(a,nonce)||!IsInteger(a[0],0,999))return true;
    r={3,L"Use a living ship in an active Gummi mission with valid native repair parameters."};
    if(!Identity(host))return true;if(Replay(AutoRepair,nonce,r))return true;
    RepairView before{},fresh{};const int desired=int(a[0]);
    if(!ReadRepair(host,before)||!Match(repairPins)||desired>before.context.maxHp||desired==before.amount||
       !Writable(reinterpret_cast<void*>(before.context.state+76),4)||!ReadRepair(host,fresh)||!SameRepair(before,fresh))return true;
    Next(AutoRepair,nonce,before.amount);AddRepairFn fn=reinterpret_cast<AddRepairFn>(g_base+0x225DA0);
#ifdef KH2_RUNTIME_RULES_TESTS
    ++testRepairCalls;if(testRepair)fn=testRepair;
#endif
    fn(fresh.context.state,desired-fresh.amount);
    RepairView after{};if(!ReadRepair(host,after)||!gummi::SameLifetime(before.context,after.context)||before.row!=after.row||before.table!=after.table){receipt.outcome=SceneEnded;return true;}
    if(after.amount!=desired||after.period!=before.period||after.timer!=before.timer){receipt.outcome=Changed;return true;}
    receipt.after=desired;receipt.outcome=Completed;
    r={0,L"Native automatic-repair amount changed. The normal repair cycle applies it; 0 disables repair. This runtime setting lasts until native ship-state reinitialization."};return true;
}
constexpr int formationModes[4]={0,1,2,5};
struct FormationView {gummi::Context context{};uintptr_t object=0,pets[2]{};int index=0,mode=0,space=0;
    uintptr_t parts[128]{},guns[256]{};unsigned partCount=0,gunCount=0;};
bool Unique(uintptr_t* items,unsigned& count,unsigned maximum,uintptr_t p){if(count>=maximum)return false;
    for(unsigned i=0;i<count;++i)if(items[i]==p)return false;items[count++]=p;return true;}
bool Matrix(uintptr_t address){if(!Range(address,64))return false;double m[4][4]{};
    for(unsigned r=0;r<4;++r)for(unsigned c=0;c<4;++c){const float v=Field<float>(address,16*r+4*c);if(!isfinite(v)||fabsf(v)>10000000)return false;m[r][c]=v;}
    // The original conversion inverts these matrices. Reject singular/unstable
    // input rather than allowing nonfinite transformed companion positions.
    for(unsigned c=0;c<4;++c){unsigned pivot=c;for(unsigned r=c+1;r<4;++r)if(fabs(m[r][c])>fabs(m[pivot][c]))pivot=r;
        if(fabs(m[pivot][c])<.000001)return false;if(pivot!=c)for(unsigned k=0;k<4;++k){const double v=m[c][k];m[c][k]=m[pivot][k];m[pivot][k]=v;}
        for(unsigned r=c+1;r<4;++r){const double factor=m[r][c]/m[c][c];for(unsigned k=c;k<4;++k)m[r][k]-=factor*m[c][k];}}
    return true;
}
bool PartGuns(FormationView& v,uintptr_t part,int type){
    if(type!=1&&type!=3)return type!=13; // Type13 dispatches an unbound virtual callback.
    const SIZE_T head=type==1?1448:1440;if(!Range(part,head+8))return false;
    uintptr_t gun=Field<uintptr_t>(part,head);
    while(gun){
        if(!Range(gun,168)||!Unique(v.guns,v.gunCount,256,gun)||Field<uintptr_t>(gun,56)!=part)return false;
        const unsigned id=Field<BYTE>(gun,146);const bool touched=type==3||(id>=64&&(id<=67||(id>=73&&id<=75)));
        if(touched&&!Writable(reinterpret_cast<void*>(gun+156),4))return false;
        const uint32_t raw=Field<uint32_t>(gun,164);gun=DecodePacked(raw);if(raw&&!gun)return false;
    }return true;
}
bool Pet(FormationView& v,uintptr_t pet,unsigned index){
    if(!pet)return true;
    if(!Range(pet,1440)||DecodePacked(Field<uint32_t>(pet))!=g_base+0x7303D0||
       Field<uintptr_t>(g_base+0x7303D0)!=g_base+FriendVtable||Field<unsigned>(pet,1080)!=index||
       (Field<BYTE>(pet,508)&1)||Field<uintptr_t>(pet,1088)!=g_base+gummi_mechanics::ShipVtable||
       Field<uintptr_t>(pet,1088+200)!=v.context.state)return false;
    uintptr_t part=Field<uintptr_t>(pet,1088+152);
    while(part){
#ifdef KH2_RUNTIME_RULES_TESTS
        ++testPartVisits;
#endif
        if(!Range(part,1348)||!Unique(v.parts,v.partCount,128,part)||(Field<BYTE>(part,508)&1))return false;
        const int type=Field<int>(part,1224);if(type<0||type>255||!PartGuns(v,part,type))return false;
        const uint32_t raw=Field<uint32_t>(part,1344);part=DecodePacked(raw);if(raw&&!part)return false;
    }return true;
}
bool ReadFormation(const TrainerContext& host,FormationView& out,const gummi::Context* shared=nullptr){
    out={};auto& c=out.context;if(shared)c=*shared;else if(!Base(host,c))return false;
    const uintptr_t p=c.player,f=p+1688;out.object=f;out.pets[0]=Field<uintptr_t>(p,1672);out.pets[1]=Field<uintptr_t>(p,1680);
    if((c.flags&0x100)||!(Field<unsigned>(c.state,84)&2)||(!out.pets[0]&&!out.pets[1])||
       (out.pets[0]&&out.pets[0]==out.pets[1])||Field<uintptr_t>(f)!=g_base+FormationVtable||
       Field<uintptr_t>(f,144)!=p||Field<uintptr_t>(f,152)!=out.pets[0]||Field<uintptr_t>(f,160)!=out.pets[1])return false;
    out.index=Field<int>(p,2952);out.mode=Field<int>(f,136);out.space=Field<int>(f,168);
    if(out.index<0||out.index>3||out.mode!=formationModes[out.index]||out.space!=(out.mode==5?1:0)||
       !Writable(reinterpret_cast<void*>(f+8),328)||!Writable(reinterpret_cast<void*>(p+2952),4)||
       !Matrix(g_base+0x729740+28)||!Matrix(p+104)||
       !isfinite(At<float>(0xAEA1A0+144))||fabsf(At<float>(0xAEA1A0+144))>1000000)return false;
    for(unsigned i=0;i<32;++i){const float x=Field<float>(f,8+4*i);if(!isfinite(x)||fabsf(x)>10000000)return false;}
    return Pet(out,out.pets[0],0)&&Pet(out,out.pets[1],1);
}
bool SameFormation(const FormationView& a,const FormationView& b){return gummi::SameLifetime(a.context,b.context)&&
    a.object==b.object&&a.pets[0]==b.pets[0]&&a.pets[1]==b.pets[1]&&a.index==b.index&&a.mode==b.mode&&a.space==b.space&&
    a.partCount==b.partCount&&a.gunCount==b.gunCount&&!memcmp(a.parts,b.parts,sizeof(a.parts))&&!memcmp(a.guns,b.guns,sizeof(a.guns));}
bool ChangeFormation(const TrainerContext& host,const double a[8],TrainerResult& r){
    unsigned nonce=0;r={2,L"Choose the next (+1) or previous (-1) native Teeny Ship formation."};
    if(!Arguments(a,nonce)||(a[0]!=1&&a[0]!=-1))return true;
    r={3,L"Use installed Teeny Ships with the formation ability in an active normal Gummi section. This part configuration must support verified native weapon-mode changes."};
    if(!Identity(host))return true;if(Replay(Formation,nonce,r))return true;
    FormationView before{},fresh{};if(!ReadFormation(host,before)||!Match(formationPins)||
       !ReadFormation(host,fresh)||!SameFormation(before,fresh))return true;
    const int desired=(before.index+int(a[0])+4)%4;Next(Formation,nonce,before.index+1);
    if(InterlockedCompareExchange(reinterpret_cast<volatile LONG*>(fresh.context.player+2952),desired,fresh.index)!=fresh.index){receipt.outcome=Changed;return true;}
    FormationFn fn=reinterpret_cast<FormationFn>(g_base+0x22C640);
#ifdef KH2_RUNTIME_RULES_TESTS
    ++testFormationCalls;if(testFormation)fn=testFormation;
#endif
    fn(fresh.object,formationModes[desired]);
    FormationView after{};if(!ReadFormation(host,after)){receipt.outcome=Changed;return true;}
    if(!gummi::SameLifetime(before.context,after.context)||before.pets[0]!=after.pets[0]||before.pets[1]!=after.pets[1]){receipt.outcome=SceneEnded;return true;}
    if(after.index!=desired||after.mode!=formationModes[desired]||after.space!=(after.mode==5?1:0)){receipt.outcome=Changed;return true;}
    receipt.after=desired+1;receipt.outcome=Completed;r={0,L"The selected native Teeny Ship formation was confirmed, including its normal weapon-mode changes."};return true;
}
struct Cache {bool known=false,repair=false,formation=false;DWORD at=0;uint64_t key[35]{};int amount=0,index=0;float period=0;unsigned ready=0;}cache;
void Invalidate(){cache={};}
unsigned Observe(const TrainerContext& host){
    const bool identity=Identity(host);uint64_t key[35]{};gummi_mechanics::ContextKey basic{};
    const bool valid=identity&&gummi_mechanics::CheapKey(host,basic);memcpy(key,basic.value,sizeof(basic.value));
    if(valid){const uintptr_t p=uintptr_t(basic.value[1]);key[22]=Field<uintptr_t>(p,1376);key[23]=Field<uintptr_t>(p,1672);key[24]=Field<uintptr_t>(p,1680);
        key[25]=Field<unsigned>(p,2952)|(uint64_t(Field<unsigned>(p+1688,136))<<32);
        key[26]=Field<unsigned>(p+1392,76)|(uint64_t(Field<unsigned>(p+1392,84))<<32);key[27]=At<uintptr_t>(0xAEF508);
        key[28]=Field<unsigned>(p,5132);key[29]=command_challenge::bridge;
        key[30]=Field<uintptr_t>(p+1688);key[31]=Field<uintptr_t>(p+1688,144);key[32]=Field<uintptr_t>(p+1688,152);
        key[33]=Field<uintptr_t>(p+1688,160);key[34]=Field<unsigned>(p+1688,168);}
    const DWORD now=GetTickCount();if(!identity||!cache.known||memcmp(key,cache.key,sizeof(key))||DWORD(now-cache.at)>=500){
        cache={};cache.known=true;cache.at=now;memcpy(cache.key,key,sizeof(key));gummi::Context c{};
        if(valid&&Base(host,c)){
            RepairView repair{};if(Match(repairPins)&&ReadRepair(host,repair,&c)){cache.repair=true;cache.amount=repair.amount;cache.period=repair.period;
                if(Writable(reinterpret_cast<void*>(c.state+76),4))cache.ready|=2;}
            FormationView formation{};if(Match(formationPins)&&ReadFormation(host,formation,&c)){cache.formation=true;cache.index=formation.index;cache.ready|=1;}}}
    if(identity&&cache.repair){SnapshotValue(884,cache.amount);SnapshotValue(885,cache.period);}
    if(identity&&cache.formation){SnapshotValue(886,cache.index+1);SnapshotValue(887,4);}
    return identity?cache.ready:0;
}
}
}
