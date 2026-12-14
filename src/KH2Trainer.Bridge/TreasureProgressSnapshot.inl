#pragma once
// The native chest action and Jiminy's treasure list share OverallChestIndex.
// Observe the live item and visibility gate, preserving item-only randomizers.
namespace treasure_progress {
constexpr unsigned WorldSlot=260, PhysicalOpenedSlot=261, PhysicalTotalSlot=262;
constexpr unsigned JournalOpenedSlot=263, JournalListedSlot=264, HintSlot=265;
constexpr unsigned MaterialSlots[]={367,374,375,419}, BitsPerMaterialSlot=40;
constexpr uintptr_t TableRva=0x2a0f7a0, OpenedRva=0x9abc5c, StoryRva=0x9ab540;
constexpr unsigned Rows=430, Chests=317, MaxBit=411, StoryWords=19*8, OpenedWords=13;
constexpr uint64_t RetailPlaces=0xa9316630ae848e61ULL;
struct Entry {
    uint16_t id,item;
    BYTE type,world,room,slot;
    uint16_t eventFlag,openedBit;
};
static_assert(sizeof(Entry)==12 && offsetof(Entry,openedBit)==10,"Original treasure table layout");
struct Table { uint16_t version,count; Entry rows[Rows]; };
static_assert(offsetof(Table,rows)==4,"Original table header");
struct SaveFlags { uint32_t story[StoryWords],opened[OpenedWords]; };
struct MaterialEntry { Entry retail; BYTE position; };
#include "MaterialChestRows.inl"
static_assert(_countof(RetailMaterialRows)==Rows);
struct Counts {
    unsigned opened=0,physical=0,listedOpened=0,listed=0,hint=0;
    bool missingUnknown=false, originalMaterialTable=true;
    uint64_t openedMaterials[_countof(MaterialSlots)]{};
};

bool Story(const SaveFlags& save,unsigned id) {
    return id!=0xffff && (save.story[8*(id>>10)+((id&1023)>>5)]&(1u<<(id&31)))!=0;
}
int Chapter(unsigned world) {
    // 2F23D0 groups world 1 and Olympus (6) in Jiminy's chapter 3.
    constexpr int chapter[]={-1,3,0,-1,1,2,3,4,5,6,7,8,9,10,11,-1,12,13,14};
    return world<_countof(chapter)?chapter[world]:-1;
}
uint64_t HashByte(uint64_t hash,unsigned byte) { return (hash^byte)*1099511628211ULL; }
struct Pin { unsigned rva,length; uint64_t hash; };
constexpr Pin DecisionCode[]={
    {0x3a1ea0,46,0x3aa4cce603786d55ULL},
    {0x3359ff,162,0xec44646cfa7b4f92ULL},
    {0x2f5db0,10,0x602138d65fad0343ULL},
    {0x39a980,62,0x9b0ae7f46e1eeb7ULL},
    {0x3a1c1b,33,0x5d6fe5b023e770eeULL},
};
bool OriginalDecisions() {
    for (const Pin& pin:DecisionCode) {
        uint64_t hash=14695981039346656037ULL;
        const auto* code=reinterpret_cast<const BYTE*>(g_base+pin.rva);
        for(unsigned i=0;i<pin.length;++i) hash=HashByte(hash,code[i]);
        if(hash!=pin.hash) return false;
    }
    return true;
}
#ifdef KH2_TREASURE_TESTS
void (*testAfterObservation)()=nullptr;
#endif
bool Count(const Table& table,const SaveFlags& save,unsigned world,unsigned room,Counts& out) {
    if(table.version!=3 || table.count!=Rows || Chapter(world)<0) return false;
    const bool reveal=Story(save,0x4837);
    Counts next{}; uint64_t hash=14695981039346656037ULL;
    unsigned physicalRows=0; bool hintInCurrentRoom=false;
    for(unsigned index=0;index<Rows;++index) {
        const Entry& row=table.rows[index];
        if(next.originalMaterialTable) {
            const MaterialEntry& expected=RetailMaterialRows[index];
            if(memcmp(&row,&expected.retail,sizeof(Entry))!=0) next.originalMaterialTable=false;
            else if(expected.position!=255 && (save.opened[row.openedBit>>5]&(1u<<(row.openedBit&31)))) {
                next.openedMaterials[expected.position/BitsPerMaterialSlot]|=1ULL<<(expected.position%BitsPerMaterialSlot);
            }
        }
        if(row.type==1) { if(row.openedBit) return false; continue; }
        if(row.type!=0 || !row.openedBit || row.openedBit>MaxBit || row.world>=19) return false;
        hash=HashByte(hash,row.world); hash=HashByte(hash,row.room); hash=HashByte(hash,row.slot);
        hash=HashByte(hash,row.openedBit&255); hash=HashByte(hash,row.openedBit>>8);
        ++physicalRows;
        if(Chapter(row.world)!=Chapter(world)) continue;
        const bool opened=(save.opened[row.openedBit>>5]&(1u<<(row.openedBit&31)))!=0;
        if(row.world==world) { ++next.physical; if(opened) ++next.opened; }
        if(!(row.eventFlag&0xf7ff)) continue;
        if(row.eventFlag!=0xffff && ((row.eventFlag>>10)>=19 || (row.eventFlag&1023)>=256)) return false;
        if(!reveal && !Story(save,row.eventFlag)) continue;
        ++next.listed;
        if(opened) { ++next.listedOpened;continue; }
        if(!row.item) {next.missingUnknown=true;continue;}
        const bool here=row.world==world && row.room==room;
        if(!next.hint || (here && !hintInCurrentRoom)) {
            next.hint=(unsigned(row.openedBit)<<16)|unsigned(row.item);
            hintInCurrentRoom=here;
        }
    }
    // A row's decoded index must still identify the same original physical place.
    // The fingerprint covers model-independent location and bit identity only.
    if(physicalRows!=Chests || hash!=RetailPlaces) return false;
    out=next; return true;
}
void Snapshot(const TrainerContext& c,const gameplay_state::State& game) {
    if(!c.sceneReady || c.base!=g_base || !g_base || !game.known ||
       (game.blockers&(gameplay_state::Unknown|gameplay_state::Loading|gameplay_state::NoPlayer|gameplay_state::Transition))) return;
    if(At<uint64_t>(progression::SaveRva)!=0x0000003A4A32484BULL || !c.player ||
       At<uintptr_t>(0x2a105d0)!=c.player || !At<BYTE>(0x9ba8d0) || At<BYTE>(0x9ba8d1)) return;
    const auto location=At<uint16_t>(0x717008);
    const auto table=At<uintptr_t>(TableRva);
    if(Chapter(location&255)<0 || !table || (table&1) || !Readable(reinterpret_cast<const void*>(table),sizeof(Table))) return;
    if(!OriginalDecisions()) return;
    Table stable;
    memcpy(&stable,reinterpret_cast<const void*>(table),sizeof(stable));
    SaveFlags save{};
    memcpy(save.story,reinterpret_cast<const void*>(c.base+StoryRva),sizeof(save.story));
    memcpy(save.opened,reinterpret_cast<const void*>(c.base+OpenedRva),sizeof(save.opened));
    Counts counts{};
    if(!Count(stable,save,location&255,location>>8,counts)) return;
#ifdef KH2_TREASURE_TESTS
    if(testAfterObservation) testAfterObservation();
#endif
    if(table!=At<uintptr_t>(TableRva) || location!=At<uint16_t>(0x717008) ||
       c.player!=At<uintptr_t>(0x2a105d0) || At<uint64_t>(progression::SaveRva)!=0x0000003A4A32484BULL ||
       !At<BYTE>(0x9ba8d0) || At<BYTE>(0x9ba8d1) ||
       !Readable(reinterpret_cast<const void*>(table),sizeof(stable)) ||
       memcmp(&stable,reinterpret_cast<const void*>(table),sizeof(stable)) ||
       memcmp(save.opened,reinterpret_cast<const void*>(c.base+OpenedRva),sizeof(save.opened)) ||
       memcmp(save.story,reinterpret_cast<const void*>(c.base+StoryRva),sizeof(save.story))) return;
    SnapshotValue(WorldSlot,location&255); SnapshotValue(PhysicalOpenedSlot,counts.opened);
    SnapshotValue(PhysicalTotalSlot,counts.physical); SnapshotValue(JournalOpenedSlot,counts.listedOpened);
    SnapshotValue(JournalListedSlot,counts.listed);
    if(counts.hint || !counts.missingUnknown) SnapshotValue(HintSlot,counts.hint);
    if(counts.originalMaterialTable) {
        for(unsigned i=0;i<_countof(MaterialSlots);++i)
            SnapshotValue(MaterialSlots[i],double(counts.openedMaterials[i]));
    }
}
void Capabilities() {
    for(unsigned slot=WorldSlot;slot<=HintSlot;++slot) SupportCapability(slot);
    for(unsigned slot:MaterialSlots) SupportCapability(slot);
}
}
