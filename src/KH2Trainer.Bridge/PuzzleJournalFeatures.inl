// Retail 15jigsaw has six pictures and ten-byte placement records.
// See docs/research/journal-20261208 for the original tables and selector.
namespace puzzle_journal {
constexpr unsigned First=249, Pictures=6, TotalSlot=255, SolvedSlot=256, HintSlot=257;
constexpr uintptr_t OwnedRva=0x9ABD50, SolvedRva=0x9AE6CC, PlacementTableRva=0x2AE5640;
constexpr unsigned Rows=158, RowSize=10;
constexpr unsigned Sizes[Pictures]={12,12,12,12,48,48};
constexpr uint64_t RetailLayoutHash=0x939018da5b593b89ULL;

unsigned Count(uint64_t bits) {
    unsigned n=0;
    while(bits) { bits &= bits-1; ++n; }
    return n;
}
bool StoryAllows(unsigned flag) {
    if (!flag) return true;
    if (flag == 0xffff) return false;
    const unsigned word=8*(flag>>10) + ((flag & 1023)>>5);
    return (At<uint32_t>(0x9AB540+4*word) & (uint32_t(1)<<(flag & 31))) != 0;
}

// Rank original locations by room first, then the current world, then anywhere.
// The first currently eligible original placement wins a tie. Pictures can
// have alternative placements; both consult the same ownership bit.
int FindHint(const BYTE* rows, unsigned count, const uint64_t owned[Pictures], unsigned world, unsigned room) {
    int best=-1, rank=3;
    for(unsigned i=0;i<count;++i) {
        const auto* row=rows+i*RowSize;
        const unsigned picture=row[0], part=row[1];
        if(picture>=Pictures || part>=Sizes[picture]) return -1;
        if(owned[picture] & (uint64_t(1)<<part)) continue;
        const int distance=row[4]!=world?2:row[5]!=room?1:0;
        if(distance>=rank || !StoryAllows(uint16_t(row[8]) | (uint16_t(row[9])<<8))) continue;
        best=static_cast<int>(i);
        rank=distance;
        if(rank==0) break;
    }
    // Zero is a valid observation that no currently story-listed piece remains.
    return best+1;
}

int Hint(const uint64_t owned[Pictures], unsigned world, unsigned room) {
    const uintptr_t table=At<uintptr_t>(PlacementTableRva);
    if (!rescue_features::Range(table,8+Rows*RowSize) || rescue_features::Field<int>(table,4)!=Rows) return -1;
    const auto* rows=reinterpret_cast<const BYTE*>(table+8);
    uint64_t digest=14695981039346656037ULL;
    for(unsigned i=0;i<Rows*RowSize;++i) digest=(digest^rows[i])*1099511628211ULL;
    if(digest!=RetailLayoutHash) return -1;
    return FindHint(rows,Rows,owned,world,room);
}

void Snapshot(const TrainerContext& c) {
    if(!rescue_features::ContextReady(c)) return;
    uint64_t owned[Pictures]{};
    unsigned total=0;
    for(unsigned i=0;i<Pictures;++i) {
        owned[i]=At<uint64_t>(OwnedRva+8*i)&((uint64_t(1)<<Sizes[i])-1);
        const unsigned n=Count(owned[i]);
        SnapshotValue(First+i,n);
        total+=n;
    }
    SnapshotValue(TotalSlot,total);
    SnapshotValue(SolvedSlot,At<BYTE>(SolvedRva)&0x3f);
    const int hint=Hint(owned,At<BYTE>(0x717008),At<BYTE>(0x717009));
    if(hint>=0) SnapshotValue(HintSlot,hint);
}
}
