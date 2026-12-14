// Adjacent native EH Sidecar flight transitions. No constructors, hooks or replay.
#pragma once
#include "SidecarRoutePins.inl"
namespace sidecar_route {
using script_expansion::Field;using script_expansion::Range;using script_expansion::WRange;
constexpr uintptr_t Global=0x2B59840,Vtable=0x603F78,TaskTable=0x789710;
enum Outcome:unsigned{Never,Accepted,Started,Changed,SceneEnded,TimedOut,Rejected};
struct Receipt{unsigned serial=0,outcome=0,nonce=0,section=0,previous=0;int direction=0;uint64_t bridge=0;} receipt;
struct View{uintptr_t manager=0,bar=0,mpop=0,animation=0,stream=0,matrices=0,scheduler=0,tasks[5]{};
    unsigned allocation=0;int index=0,phase=0,cursor=0;float position=0,start=0,end=0;script_expansion::Scene scene{};};
struct Key{uint64_t words[22]{};};
struct Cache{bool known=false,valid=false;DWORD at=0;Key key{};} cache;
using StartFn=void(__fastcall*)(uintptr_t,int,bool);
#ifdef KH2_SIDECAR_ROUTE_TESTS
StartFn testStart=nullptr;void(*testBeforeCall)()=nullptr;
unsigned testFullReads=0,testTaskScans=0,testAssetScans=0,testPinChecks=0,testNativeCalls=0;
#endif
bool Identity(const TrainerContext& c){return script_expansion::HostFresh()&&c.base==g_base&&command_challenge::Identity(c);}
bool SceneReady(const TrainerContext& c){return Identity(c)&&combat::PlayerReady(c)&&!At<BYTE>(0xABAC58)&&!At<BYTE>(0xABAC59)&&
    !At<uintptr_t>(0x2A11478)&&!At<uintptr_t>(0x2AE9FA8)&&!At<BYTE>(0xABADE0)&&!(At<unsigned>(0x2A11400)&0x20)&&
    DecodePacked(Field<unsigned>(c.player))==g_base+0x750300&&DecodePacked(Field<unsigned>(c.player,12))==g_base+0x750C68&&
    At<uintptr_t>(0x750C68)==g_base+0x5CE0C8&&(Field<unsigned>(c.player,288)&1)&&Field<unsigned>(c.status,608)==1;}
bool CodeReady(){
#ifdef KH2_SIDECAR_ROUTE_TESTS
    ++testPinChecks;
#endif
    for(const auto& p:sidecar_route_pins::Pins)if(!Range(g_base+p.rva,p.size)||memcmp(reinterpret_cast<void*>(g_base+p.rva),p.bytes,p.size))return false;
    const uintptr_t targets[]={0x553E30,0x554A20,0x549510,0x548BB0,0x554120,0x548EA0,0x548EB0,0x548BC0,0x554080,0x548EC0};
    if(!Range(g_base+Vtable,sizeof(targets)))return false;
    for(unsigned i=0;i<_countof(targets);++i)if(At<uintptr_t>(Vtable+8*i)!=g_base+targets[i])return false;
    return true;
}
bool Finite(uintptr_t p,unsigned n){if(!Range(p,4*SIZE_T(n)))return false;for(unsigned i=0;i<n;++i)if(!isfinite(Field<float>(p,4*i)))return false;return true;}
bool Resource(View& v,bool compare){
    // This resource is the resident archive arena. The animation wrapper and
    // its matrix array are CRT allocations; never apply field-heap headers to them.
    const uintptr_t begin=g_base+0x2A254C0,end=g_base+kh2dev::kImageSize;
    if(v.bar<begin+16||v.bar>end||(v.bar&15)||!Range(v.bar-16,64))return false;
    v.allocation=Field<unsigned>(v.bar-16);
    if(v.allocation<87760||(v.allocation&63)||v.allocation>end-v.bar||Field<unsigned>(v.bar-16,4)!=0x23234141||
       Field<unsigned>(v.bar-16,8)!=1||(Field<unsigned>(v.bar)&0xffffff)!=0x524142||Field<unsigned>(v.bar,4)!=2||
       DecodePacked(Field<unsigned>(v.bar,8))!=v.bar||!Range(v.bar,v.allocation))return false;
    for(unsigned i=0;i<2;++i){const uintptr_t entry=v.bar+16+16*i;
        if(Field<uint16_t>(entry)!=42||Field<uint16_t>(entry,2)||Field<unsigned>(entry,4)!=0x325F6865||
           DecodePacked(Field<unsigned>(entry,8))!=v.bar+(i?384:48)||Field<unsigned>(entry,12)!=(i?87376u:336u))return false;}
    if(v.mpop!=v.bar+48||!Range(v.animation,24)||Field<uintptr_t>(v.animation)!=v.bar+384||Field<int>(v.animation,16)!=20)return false;
    v.stream=Field<uintptr_t>(v.animation);v.matrices=Field<uintptr_t>(v.animation,8);
    if(v.matrices<8||(v.matrices&7)||!Range(v.matrices-8,1288)||Field<uint64_t>(v.matrices-8)!=20||!WRange(v.matrices,1280)||!Finite(v.matrices,320))return false;
    if(compare){
#ifdef KH2_SIDECAR_ROUTE_TESTS
        ++testAssetScans;
#endif
        if(memcmp(reinterpret_cast<void*>(v.mpop),sidecar_route_pins::Mpop,sizeof(sidecar_route_pins::Mpop))||
           memcmp(reinterpret_cast<void*>(v.stream),sidecar_route_pins::Tiaf,sizeof(sidecar_route_pins::Tiaf)))return false;
    }return true;
}
bool Tasks(View& v){
#ifdef KH2_SIDECAR_ROUTE_TESTS
    ++testTaskScans;
#endif
    const uintptr_t entries[]={0x789710,0x789730,0x789190,0x789750,0x7891B0};
    const uintptr_t callbacks[]={0x5538D0,0x553970,0x549240,0x553AB0,0x549310};
    const int priorities[]={14001,30001,30010,300000,300001};
    if(!Range(v.scheduler,72)||Field<uintptr_t>(v.scheduler,32))return false;
    uintptr_t node=Field<uintptr_t>(v.scheduler,16),previous=0;unsigned visits=0,seen=0;int priority=INT_MIN;
    while(node){if(++visits>2048||!Range(node,152)||Field<uintptr_t>(node,88)!=v.scheduler||Field<uintptr_t>(node,128)!=previous||Field<int>(node,100)<priority)return false;
        priority=Field<int>(node,100);
        for(unsigned i=0;i<5;++i){const uintptr_t entry=g_base+entries[i];
            if(Field<uintptr_t>(node)!=g_base+callbacks[i]&&Field<uintptr_t>(node,32)!=entry)continue;
            if((seen&(1u<<i))||!Range(entry,32)||Field<uintptr_t>(node)!=g_base+callbacks[i]||Field<uintptr_t>(node,24)!=v.manager||
               Field<uintptr_t>(node,32)!=entry||Field<unsigned>(node,96)!=1||priority!=priorities[i]||Field<uintptr_t>(node,112)||
               Field<uintptr_t>(node,104)!=(i==4?g_base+0x549320:0)||Field<int>(entry)!=priorities[i]||
               Field<uintptr_t>(entry,8)!=g_base+callbacks[i]||Field<uintptr_t>(entry,16)!=(i==4?g_base+0x549320:0)||Field<uintptr_t>(entry,24)!=node)return false;
            seen|=1u<<i;v.tasks[i]=node;}
        previous=node;node=Field<uintptr_t>(node,120);
    }return seen==31&&previous==Field<uintptr_t>(v.scheduler,24);
}
bool Read(const TrainerContext& c,View& v,bool full){
    v={};if(!SceneReady(c))return false;
    v.manager=At<uintptr_t>(Global);v.scheduler=At<uintptr_t>(0x716868);v.scene=script_expansion::Capture(c);
    if(!WRange(v.manager,336)||Field<uintptr_t>(v.manager)!=g_base+Vtable||Field<int>(v.manager,76)!=5||Field<BYTE>(v.manager,84)!=1||Field<BYTE>(v.manager,284))return false;
    v.bar=Field<uintptr_t>(v.manager,96);v.mpop=Field<uintptr_t>(v.manager,112);v.animation=Field<uintptr_t>(v.manager,120);
    v.index=Field<int>(v.manager,272);v.phase=Field<int>(v.manager,288);v.cursor=Field<int>(v.manager,280);v.position=Field<float>(v.manager,276);
    if(v.index<0||v.index>4||v.phase<0||v.phase>2||v.cursor<0||v.cursor>5||!isfinite(v.position)||!Resource(v,full))return false;
    const uintptr_t row=v.mpop+16+64*SIZE_T(v.index);
    if(Field<uintptr_t>(v.manager,104)!=row)return false;
    v.start=float(Field<int>(row));v.end=float(Field<int>(row,4));
    if(v.start!=0||v.end<150||v.end>450||v.position<v.start||v.position>v.end||!Finite(v.manager+128,36)||
       !isfinite(At<float>(0x717480))||At<float>(0x717480)<=0||At<float>(0x717480)>6)return false;
    if(full){
#ifdef KH2_SIDECAR_ROUTE_TESTS
        ++testFullReads;
#endif
        if(!CodeReady()||!Tasks(v))return false;
    }return true;
}
unsigned Ready(const View& v){if(v.phase||Field<int>(v.manager,292)!=-1)return 0;return(v.cursor<5?1u:0u)|(v.cursor>0?2u:0u);}
bool Same(const View& a,const View& b){return a.manager==b.manager&&a.bar==b.bar&&a.mpop==b.mpop&&a.animation==b.animation&&a.stream==b.stream&&
    a.matrices==b.matrices&&a.allocation==b.allocation&&a.scheduler==b.scheduler&&!memcmp(a.tasks,b.tasks,sizeof(a.tasks))&&
    a.scene.player==b.scene.player&&a.scene.status==b.scene.status&&a.scene.heap==b.scene.heap&&a.scene.scheduler==b.scene.scheduler&&!memcmp(a.scene.room,b.scene.room,10);}
bool KeyFor(const TrainerContext& c,Key& key){key={};if(!SceneReady(c))return false;
    const uintptr_t m=At<uintptr_t>(Global);if(!Range(m,336)||Field<uintptr_t>(m)!=g_base+Vtable||Field<int>(m,76)!=5)return false;
    key.words[0]=m;key.words[1]=c.player;key.words[2]=c.status;key.words[3]=At<uintptr_t>(0x9BA920);key.words[4]=At<uintptr_t>(0x716868);key.words[5]=command_challenge::bridge;
    memcpy(&key.words[6],reinterpret_cast<void*>(g_base+0x717008),10);
    key.words[8]=Field<uintptr_t>(m,96);key.words[9]=Field<uintptr_t>(m,104);key.words[10]=Field<uintptr_t>(m,112);key.words[11]=Field<uintptr_t>(m,120);
    key.words[12]=Field<BYTE>(m,84);key.words[13]=Field<BYTE>(m,284);key.words[14]=Field<unsigned>(m,272);key.words[15]=Field<unsigned>(m,280);
    key.words[16]=Field<unsigned>(m,288);key.words[17]=Field<unsigned>(m,292);key.words[18]=Field<unsigned>(c.status,612);
    const uintptr_t a=Field<uintptr_t>(m,120);if(!Range(a,24))return false;
    key.words[19]=Field<uintptr_t>(a);key.words[20]=Field<uintptr_t>(a,8);key.words[21]=Field<unsigned>(a,16);return true;
}
void Synchronize(){if(receipt.bridge&&receipt.bridge!=command_challenge::bridge){receipt={};cache={};}}
bool Replay(int direction,unsigned nonce,TrainerResult& r){if(!nonce||receipt.nonce!=nonce||receipt.bridge!=command_challenge::bridge)return false;
    const bool okay=receipt.direction==direction&&receipt.outcome==Started;r={okay?0:3,okay?L"This flight transition was already confirmed; it was not started again.":L"This request nonce was already used; no flight transition was repeated."};return true;}
bool HandleRequest(const TrainerContext& c,unsigned slot,const double args[8],TrainerResult& r){
    if(!((slot>=897&&slot<=909)||(slot>=923&&slot<=926)))return false;r={1,L"This flight observation is read-only."};if(slot!=897)return true;
    r={2,L"Choose forward (+1) or backward (-1), with an optional unsigned request nonce."};
    if(!args||(args[0]!=1&&args[0]!=-1)||!IsInteger(args[1],0,4294967295.))return true;for(unsigned i=2;i<8;++i)if(args[i]!=0)return true;
    r={3,L"Use an idle original Xemnas flight section with an available adjacent section."};if(!Identity(c))return true;Synchronize();
    const int direction=int(args[0]);const unsigned nonce=unsigned(args[1]);if(Replay(direction,nonce,r))return true;
    View before{},fresh{};const unsigned required=direction>0?1u:2u;
    if(!Read(c,before,true)||!(Ready(before)&required))return true;
    const int index=before.cursor-(direction<0?1:0);const uint64_t bridge=command_challenge::bridge;
#ifdef KH2_SIDECAR_ROUTE_TESTS
    if(testBeforeCall)testBeforeCall();
#endif
    if(!Read(c,fresh,true)||!Same(before,fresh)||before.index!=fresh.index||before.cursor!=fresh.cursor||before.position!=fresh.position||
       !(Ready(fresh)&required)||bridge!=command_challenge::bridge)return true;
    if(++receipt.serial==0)++receipt.serial;receipt.outcome=Accepted;receipt.nonce=nonce;receipt.direction=direction;receipt.bridge=bridge;
    receipt.section=unsigned(index+1);receipt.previous=unsigned(before.index+1);cache={};
    StartFn fn=reinterpret_cast<StartFn>(g_base+0x5546C0);
#ifdef KH2_SIDECAR_ROUTE_TESTS
    ++testNativeCalls;if(testStart)fn=testStart;
#endif
    fn(fresh.manager,index,direction>0);
    View after{};
    if(bridge!=command_challenge::bridge||!SceneReady(c)||!script_expansion::Same(before.scene,c)||At<uintptr_t>(Global)!=before.manager){receipt.outcome=SceneEnded;return true;}
    if(!Read(c,after,true)||!Same(before,after)||after.index!=index||after.phase!=(direction>0?1:2)||after.cursor!=index+(direction>0?1:0)||
       after.position!=(direction>0?after.start:after.end)||Field<int>(after.manager,292)!=-1){receipt.outcome=Changed;return true;}
    receipt.outcome=Started;r={0,L"The original flight transition started. Its registered movement and camera tasks continue it normally."};return true;
}
bool Handle(const TrainerContext& c,unsigned s,const double a[8],TrainerResult& r){const unsigned previous=receipt.serial;
    __try{return HandleRequest(c,s,a,r);}__finally{if(receipt.serial!=previous&&receipt.outcome==Accepted)receipt.outcome=Changed;}}
void Snapshot(const TrainerContext& c){const bool identity=Identity(c);const uint64_t bridge=identity?command_challenge::bridge:0;if(identity)Synchronize();
    Key key{};const bool known=identity&&KeyFor(c,key);const DWORD now=GetTickCount();
    if(!known)cache={};else if(!cache.known||memcmp(&key,&cache.key,sizeof(key))||DWORD(now-cache.at)>=500){
        cache={};cache.known=true;cache.at=now;cache.key=key;View v{};cache.valid=Read(c,v,true);}
    View current{};const bool valid=known&&cache.valid&&Read(c,current,false);
    SnapshotValue(898,valid?Ready(current):0);
    if(valid){SnapshotValue(899,current.index+1);SnapshotValue(900,current.phase);SnapshotValue(901,current.cursor);SnapshotValue(902,current.position);SnapshotValue(903,current.start);SnapshotValue(904,current.end);}
    SnapshotValue(905,receipt.serial);SnapshotValue(906,receipt.outcome);SnapshotValue(907,receipt.nonce);SnapshotValue(908,receipt.serial?1:0);
    SnapshotValue(909,uint32_t(bridge));SnapshotValue(923,uint32_t(bridge>>32));SnapshotValue(924,receipt.section);SnapshotValue(925,receipt.direction);SnapshotValue(926,receipt.previous);
}
}
bool SidecarRouteHandle(const TrainerContext& c,unsigned s,const double a[8],TrainerResult& r){return sidecar_route::Handle(c,s,a,r);}
void SidecarRouteTick(const TrainerContext&){/* One-shot: no hooks, retained live work or idle scan. */}
void SidecarRouteReset(const TrainerContext&){sidecar_route::cache={};/* Never roll back or restart an accepted native transition. */}
void SidecarRouteSnapshot(const TrainerContext& c){sidecar_route::Snapshot(c);}
void SidecarRouteCapabilities(){for(unsigned i=897;i<=909;++i)SupportCapability(i);for(unsigned i=923;i<=926;++i)SupportCapability(i);}
