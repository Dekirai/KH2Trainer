// Extra models use only native factory-default appearances. Selected retail
// motion payloads include the known constructor joint-link fixup. The resource
// and code comparisons run at explicit admission, never in an idle snapshot.
const expansion_pins::Resource* ExpansionResource(unsigned id){
    for(const auto& r:expansion_pins::Resources)if(r.model==id)return &r;return nullptr;
}
bool ExpandedDefaults(uintptr_t actor){return Range(actor,2560)&&
    !Field<uintptr_t>(actor,2536)&&!Field<uintptr_t>(actor,2544)&&
    !Field<unsigned>(actor,2552)&&!Field<unsigned>(actor,2556);}
bool ExpansionHeader(uintptr_t bar,unsigned count,SIZE_T size){
    return size>=16&&Range(bar,size)&&Field<unsigned>(bar)==0x01524142&&
        Field<unsigned>(bar,4)==count&&count<4096&&16+SIZE_T(count)*16<=size&&
        DecodePacked(Field<unsigned>(bar,8))==bar&&Field<unsigned>(bar,12)==0;
}
bool ExpansionEntry(uintptr_t row,uintptr_t parent,const unsigned expected[4]){
    if(!Range(row,16)||Field<unsigned>(row)!=expected[0]||Field<unsigned>(row,4)!=expected[1]||
        Field<unsigned>(row,12)!=expected[3])return false;
    const unsigned packed=Field<unsigned>(row,8);const uintptr_t actual=DecodePacked(packed);
    return expected[3]?(packed&&actual==parent+expected[2]):(!packed&&!actual);
}
bool ExpansionMotion(uintptr_t bar,const expansion_pins::Motion& m,bool payload){
    const auto* r=ExpansionResource(m.model);if(!r||!ExpansionHeader(bar,r->count,r->size)||m.ordinal>=r->count||
        m.entry[2]>r->size||m.entry[3]>r->size-m.entry[2]||
        !ExpansionEntry(bar+16+16*SIZE_T(m.ordinal),bar,m.entry))return false;
    const uintptr_t inner=bar+m.entry[2];
    if(!ExpansionHeader(inner,2,m.entry[3])||!ExpansionEntry(inner+16,inner,m.motionEntry)||
        !ExpansionEntry(inner+32,inner,m.triggerEntry)||m.motionEntry[2]>m.entry[3]||
        m.motionEntry[3]>m.entry[3]-m.motionEntry[2]||m.motionEntry[3]!=144+m.payloadSize||
        m.triggerEntry[2]>m.entry[3]||m.triggerEntry[3]>m.entry[3]-m.triggerEntry[2])return false;
    const uintptr_t motion=inner+m.motionEntry[2];
    if(Field<uintptr_t>(motion)!=g_base+(m.kind?0x5B4A38:0x5B4958)||
        Field<uintptr_t>(motion,8)!=motion+144)return false;
    return !payload||(!memcmp(reinterpret_cast<void*>(motion+144),m.payload,m.payloadSize)&&
        (!m.triggerEntry[3]||!memcmp(reinterpret_cast<void*>(inner+m.triggerEntry[2]),m.trigger,m.triggerEntry[3])));
}
bool ExpandedResources(const Proposal& p){
    if(!ExpansionResource(p.objectId))return true;
    if(!PinSet(expansion_pins::Code,_countof(expansion_pins::Code))||!p.mset||
        At<uintptr_t>(Vtable+32)!=g_base+0x419B10||
        Field<uintptr_t>(p.source.actor,344)!=p.mset||Field<uintptr_t>(p.source.actor,352))return false;
    for(const auto& m:expansion_pins::Motions)if(m.model==p.objectId&&!ExpansionMotion(p.mset,m,true))return false;
    return true;
}
bool ExpandedAppearance(uintptr_t actor,const Proposal& p){
    const auto* r=ExpansionResource(p.objectId);if(!r||!Range(actor,3408)||!ExpandedDefaults(actor)||
        Field<uintptr_t>(actor,2352)!=p.mset||Field<uintptr_t>(actor,344)!=p.mset||
        Field<uintptr_t>(actor,352)||Field<uintptr_t>(actor,360)!=actor)return false;
    // The real Enemy slot32 ticks parent then child. Require its child owner,
    // work and selected action record, not merely Event0's registered names.
    const uintptr_t parent=Field<uintptr_t>(actor,1456),child=Field<uintptr_t>(actor,1200),record=Field<uintptr_t>(actor,1192);
    if(!Range(parent,112)||!Range(child,112)||child==parent||Field<uintptr_t>(child)!=p.script||
        Field<uintptr_t>(child,96)!=actor||Field<uintptr_t>(child,88)!=Field<uintptr_t>(parent,88)||
        Field<uintptr_t>(child,32)!=Field<uintptr_t>(parent,32)||(Field<unsigned>(child,56)&3u)!=1u)return false;
    const uintptr_t actions=Field<uintptr_t>(actor,1184);
    if(!Range(actions,4096)||record<actions||record-actions>=4096||(record-actions)%32||!Field<unsigned>(record))return false;
    const int resolved=Field<int>(actor,388),logical=Field<int>(actor,384);
    if(resolved!=logical||Field<int>(actor,392)!=-1||!(Field<unsigned>(actor,396)&1)||
        !isfinite(Field<float>(actor,408))||Field<float>(actor,408)<=0||
        !isfinite(Field<float>(actor,412)))return false;
    for(const auto& m:expansion_pins::Motions)if(m.model==p.objectId&&m.ordinal==unsigned(resolved)){
        const uintptr_t inner=p.mset+m.entry[2];
        return Field<uintptr_t>(actor,368)==inner+m.motionEntry[2]&&
            Field<uintptr_t>(actor,376)==(m.triggerEntry[3]?inner+m.triggerEntry[2]:0)&&
            ExpansionMotion(p.mset,m,true);
    }return false;
}
