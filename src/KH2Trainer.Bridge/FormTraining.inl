// The form and summon levels in an original Steam save. Read only on scheduled publications.
namespace form_training {
constexpr unsigned FirstSlot=171, SecondSlot=172;
constexpr uintptr_t Levels=0x2AE5708, Summons=0x2AE55E8, FormRecords=0x9ABDA0+3588;
struct LevelRow { BYTE key, growth; WORD grant; uint32_t exp; };
static_assert(sizeof(LevelRow)==8);
constexpr LevelRow Expected[][7]{
    {{0x1,0,0,6},{0x2,0,0,16},{0x3,0,0,25},{0x4,0,0,42},{0x5,0,0,63},{0x6,0,0,98},{0x7,0,0,0}},
    {{0x11,1,0,80},{0x12,1,385,160},{0x13,2,0,280},{0x14,2,162,448},{0x15,3,0,560},{0x16,3,162,672},{0x17,4,0,0}},
    {{0x21,1,0,12},{0x22,1,386,24},{0x23,2,0,48},{0x24,2,412,76},{0x25,3,0,133},{0x26,3,413,157},{0x27,4,0,0}},
    {{0x31,1,0,3},{0x32,1,568,6},{0x33,2,0,12},{0x34,2,405,19},{0x35,3,0,23},{0x36,3,407,27},{0x37,4,0,0}},
    {{0x41,1,0,40},{0x42,1,387,80},{0x43,2,0,140},{0x44,2,163,224},{0x45,3,0,448},{0x46,3,163,668},{0x47,4,0,0}},
    {{0x51,1,0,12},{0x52,1,388,24},{0x53,2,0,48},{0x54,2,398,76},{0x55,3,0,133},{0x56,3,398,157},{0x57,4,0,0}}
};
struct Unlock { WORD id; BYTE slot; };
constexpr Unlock Items[]{{383,3},{159,36},{25,0},{160,37},{26,1},{27,2},{563,83},{31,6},{29,4}};
constexpr WORD Growth[][5]{{0,94,95,96,97},{0,98,99,100,101},{0,564,565,566,567},{0,102,103,104,105},{0,106,107,108,109}};
struct Reading { uint64_t words[2]; uintptr_t levels,summons,items,map; };
#ifdef KH2_FORM_TRAINING_TESTS
void (*afterSample)()=nullptr;
#endif
bool Read(const TrainerContext& c, int form, Reading& out) {
    if (!At<BYTE>(0x9BA8D0) || At<BYTE>(0x9BA8D1) || At<uintptr_t>(0x2A105D0)!=c.player ||
        !progression::SaveReady(c) || !Readable(reinterpret_cast<void*>(c.player),3556) ||
        !Readable(reinterpret_cast<void*>(c.status),632) || PlayerField<uintptr_t>(c.player,1472)!=c.status ||
        PlayerField<int>(c.player,3552)!=form || PlayerField<unsigned>(c.status,608)!=1 ||
        PlayerSave(c)!=progression::Character(c,1)) return false;
    out.levels=At<uintptr_t>(Levels);
    out.summons=At<uintptr_t>(Summons);
    out.map=At<uintptr_t>(0x2A0FF68);
    if(!Readable(reinterpret_cast<void*>(out.levels),368) || !Readable(reinterpret_cast<void*>(out.summons),264) ||
       PlayerField<uint64_t>(out.levels,0)!=(45ull<<32|2) || PlayerField<uint64_t>(out.summons,0)!=(4ull<<32|2) ||
       memcmp(reinterpret_cast<void*>(out.levels+8),Expected,sizeof(Expected)) ||
       memcmp(reinterpret_cast<void*>(c.base+0x5C9030),Growth,sizeof(Growth))) return false;
    progression::ItemTable items{};
    if(!progression::Items(c,items) || items.count!=535 || PlayerField<unsigned>(items.data-8,0)!=6) return false;
    out.items=items.data;
    unsigned owned=0;
    for(unsigned i=0;i<9;++i) {
        const auto row=reinterpret_cast<const BYTE*>(items.data+24*(148+i));
        const auto& expected=Items[i];
        if(*reinterpret_cast<const WORD*>(row)!=expected.id || row[2]!=(i<4?20:21) || row[3]!=1 ||
           progression::ItemSlot(row)!=expected.slot) return false;
        if(i<4 ? PlayerField<WORD>(out.summons,10+64*i)!=expected.id :
           At<WORD>(0x5C5D0A+2*(i-4))!=expected.id) return false;
        const BYTE bits=At<BYTE>(progression::SaveRva+progression::Unique+expected.slot/8);
        if(bits&(1u<<(expected.slot%8))) owned|=1u<<i;
    }
    const unsigned mode=PlayerField<BYTE>(c.status,431);
    const unsigned current=mode==3 ? 0u : (form>=1 && form<=5 && mode==2 ? unsigned(form) : 6u);
    // Two exact 52-bit integers, each with a matching ownership, activity and map header.
    const uint64_t header=uint64_t(owned | (current<<9) | (PlayerExpAllowed()?4096u:0u))<<39;
    out.words[0]=out.words[1]=header;
    for(unsigned i=0;i<6;++i) {
        if(!(owned & (i ? 1u<<(i+3) : 15u))) continue; // Locked Final uses +4 for attempts.
        const auto record=FormRecords + (i?56*(i-1):0);
        const unsigned level=At<BYTE>(i?record+2:0x9ACDD6);
        const unsigned xp=At<uint32_t>(i?record+4:0x9ACF94);
        if(level<1 || level>7 || (level==7?xp!=0:xp>=Expected[i][level-1].exp)) return false;
        out.words[i/3]|=uint64_t(level | (xp<<3)) << (13*(i%3));
    }
    return true;
}
bool Snapshot(const TrainerContext& c, const gameplay_state::State& game, Reading* sample=nullptr) {
    if(!c.sceneReady || c.base!=g_base || !g_base || !game.known || game.role!=player_role::Sora ||
       game.form<0 || game.form>6 || (game.blockers & (gameplay_state::Unknown|gameplay_state::Loading|
       gameplay_state::NoPlayer|gameplay_state::Transition))) return false;
    Reading a{}, b{};
    if(!Read(c,game.form,a)) return false;
#ifdef KH2_FORM_TRAINING_TESTS
    if(afterSample) afterSample();
#endif
    if(!Read(c,game.form,b) || memcmp(&a,&b,sizeof(a))) return false;
    SnapshotValue(FirstSlot,static_cast<double>(a.words[0]));
    SnapshotValue(SecondSlot,static_cast<double>(a.words[1]));
    if(sample) *sample=a;
    return true;
}
}
