#pragma once
namespace synthesis_planner {
constexpr unsigned MetaSlot = 307, FirstStockSlot = 308, StockWords = 12;
// 2AB390 appends every type-16 item in 3E3960 table iteration order.
constexpr uint16_t Materials[] = {
    317,318,319,320,378,379,380,381,325,326,327,328,333,334,335,336,329,330,331,332,
    280,281,282,283,337,338,339,340,341,342,343,344,345,346,347,348,576,577,578,579,
    580,581,582,583,349,350,351,352,353,354,355,356,357,358,359,360,585,584,377,361
};
static_assert(_countof(Materials) == 5 * StockWords);

void Capabilities() {
    for (unsigned slot=MetaSlot; slot<FirstStockSlot+StockWords; ++slot) SupportCapability(slot);
}

void Snapshot(const TrainerContext& c, const gameplay_state::State& state) {
    if (!anti_points::SavedSora(c,state)) return;
    progression::ItemTable table{};
    if (!progression::Items(c,table) || table.count!=535) return;
    unsigned index=0;
    for (unsigned i=0; i<table.count; ++i) {
        const auto* row=reinterpret_cast<const BYTE*>(table.data+24*i);
        if (row[2]!=16) continue;
        if (index >= _countof(Materials) || *reinterpret_cast<const uint16_t*>(row)!=Materials[index]) return;
        ++index;
    }
    if (index != _countof(Materials)) return;
    // Bits at +4A04 are set when a recipe/free-development entry is registered.
    // 2AAE60 reads remaining materials at +4A34. The later lifetime totals differ.
    const auto* save=reinterpret_cast<const BYTE*>(c.base+progression::SaveRva);
    if (!Readable(save+0x4A04,0x4A34-0x4A04+sizeof(uint32_t)*_countof(Materials))) return;
    const auto* learned=reinterpret_cast<const uint32_t*>(save+0x4A04);
    uint64_t meta=*reinterpret_cast<const uint32_t*>(save+0x4A28) & 0x3FFu;
    for (unsigned i=0; i<30; ++i) {
        const unsigned bit=i*2;
        if (learned[bit/32] & (1u<<(bit%32))) meta |= uint64_t(1) << (10+i);
    }
    const auto* stock=reinterpret_cast<const uint32_t*>(save+0x4A34);
    uint64_t words[StockWords]{};
    for (unsigned i=0; i<_countof(Materials); ++i) {
        const uint32_t amount=stock[i];
        if (amount>999) return;
        words[i/5] |= uint64_t(amount) << (10*(i%5));
    }
    SnapshotValue(MetaSlot,static_cast<double>(meta));
    for (unsigned i=0; i<StockWords; ++i) SnapshotValue(FirstStockSlot+i,static_cast<double>(words[i]));
}
}
