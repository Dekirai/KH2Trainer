#pragma once
namespace field_snapshot {
template<typename T> const T& Read(uintptr_t pointer, SIZE_T offset) {
    return *reinterpret_cast<const T*>(pointer + offset);
}
// A fresh set of page ranges for this one post-update observation. Capping queries
// bounds game-thread work even if all 192 actors occupy unrelated allocations.
struct SampleRegions {
    static constexpr unsigned Limit = 12;
    struct Span { uintptr_t begin, end; } checked[Limit]{};
    unsigned used = 0;

    bool Covers(uintptr_t start, SIZE_T length) {
        if (!start || !length || length > UINTPTR_MAX - start) return false;
        const uintptr_t end = start + length;
        while (start < end) {
            unsigned i = 0;
            while (i < used && !(checked[i].begin <= start && start < checked[i].end)) ++i;
            if (i == used) {
                if (used == Limit) return false;
                MEMORY_BASIC_INFORMATION info{};
                if (VirtualQuery(reinterpret_cast<const void*>(start), &info, sizeof(info)) != sizeof(info) ||
                    !ReadableProtection(info)) return false;
                const uintptr_t begin = reinterpret_cast<uintptr_t>(info.BaseAddress);
                if (info.RegionSize > UINTPTR_MAX - begin || begin > start || start >= begin + info.RegionSize) return false;
                checked[used++] = {begin, begin + info.RegionSize};
            }
            start = checked[i].end;
        }
        return true;
    }
};
bool Link(uintptr_t from, unsigned offset, uintptr_t& to) {
    const uint32_t packed = Read<uint32_t>(from, offset);
    to = DecodePacked(packed);
    // A non-null encoding requires a live, aligned segment entry.
    if (!packed) return true;
    const uintptr_t region = At<uintptr_t>(0x2B0D720 + ((packed & 0x7fffffffu) >> 25) * 8);
    return region && !(region & 0x1ffffffu) && to;
}
}
