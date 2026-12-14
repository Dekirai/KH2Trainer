#pragma once
namespace merchant_guide {
constexpr unsigned StatusSlot=362;
void Capabilities() { SupportCapability(StatusSlot); }
void Snapshot(const TrainerContext& c, const gameplay_state::State& state) {
    if (!anti_points::SavedSora(c,state)) return;
    // 3E38F0 tests original DWORDs from 9ABC40. Only these 45 bits describe the shop catalogue.
    constexpr uintptr_t FlagsRva=0x9ABC40;
    const auto* flags=reinterpret_cast<const uint32_t*>(c.base+FlagsRva);
    if(!Readable(flags+1,3*sizeof(*flags))) return;
    const uint32_t f1=flags[1], f2=flags[2], f3=flags[3];
    const uint64_t visits=((f1>>9)&0xffffu) | (uint64_t(f1>>31)<<16) |
        (uint64_t(f2&7u)<<17) | (uint64_t((f2>>8)&1u)<<20);
    const uint64_t materials=uint64_t(f2>>9) | (uint64_t(f3&1u)<<23);
    SnapshotValue(StatusSlot,static_cast<double>(visits|(materials<<21)));
}
}
