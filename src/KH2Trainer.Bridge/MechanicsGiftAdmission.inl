// Included inside mechanics_gift. Deep scans occur only for explicit commands.
#include "MechanicsGiftPins.inl"
struct Proposal {mission_features::View mission{};script_expansion::Scene scene{};
    uintptr_t object=0,cache=0,model=0,script=0;Vector position{};int stock=0,counter=0;};
bool Codes(){for(const auto& p:gift_pins::Code)if(!Range(g_base+p.rva,p.size)||
    memcmp(reinterpret_cast<void*>(g_base+p.rva),p.bytes,p.size))return false;
    return mission_event_features::CodeReady();}
bool Tables(){
    if(!Range(g_base+gift_pins::Descriptor,8)||At<uintptr_t>(gift_pins::Descriptor)!=g_base+gift_pins::Vtable||
        !Range(g_base+gift_pins::Vtable,sizeof(gift_pins::DescriptorTargets)))return false;
    for(unsigned i=0;i<_countof(gift_pins::DescriptorTargets);++i)
        if(At<uintptr_t>(gift_pins::Vtable+8*i)!=g_base+gift_pins::DescriptorTargets[i])return false;
    return At<uintptr_t>(0x750D30)==g_base+0x750950&&At<uintptr_t>(0x750950)==g_base+0x5CCEB8&&
        At<uintptr_t>(0x5CCEC8)==g_base+0x409AC0&&At<uintptr_t>(0x750D30+12*8)==g_base+gift_pins::ScatterDescriptor&&
        At<uintptr_t>(gift_pins::ScatterDescriptor)==g_base+gift_pins::ScatterVtable&&
        At<uintptr_t>(gift_pins::ScatterVtable+8)==g_base+0x3F8950;
}
bool Carrier(const TrainerContext& c,int& count){
    count=0;if(!script_expansion::OnThread()||!script_expansion::HostFresh()||c.base!=g_base||
        At<BYTE>(0x717008)!=14||!combat::PlayerReady(c,true)||!Range(c.player,3592)||
        DecodePacked(Field<uint32_t>(c.player))!=g_base+0x750300||
        (Field<unsigned>(c.player,1736)&0x3000080u)!=0x1000080u)return false;
    count=Field<int>(c.player,3360);return count>=0&&count<=4096;
}
bool Mission(const TrainerContext& c,Proposal& p,bool writable){
    if(!mission_features::ReadView(c,p.mission)||p.mission.phase!=1||!(p.mission.flags&1)||
        (p.mission.flags&0x14)||!mission_features::Object(p.mission,352,0x5C4248,0))return false;
    const uintptr_t counter=p.mission.mission+352;
    p.counter=Field<int>(counter,56);const int top=Field<int>(counter,36);
    if(p.counter<0||p.counter>top||top<1||top>10000||Field<int>(p.mission.mission,1696))return false;
    const uintptr_t bar=p.mission.bar;
    if(!Range(bar,16)||Field<unsigned>(bar)!=0x01524142)return false;
    const unsigned n=Field<unsigned>(bar,4);if(n<1||n>64||!Range(bar,16+16*SIZE_T(n)))return false;
    unsigned scripts=0;p.script=0;
    for(unsigned i=0;i<n;++i){const uintptr_t e=bar+16+16*i;if(Field<uint16_t>(e)!=3)continue;
        if(++scripts>1||Field<unsigned>(e,12)!=sizeof(gift_pins::MissionScript))return false;
        p.script=DecodePacked(Field<uint32_t>(e,8));
        if(!Range(p.script,sizeof(gift_pins::MissionScript))||memcmp(reinterpret_cast<void*>(p.script),
            gift_pins::MissionScript,sizeof(gift_pins::MissionScript)))return false;}
    if(scripts!=1)return false;
    if(writable){mission_event_features::Widget w{};
        if(!WRange(c.player+3360,4)||!WRange(counter,80)||!mission_event_features::ReadWidget(p.mission,230,0,w))return false;}
    return true;
}
bool Hint(const TrainerContext& c,Proposal& p){
    // Upper-bound UI hint only. Controlled() performs a full player identity
    // list traversal; reserve it for the explicit command, never Snapshot.
    p={};if(!Carrier(c,p.stock)||!combat::PlayerReady(c)||At<BYTE>(0x9006B0)||At<uintptr_t>(0xAC0F48)||
        At<uintptr_t>(0x2A11478)||At<BYTE>(0x2A16328)||!Mission(c,p,false))return false;
    p.scene=script_expansion::Capture(c);return p.stock>0&&p.counter>0;
}
bool ObjectRow(Proposal& p){
    if(!Range(g_base+0x2A25030,24))return false;p.object=0;
    for(unsigned t=0;t<3;++t){const uintptr_t table=At<uintptr_t>(0x2A25030+8*t);if(!table)continue;
        if(!Range(table,8))return false;const int n=Field<int>(table,4);
        if(n<1||n>65536||!Range(table,8+SIZE_T(n)*96))return false;
        unsigned prev=0;for(int i=0;i<n;++i){const uintptr_t e=table+8+SIZE_T(i)*96;const unsigned id=Field<unsigned>(e);
            if(i&&id<=prev)return false;prev=id;if(id!=2179)continue;
            if(p.object||memcmp(reinterpret_cast<void*>(e),gift_pins::Object,96))return false;p.object=e;}}
    return p.object!=0;
}
bool Model(uintptr_t bar){
    if(!Range(bar,gift_pins::ModelSize)||Field<unsigned>(bar)!=0x01524142||Field<unsigned>(bar,4)!=3)return false;
    for(unsigned i=0;i<3;++i){const auto& m=gift_pins::ModelEntries[i];const uintptr_t e=bar+16+16*i;
        if(Field<uint16_t>(e)!=m.type||Field<uint16_t>(e,2)!=m.link||Field<unsigned>(e,4)!=m.tag||
            Field<unsigned>(e,12)!=m.size||DecodePacked(Field<uint32_t>(e,8))!=bar+m.offset||
            !Range(bar+m.offset,m.size))return false;}
    return true; // Exactly the original 4/7/23 entries, no added script entry.
}
bool Resources(Proposal& p){
    p.cache=p.model=0;bool mission=false;uintptr_t node=At<uintptr_t>(0x29F33C8);unsigned count=0;
    while(node){if(++count>8192||!Range(node,116)||!reinforcement::BoundedText(node+4,68))return false;
        if(Field<uintptr_t>(node,88)==p.mission.bar){if(mission||Field<uint16_t>(node,2)==0||!WRange(node+2,2))return false;mission=true;}
        if(!strcmp(reinterpret_cast<const char*>(node+4),"obj/PRIZE_BOX_NM.mdlx")){
            if(p.cache||Field<BYTE>(node,1)!=3||Field<int>(node,72)<0||Field<int>(node,72)>=10000||
                Field<uint16_t>(node,2)<1||Field<uint16_t>(node,2)>65531||!WRange(node+2,2))return false;
            p.cache=node;p.model=Field<uintptr_t>(node,88);}
        const uint32_t next=Field<uint32_t>(node,112);node=DecodePacked(next);if(next&&!node)return false;}
    return mission&&p.cache&&Model(p.model);
}
bool HeapCapacity(){
    const uintptr_t field=At<uintptr_t>(0x9BA920),allocator=At<uintptr_t>(0x2A250A0),wrapper=At<uintptr_t>(0xAC0FD8);
    if(!Range(wrapper,16)||!Range(allocator,16))return false;uintptr_t vm=allocator;
    if(allocator!=field){
        if(allocator!=At<uintptr_t>(0x9BA888)||!Range(allocator,72)||Field<uintptr_t>(allocator)!=g_base+0x5B13E8||
            At<uintptr_t>(0x5B13F0)!=g_base+0x14F740)return false;
        vm=Field<uintptr_t>(allocator,8);if(vm!=g_base+0x8CC5B0)return false;}
    HANDLE semaphore=Field<HANDLE>(wrapper,8);
    if(!semaphore||semaphore==INVALID_HANDLE_VALUE||WaitForSingleObject(semaphore,0)!=WAIT_OBJECT_0)return false;
    bool good=false;__try{reinforcement::HeapView f{},v{};
        if(!reinforcement::HeapLayout(field,f)||!reinforcement::HeapLayout(vm,v))__leave;
        if(allocator!=field&&!reinforcement::HeapBlock(allocator,72,vm))__leave;
        // Headroom, not an allocator reservation. Release the nonrecursive heap
        // semaphore before native calls; the factory can fail and is checked.
        good=f.largest>=0x20000&&f.end-f.begin-f.used>=0x40000&&v.largest>=0x8000;
    }__finally{ReleaseSemaphore(semaphore,1,nullptr);}return good;
}
bool Events(const TrainerContext& c,const Proposal& p,const reinforcement::List& actors){
    if(!actors.complete||!actors.Contains(c.player)||At<uintptr_t>(0x2A250B0)||At<uintptr_t>(0x2A25048)||
        !mission_event_features::PendingEventsReady()||!mission_event_features::HandlerRowsReady()||
        !mission_event_features::HandlerCapacityReady())return false;
    // Add the packed-link validity check absent from the older generic helper.
    uintptr_t node=At<uintptr_t>(0x2A112B8);unsigned count=0;
    while(node){if(++count>20||!Range(node,32))return false;const uint32_t next=Field<uint32_t>(node,28);node=DecodePacked(next);if(next&&!node)return false;}
    unsigned receivers=0;
    for(unsigned i=0;i<8;++i){const uintptr_t vm=At<uintptr_t>(0x2AE5D88+16*i);
        if(!mission_event_features::ScriptReady(vm))return false;
        if(vm&&Field<uintptr_t>(vm)==p.script)++receivers;}
    if(receivers!=1)return false;
    for(unsigned i=0;i<actors.count;++i){const uintptr_t a=actors.actors[i];if(Field<unsigned>(a,288)&0x10080000u)continue;
        const uintptr_t d=DecodePacked(Field<uint32_t>(a));if(!Range(d,8))return false;
        const uintptr_t vt=Field<uintptr_t>(d);if(!Range(vt,104)||!mission_event_features::EventCallback(Field<uintptr_t>(vt,96))||
            !mission_event_features::ScriptReady(Field<uintptr_t>(a,1456)))return false;}
    uintptr_t last=0;node=At<uintptr_t>(0x2A25090);count=0;
    while(node){if(++count>2048||!mission_event_features::ScriptReady(node)||!Range(node,72))return false;last=node;
        const uint32_t next=Field<uint32_t>(node,68);node=DecodePacked(next);if(next&&!node)return false;}
    return last==At<uintptr_t>(0x2A25098);
}
bool Admission(const TrainerContext& c,Proposal& p,const reinforcement::List& list){
    if(!Hint(c,p)||!script_expansion::Controlled(c)||!Mission(c,p,true)||!Codes()||!Tables()||!ObjectRow(p)||!Resources(p)||!HeapCapacity()||!Events(c,p,list))return false;
    p.position=Field<Vector>(c.player,1648);p.position.w=1;
    for(float v:{p.position.x,p.position.y,p.position.z})if(!isfinite(v)||fabsf(v)>1000000)return false;
    // Same root position system as ordinary Actor world transforms. A small
    // upward offset lets the native state12 scatter start above the floor.
    p.position.y-=40;
    const float budget=At<float>(0x2A0F7DC),used=At<float>(0x2A0F830);
    return isfinite(budget)&&isfinite(used)&&used>=0&&budget>=used&&budget-used>=Field<BYTE>(p.object,84);
}
