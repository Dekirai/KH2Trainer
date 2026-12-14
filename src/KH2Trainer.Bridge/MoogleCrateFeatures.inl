#pragma once
// One equipment copy in normal saved bag stock, on the ordinary command thread.
namespace moogle_crate {
constexpr unsigned ActionSlot = 1019, MaskSlot = 1020;
struct Item {
    unsigned id, row, type, stock;
    uint16_t name;
    const wchar_t* receipt;
};
constexpr Item items[] = {
    {8, 363, 15, 7, 0xBA0F, L"Added one Ability Ring to the bag."},
    {11, 368, 15, 10, 0xBA15, L"Added one Expert's Ring to the bag."},
    {67, 329, 14, 60, 0xBA4F, L"Added one Elven Bandanna to the bag."},
    {78, 331, 14, 71, 0xBA57, L"Added one Protect Belt to the bag."}
};

struct Bag {
    BYTE* stock = nullptr;
    unsigned available = 0;
};

bool Inspect(const TrainerContext& c, const gameplay_state::State& state, Bag& bag) {
    if (!state.controllable || !anti_points::SavedSora(c, state) ||
        At<uintptr_t>(rescue_features::GameOverRva)) return false;
    progression::ItemTable table{};
    if (!progression::Items(c, table)) return false;
    auto* stock = reinterpret_cast<BYTE*>(c.base + progression::SaveRva + progression::Stock);
    if (!Readable(stock, 72)) return false;
    unsigned mask = 0;
    for (unsigned i = 0; i < _countof(items); ++i) {
        const auto& item = items[i];
        if (item.row >= table.count) return false;
        const BYTE* row = reinterpret_cast<const BYTE*>(table.data + 24 * item.row);
        if (*reinterpret_cast<const uint16_t*>(row) != item.id || row[2] != item.type ||
            !progression::CountItem(row) || progression::ItemSlot(row) != item.stock ||
            *reinterpret_cast<const uint16_t*>(row + 8) != item.name || stock[item.stock] > 99) return false;
        if (stock[item.stock] < 99) mask |= 1u << i;
    }
    bag = {stock, mask};
    return true;
}

void Snapshot(const TrainerContext& c, const gameplay_state::State& state) {
    Bag bag{};
    if (Inspect(c, state, bag)) SnapshotValue(MaskSlot, bag.available);
}

void Handle(const TrainerContext& c, const gameplay_state::State& state, const double args[8], TrainerResult& result) {
    result = {2, L"Select a random item (0), Ability Ring (8), Expert's Ring (11), Elven Bandanna (67) or Protect Belt (78)."};
    if (!IsInteger(args[0], 0, 78)) return;
    for (unsigned i=1; i<8; ++i) if (args[i] != 0) return;
    unsigned requestedMask=0;
    for (unsigned i=0; i<_countof(items); ++i)
        if (!args[0] || args[0] == items[i].id) requestedMask |= 1u << i;
    if (!requestedMask) return;
    result = {3, L"Load a playable Sora scene with the original equipment table and valid bag stock."};
    Bag bag{};
    if (!Inspect(c, state, bag)) return;
    unsigned choices[4]{}, count=0;
    for (unsigned i=0; i<_countof(items); ++i)
        if (requestedMask & bag.available & (1u << i)) choices[count++]=i;
    result = {3, L"The requested equipment stacks are full."};
    if (!count) return;
    unsigned index=0;
    if (count > 1) {
        // NewInstance samples the nonzero uint64 range from the OS. Discard its
        // short tail so all eligible stacks have exactly equal probability.
        uint64_t draw=0;
        const auto end=UINT64_MAX-UINT64_MAX%count;
        do {
            if (!actor_lifetime::NewInstance(draw)) { result={3,L"Equipment draw unavailable."}; return; }
        } while (draw>end);
        index=static_cast<unsigned>((draw-1)%count);
    }
    const auto& chosen=items[choices[index]];
    BYTE* target=bag.stock+chosen.stock;
    result = {3, L"Bag stock changed before the grant could be applied."};
    if (!Writable(target,1)) return;
    const BYTE before=*target;
    if (before>=99) return;
    // Exactly one compare/exchange. On a concurrent edit the player keeps the
    // new value, and no second item or repeated increment is attempted.
    const auto actual=_InterlockedCompareExchange8(reinterpret_cast<volatile char*>(target),
        static_cast<char>(before+1),static_cast<char>(before));
    if (static_cast<BYTE>(actual) != before) return;
    result={0,chosen.receipt};
}
}
