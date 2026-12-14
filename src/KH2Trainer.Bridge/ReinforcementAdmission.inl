// Included inside reinforcement, after Proposal. Full checks run only on an
// explicit Start under the engine mutex. Snapshot uses the cheap hint below.
#include "ReinforcementPins.inl"
using admission_pins::Model;
#include "ReinforcementExpansionPins.inl"
constexpr uintptr_t Descriptor=0x7528E8,Vtable=0x5D2D68;
const Model* ModelFor(unsigned id){for(const auto& m:admission_pins::Models)if(m.id==id)return &m;
    for(const auto& m:expansion_pins::Models)if(m.id==id)return &m;return nullptr;}
unsigned WrapperOffset(unsigned id){return id==302?8:id==1?4:0;}
bool PinSet(const admission_pins::Pin* pins,SIZE_T n){
    for(SIZE_T i=0;i<n;++i)if(!Range(g_base+pins[i].rva,pins[i].size)||
        memcmp(reinterpret_cast<void*>(g_base+pins[i].rva),pins[i].bytes,pins[i].size))return false;
    return true;
}
bool CodeReady(bool retirementOnly=false){return PinSet(admission_pins::Retire,_countof(admission_pins::Retire))&&
    (retirementOnly||PinSet(admission_pins::Spawn,_countof(admission_pins::Spawn)));}
#include "ReinforcementExpansionSupport.inl"
bool TablesReady(){
    if(!Range(g_base+Descriptor,8)||At<uintptr_t>(Descriptor)!=g_base+Vtable||!Range(g_base+Vtable,80))return false;
    const unsigned offsets[]={8,56,64,72};const uintptr_t expected[]={0x419AE0,0x419B40,0x419B90,0x419BA0};
    for(unsigned i=0;i<4;++i)if(At<uintptr_t>(Vtable+offsets[i])!=g_base+expected[i])return false;
    return true;
}
HANDLE MutexLock(){
    if(!Range(g_base+0x8BAFC0,8))return nullptr;
    HANDLE h=At<HANDLE>(0x8BAFC0);if(!h||h==INVALID_HANDLE_VALUE)return nullptr;
    const DWORD result=WaitForSingleObject(h,0);
    if(result==WAIT_OBJECT_0)return h;
    if(result==WAIT_ABANDONED)ReleaseMutex(h); // Ownership exists, integrity does not.
    return nullptr;
}
void MutexUnlock(HANDLE h){if(h)ReleaseMutex(h);}
bool BoundedText(uintptr_t p,SIZE_T n){if(!Range(p,n))return false;
    for(SIZE_T i=0;i<n;++i)if(!Field<BYTE>(p,i))return i!=0;return false;}
bool StatusReserve(){
    if(!WRange(g_base+0x2A23950,4)||!Range(g_base+0x2A23810,80*4))return false;
    const int count=At<int>(0x2A23950);if(count<4||count>80)return false;
    bool used[80]{};
    for(int i=0;i<count;++i){const int index=At<int>(0x2A23810+4*i);
        if(index<0||index>=80||used[index])return false;used[index]=true;}
    return WRange(g_base+0x2A17290+632*At<unsigned>(0x2A23810+4*(count-1)),632);
}
bool ObjectIdentity(uintptr_t object,const Model& m){
    if(!Range(object,96)||memcmp(reinterpret_cast<void*>(object),m.object,96)||
        !Range(g_base+0x2A25030,24))return false;
    // Factory lookup searches the three tables in order. Duplicate IDs or a
    // differently selected object row must not redirect this fixed model.
    uintptr_t selected=0;
    for(unsigned t=0;t<3;++t){const uintptr_t table=At<uintptr_t>(0x2A25030+8*t);
        if(!table)continue;if(!Range(table,8))return false;
        const int n=Field<int>(table,4);if(n<0||n>65536||!Range(table,8+SIZE_T(n)*96))return false;
        unsigned previous=0;
        for(int i=0;i<n;++i){const uintptr_t row=table+8+SIZE_T(i)*96;const unsigned id=Field<unsigned>(row);
            if(i&&id<=previous)return false;previous=id;
            if(id==m.id){if(selected&&selected!=row)return false;selected=row;}}
    }return selected==object;
}
bool Parameter(unsigned id,uintptr_t& param){
    param=0;if(!Range(g_base+0x2AE57C0,8))return false;const uintptr_t table=At<uintptr_t>(0x2AE57C0);
    if(!Range(table,8))return false;const int n=Field<int>(table,4);
    if(n<1||n>4096||!Range(table,8+SIZE_T(n)*92))return false;
    unsigned previous=0;
    for(int i=0;i<n;++i){const uintptr_t row=table+8+SIZE_T(i)*92;const unsigned key=Field<uint16_t>(row);
        if(i&&key<=previous)return false;previous=key;if(key==id)param=row;}
    if(!param)return false;
    const unsigned level=Field<uint16_t>(param,2);
    if(level>999||!Range(g_base+0x2AE5978,16)||!Range(g_base+0x2AE5760,8))return false;
    const uintptr_t levels=At<uintptr_t>(level?0x2AE5978:0x2AE5980);
    const SIZE_T offset=level?12*SIZE_T(level-1):0;
    return levels&&offset<=UINTPTR_MAX-levels&&Range(levels+offset,12)&&Range(At<uintptr_t>(0x2AE5760),304);
}
struct HeapView{uintptr_t begin=0,end=0;SIZE_T used=0,largest=0;};
bool HeapLayout(uintptr_t heap,HeapView& view){
    view={};if(!WRange(heap,128)||Field<uintptr_t>(heap)!=g_base+0x5B2BB0||
        !Range(g_base+0x5B2BB0,24)||At<uintptr_t>(0x5B2BB8)!=g_base+0x19C2B0||
        At<uintptr_t>(0x5B2BC0)!=g_base+0x19C470)return false;
    const uintptr_t first=Field<uintptr_t>(heap,64),end=Field<uintptr_t>(heap,72);
    if(first!=heap+128||end<=first||end-first>0x20000000||!WRange(first,end-first)||
        Field<uintptr_t>(heap,104)||Field<unsigned>(heap,112)!=32||Field<uintptr_t>(heap,120)!=heap)return false;
    const uintptr_t cached=Field<uintptr_t>(heap,88);bool sawCache=!cached;
    uintptr_t prev=heap+96,node=Field<uintptr_t>(prev);SIZE_T lastEnd=first,total=0,largest=0;unsigned count=0;
    if(cached==prev)sawCache=true;
    while(node!=end){
        if(++count>65536||node<lastEnd||(node&15)||node>end-48||!WRange(node,32)||
            Field<uintptr_t>(node,8)!=prev||Field<uintptr_t>(node,24)!=heap)return false;
        const SIZE_T extent=Field<unsigned>(node,16);
        if(extent<48||(extent&15)||extent>end-node)return false;
        if(Field<uint64_t>(node,extent-16)!=0xDEADBEEFDEADBEEFULL||
            Field<uint64_t>(node,extent-8)!=0x0123456787654321ULL)return false;
        if(node-lastEnd>largest)largest=node-lastEnd;
        total+=extent;lastEnd=node+extent;if(cached==node)sawCache=true;
        prev=node;node=Field<uintptr_t>(node);
    }
    if(end-lastEnd>largest)largest=end-lastEnd;
    if(!sawCache||Field<uintptr_t>(heap,80)!=total)return false;
    view={first,end,total,largest};return true;
}
bool HeapBlock(uintptr_t payload,SIZE_T required,uintptr_t heap){
    if(payload<32||!WRange(payload-32,32))return false;const uintptr_t h=payload-32;
    const SIZE_T extent=Field<unsigned>(h,16);
    return Field<uintptr_t>(h,24)==heap&&extent>=48&&extent-48>=required&&
        !(extent&15)&&Range(heap,128)&&h>=Field<uintptr_t>(heap,64)&&h<Field<uintptr_t>(heap,72)&&
        extent<=Field<uintptr_t>(heap,72)-h&&WRange(payload,required);
}
bool HeapCapacity(const Model& m){
    if(!Range(g_base+0x2A250A0,8)||!Range(g_base+0x9BA888,8)||!Range(g_base+0x9BA920,8)||
        !Range(g_base+0xAC0FD8,8))return false;
    const uintptr_t manager=At<uintptr_t>(0x9BA888),wrapper=At<uintptr_t>(0xAC0FD8);
    if(manager!=At<uintptr_t>(0x2A250A0)||!Range(manager,72)||Field<uintptr_t>(manager)!=g_base+0x5B13E8||
        !Range(g_base+0x5B13E8,16)||At<uintptr_t>(0x5B13F0)!=g_base+0x14F740||!Range(wrapper,16))return false;
    const uintptr_t vmHeap=Field<uintptr_t>(manager,8),fieldHeap=At<uintptr_t>(0x9BA920);
    if(vmHeap!=g_base+0x8CC5B0||!Range(vmHeap,128)||Field<uintptr_t>(vmHeap,72)!=g_base+0x8EC5B0)return false;
    HANDLE sem=Field<HANDLE>(wrapper,8);if(!sem||sem==INVALID_HANDLE_VALUE||WaitForSingleObject(sem,0)!=WAIT_OBJECT_0)return false;
    bool okay=false;
    __try{
        HeapView vm{},field{};if(!HeapLayout(vmHeap,vm)||!HeapLayout(fieldHeap,field)||!HeapBlock(manager,72,vmHeap))__leave;
        const SIZE_T work=SIZE_T(*reinterpret_cast<const unsigned*>(m.script+16))*2;
        const SIZE_T stack=SIZE_T(*reinterpret_cast<const unsigned*>(m.script+20))*2+256;
        const SIZE_T temp=SIZE_T(*reinterpret_cast<const unsigned*>(m.script+24))*2+256;
        // Persistent VM+work, its stacks and the temporary Event0 stacks. A
        // whole extra copy is headroom, not a claim of allocator reservation.
        const SIZE_T need=160+((work+31)&~SIZE_T(15))+48+2*((stack+15)&~SIZE_T(15))+2*((temp+15)&~SIZE_T(15))+192;
        okay=vm.largest>=2*need+4096&&field.largest>=0x20000&&field.end-field.begin-field.used>=0x40000;
    }__finally{ReleaseSemaphore(sem,1,nullptr);}
    return okay;
}
struct ResourcePaths{char names[4][128]{};unsigned count=3;};
using NativePathFn=char*(__fastcall*)(uintptr_t,char*);
#ifdef KH2_REINFORCEMENT_ADMISSION_TESTS
NativePathFn testNativePath=nullptr;
unsigned testPathCalls=0;
#endif
bool FileLookupReady(){
    if(!Range(g_base+0x79CFC0,8)||!Range(g_base+0x79CFD8,4))return false;
    const uintptr_t manager=At<uintptr_t>(0x79CFC0);const int count=At<int>(0x79CFD8);
    if(!Range(manager,32)||count<1||count>16||!Range(g_base+0x79CFE0,SIZE_T(count)*8))return false;
    for(int i=0;i<count;++i){const uintptr_t package=At<uintptr_t>(0x79CFE0+8*i);
        if(!package)continue;if(!Range(package,304))return false;
        const uintptr_t vt=Field<uintptr_t>(package);if(vt<g_base||vt-g_base>=kImageSize||!Range(vt,8))return false;
        const uintptr_t fn=Field<uintptr_t>(vt);if(fn<g_base||fn-g_base>=kImageSize||!Range(fn,16))return false;}
    HANDLE sem=Field<HANDLE>(manager,24);
    if(!sem||sem==INVALID_HANDLE_VALUE||WaitForSingleObject(sem,0)!=WAIT_OBJECT_0)return false;
    return ReleaseSemaphore(sem,1,nullptr)!=FALSE;
}
bool Paths(const Model& m,ResourcePaths& p){
    p={};p.count=3;strcpy_s(p.names[0],"obj/");strcat_s(p.names[0],m.name);strcat_s(p.names[0],".mdlx");
    strcpy_s(p.names[2],"obj/");strcat_s(p.names[2],m.name);strcat_s(p.names[2],".mset");
    if(!Range(g_base+0x716750,4))return false;const unsigned lang=At<unsigned>(0x716750);
    const char* suffix="fm";
    if(lang!=0&&lang!=7){
        if(lang>7||!Range(g_base+0x8EC5D0,8))return false;const uintptr_t s=At<uintptr_t>(0x8EC5D0);
        if(!BoundedText(s,8))return false;
        for(unsigned i=0;Field<BYTE>(s,i);++i)if(Field<BYTE>(s,i)<'a'||Field<BYTE>(s,i)>'z')return false;
        suffix=reinterpret_cast<const char*>(s);
    }
    strcpy_s(p.names[1],"obj/");strcat_s(p.names[1],m.name);strcat_s(p.names[1],".a.");strcat_s(p.names[1],suffix);
    if(lang!=0&&lang!=7){
        // Use the same native existence decision as the factory, once on an
        // explicit Start. The normal engine lookup may acquire its own lock
        // and perform file I/O; it is never called from Snapshot/idle Tick.
        if(!FileLookupReady())return false;
        NativePathFn fn=reinterpret_cast<NativePathFn>(g_base+0x3E0AB0);
#ifdef KH2_REINFORCEMENT_ADMISSION_TESTS
        fn=testNativePath;++testPathCalls;
#endif
        if(!fn)return false;
        char selected[128]{};if(fn(reinterpret_cast<uintptr_t>(m.object),selected)!=selected||!memchr(selected,0,sizeof(selected)))return false;
        char fallback[128]{};strcpy_s(fallback,"obj/");strcat_s(fallback,m.name);strcat_s(fallback,".a.us");
        if(strcmp(selected,p.names[1])&&strcmp(selected,fallback))return false;
        strcpy_s(p.names[1],selected);
    }return true;
}
bool Resources(const Proposal& p,const Model& m){
    ResourcePaths paths{};if(!Paths(m,paths)||!Range(g_base+0x29F33C8,8))return false;
    uintptr_t found[4]{},node=At<uintptr_t>(0x29F33C8),anchor=node;unsigned visited=0,power=1,length=0;
    while(node){
        if(++visited>8192||!Range(node,116)||!BoundedText(node+4,68))return false;
        for(unsigned i=0;i<paths.count;++i)if(!found[i]&&!strcmp(reinterpret_cast<const char*>(node+4),paths.names[i]))found[i]=node;
        const unsigned packed=Field<uint32_t>(node,112);node=DecodePacked(packed);
        if((packed&&!node)||(node&&node==anchor))return false;
        if(++length==power){anchor=node;power*=2;length=0;}
    }
    for(unsigned i=0;i<paths.count;++i){const uintptr_t row=found[i],expected=Field<uintptr_t>(p.source.actor,2336+8*(i==3?1:i));
        if(!row||!expected||Field<BYTE>(row,1)!=3||Field<int>(row,72)<0||Field<int>(row,72)>=10000||
            Field<uint16_t>(row,2)<1||Field<uint16_t>(row,2)>65531||!WRange(row+2,2)||
            Field<uintptr_t>(row,88)!=expected||!Range(expected,16))return false;
    }return true;
}
bool Script(uintptr_t actor,const Model& m,uintptr_t& script,bool compare){
    script=0;const uintptr_t bar=Field<uintptr_t>(actor,2336);
    if(!Range(bar,16)||Field<unsigned>(bar)!=0x01524142)return false;
    const int count=Field<int>(bar,4);if(count<1||count>256||!Range(bar,16+SIZE_T(count)*16))return false;
    for(int i=0;i<count;++i){const uintptr_t e=bar+16+SIZE_T(i)*16;
        if(Field<uint16_t>(e)!=3)continue;
        if(Field<unsigned>(e,12)!=m.scriptSize)return false;
        script=DecodePacked(Field<uint32_t>(e,8));
        return Range(script,m.scriptSize)&&(!compare||!memcmp(reinterpret_cast<void*>(script),m.script,m.scriptSize));
    }return false;
}
bool Candidate(const TrainerContext& c,Proposal& p,bool thorough){
    p={};if(c.base!=g_base||!c.sceneReady||!script_expansion::HostFresh()||!combat::PlayerReady(c)||
        (thorough&&!script_expansion::Controlled(c))||!TablesReady()||
        Field<uintptr_t>(c.player,3528)!=g_base+combat::LockRva||At<int>(combat::LockRva)!=2||
        At<uintptr_t>(combat::LockRva+56)!=c.player||At<unsigned>(combat::LockRva+12))return false;
    const uintptr_t actor=DecodePacked(At<unsigned>(combat::LockRva+4));
    if(!actor||actor==c.player||!Range(actor,3408)||DecodePacked(Field<unsigned>(actor))!=g_base+Descriptor||
        DecodePacked(Field<unsigned>(actor,4))!=actor||(Field<unsigned>(actor,288)&0x10080103u)||
        (Field<unsigned>(actor,2488)&0x5184u)!=0x80u||(Field<unsigned>(actor,1736)&0x12)!=0x12)return false;
    const uintptr_t object=DecodePacked(Field<unsigned>(actor,8)),status=Field<uintptr_t>(actor,1472);
    if(!Range(object,96)||!Range(status,632)||DecodePacked(Field<unsigned>(status,616))!=actor||
        Field<int>(status)<=0||Field<int>(status)>Field<int>(status,4)||Field<int>(status,4)>1000000||
        Field<unsigned>(status,592)||Field<unsigned>(status,620))return false;
    const Model* m=ModelFor(Field<unsigned>(object));if(!m||memcmp(reinterpret_cast<void*>(object),m->object,96))return false;
    p.source={actor,status,2,false};p.object=object;p.objectId=m->id;
    p.mset=Field<uintptr_t>(actor,2352);
    if(ExpansionResource(m->id)&&(Field<unsigned>(actor,1696)||Field<unsigned>(c.player,1696)))return false;
    p.position=Field<Vector>(actor,1648);p.yaw=Field<float>(actor,1676);
    for(float v:{p.position.x,p.position.y,p.position.z,p.yaw})if(!isfinite(v)||fabsf(v)>1000000)return false;
    p.position.w=1;
    if(!thorough)return true; // Deliberately no cache, heap, list or script scan.
    if(!CodeReady()||!player_role::AllocatedStatus(status)||!combat::Listed(actor)||
        !ObjectIdentity(object,*m)||!Parameter(m->param,p.param)||DecodePacked(Field<unsigned>(status,624))!=p.param||
        !StatusReserve()||!Script(actor,*m,p.script,true)||!Resources(p,*m)||!HeapCapacity(*m)||!ExpandedResources(p))return false;
    const float budget=At<float>(0x2A0F7DC),used=At<float>(0x2A0F830);
    return isfinite(budget)&&isfinite(used)&&used>=0&&budget>=used&&budget-used>=Field<BYTE>(object,84);
}
bool VmShape(uintptr_t actor,const Model& m,uintptr_t script){
    const uintptr_t vm=Field<uintptr_t>(actor,1456);if(!WRange(vm,112)||Field<uintptr_t>(vm)!=script||Field<uintptr_t>(vm,96)!=actor)return false;
    const uintptr_t work=Field<uintptr_t>(vm,88);const SIZE_T n=2*SIZE_T(*reinterpret_cast<const unsigned*>(m.script+16));
    if(!WRange(work,n+16)||Field<int>(work)<1||Field<int>(work)>128||Field<uintptr_t>(vm,32)!=work+16||
        !WRange(Field<uintptr_t>(vm,40),2*SIZE_T(*reinterpret_cast<const unsigned*>(m.script+20))+256)||
        !WRange(Field<uintptr_t>(vm,48),2*SIZE_T(*reinterpret_cast<const unsigned*>(m.script+24))+256))return false;
    const unsigned wrapper=WrapperOffset(m.id);
    return Field<uintptr_t>(actor,1176)==work+16+wrapper&&DecodePacked(Field<unsigned>(work+16+wrapper,4))==actor&&
        Field<uintptr_t>(actor,1184)==work+16+m.motionOffset;
}
bool AliveBinding(uintptr_t actor,const Proposal& p){
    const Model* m=ModelFor(p.objectId);if(!m||!Range(actor,3408)||!(Field<unsigned>(actor,2488)&0x80u)||
        (Field<unsigned>(actor,288)&0x10080000u)||DecodePacked(Field<unsigned>(actor,8))!=p.object)return false;
    const uintptr_t status=Field<uintptr_t>(actor,1472);
    if(!player_role::AllocatedStatus(status)||DecodePacked(Field<unsigned>(status,616))!=actor||
        DecodePacked(Field<unsigned>(status,624))!=p.param||Field<int>(status)<=0||Field<int>(status,4)<Field<int>(status))return false;
    const uintptr_t vm=Field<uintptr_t>(actor,1456);
    if(!Range(vm,112)||Field<uintptr_t>(vm)!=p.script||Field<uintptr_t>(vm,96)!=actor)return false;
    const uintptr_t work=Field<uintptr_t>(vm,88);
    const unsigned wrapper=WrapperOffset(m->id);
    return Range(work,24+wrapper)&&Field<uintptr_t>(vm,32)==work+16&&Field<uintptr_t>(actor,1176)==work+16+wrapper&&
        DecodePacked(Field<unsigned>(work,20+wrapper))==actor&&Field<uintptr_t>(actor,1184)==work+16+m->motionOffset;
}
bool Initialized(uintptr_t actor,const Proposal& p){
    if(!AliveBinding(actor,p))return false;const Model* m=ModelFor(p.objectId);
    uintptr_t script=0;if(!Script(actor,*m,script,false)||script!=p.script||!VmShape(actor,*m,script))return false;
    const uintptr_t vm=Field<uintptr_t>(actor,1456),table=Field<uintptr_t>(actor,1184);
    if(Field<unsigned>(vm,56)&2u||!Range(table,4096))return false;
    unsigned names=0;
    for(unsigned i=0;i<128;++i){const unsigned packed=Field<unsigned>(table,32*i);if(!packed)continue;
        const uintptr_t name=DecodePacked(packed);
        if(name<script||name-script>=m->scriptSize||!BoundedText(name,(m->scriptSize-(name-script)<64)?m->scriptSize-(name-script):64))return false;
        ++names;
    }return names==m->actions;
}
bool RetirementReady(uintptr_t actor,uintptr_t object,uintptr_t param){
    if(!WRange(actor,3408)||!Range(object,96))return false;const Model* m=ModelFor(Field<unsigned>(object));
    if(!m||memcmp(reinterpret_cast<void*>(object),m->object,96)||DecodePacked(Field<unsigned>(actor,8))!=object||
        DecodePacked(Field<unsigned>(actor))!=g_base+Descriptor||Field<unsigned>(actor,3380)||
        (Field<unsigned>(actor,2488)&4)||Field<unsigned>(actor,1464)>1000000)return false;
    const uintptr_t status=Field<uintptr_t>(actor,1472),vm=Field<uintptr_t>(actor,1456);
    if(status&&(!player_role::AllocatedStatus(status)||DecodePacked(Field<unsigned>(status,616))!=actor||
        DecodePacked(Field<unsigned>(status,624))!=param))return false;
    if(vm&&(!WRange(vm,112)||Field<uintptr_t>(vm,96)!=actor||(!(Field<unsigned>(vm,56)&2)&&!Field<unsigned>(actor,1464))))return false;
    // Only native-owned contacts may be marked by the embedded eight-slot manager.
    bool any=false;for(unsigned i=0;i<8;++i)any|=Field<uintptr_t>(actor,3104+16*i)!=0;
    if(any){combat_expansion::Contacts contacts{};if(!combat_expansion::ReadContacts(contacts))return false;
        combat::Target target{actor,status,0,false};
        for(unsigned i=0;i<8;++i){const uintptr_t attack=Field<uintptr_t>(actor,3104+16*i);
            if(attack&&!combat_expansion::OwnedAttack(attack,target,contacts))return false;}}
    const uintptr_t ctl=actor+344,reference=Field<uintptr_t>(ctl,432);
    if(reference&&(!WRange(reference,4)||Field<int>(reference)<1||Field<int>(reference)==INT_MAX))return false;
    // Wait for audio handles/foreign cleanup callbacks to finish naturally;
    // there is no arbitrary callback or raw sound-handle invocation here.
    for(unsigned i=0;i<8;++i)if(Field<unsigned>(ctl,364+8*i))return false;
    if(Field<uintptr_t>(ctl,520))return false;
    uintptr_t node=Field<uintptr_t>(ctl,504),anchor=node;unsigned count=0,power=1,length=0;
    while(node){if(++count>2048||!WRange(node,72))return false;
        const unsigned packed=Field<unsigned>(node,68);node=DecodePacked(packed);
        if((packed&&!node)||(node&&node==anchor))return false;if(++length==power){anchor=node;power*=2;length=0;}}
    return true;
}
