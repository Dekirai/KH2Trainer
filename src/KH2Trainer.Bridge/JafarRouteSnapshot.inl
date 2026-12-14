#include "FieldSnapshotMemory.inl"
// Read-only Agrabah encounter observation. Called on the ordinary snapshot cadence.
namespace jafar_route {
constexpr unsigned SegmentSlot = 1007, TargetSlot = 1008, DirectionSlot = 1009;
constexpr uintptr_t Actors = 0x2A171C8, PathHead = 0x2B59998, PathTail = 0x2B599A0;
constexpr unsigned MaxActors = 192, MaxPaths = 96;
// Original N_AL070_BTL; room al14.ard groups b_62 and b_63 supply the two static walk paths.
constexpr BYTE JafarObject[] = {
    0x39, 0x06, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x4E, 0x5F, 0x41, 0x4C, 0x30, 0x37, 0x30, 0x5F,
    0x42, 0x54, 0x4C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x4E, 0x5F, 0x41, 0x4C, 0x30, 0x37, 0x30, 0x5F,
    0x42, 0x54, 0x4C, 0x2E, 0x6D, 0x73, 0x65, 0x74, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x0B, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};
constexpr BYTE CarpetPath[] = {
    0x7D, 0x01, 0x0E, 0x00, 0x00, 0x00, 0x00, 0x00, 0xA9, 0x8D, 0x19, 0x46, 0x00, 0x80, 0x3B, 0xC5,
    0x48, 0x4B, 0x5C, 0xC6, 0xFE, 0x6E, 0xA7, 0x45, 0x9A, 0x65, 0xE4, 0xC4, 0xAE, 0x16, 0x93, 0xC6,
    0xB0, 0xF2, 0x18, 0x45, 0xBA, 0x19, 0xC8, 0xC4, 0x6E, 0x6E, 0x66, 0xC6, 0x3D, 0x5E, 0x99, 0xC4,
    0x33, 0x83, 0x43, 0xC4, 0x57, 0xA7, 0x3E, 0xC6, 0x66, 0x4D, 0xB4, 0xC5, 0x31, 0x08, 0x3C, 0xC4,
    0x26, 0xE3, 0x7D, 0xC6, 0xC3, 0xE3, 0x34, 0xC5, 0x52, 0xE0, 0x6A, 0xC4, 0x1F, 0x37, 0xA4, 0xC6,
    0x8F, 0xFC, 0x44, 0xC5, 0xFA, 0x96, 0x9E, 0xC4, 0xA4, 0x01, 0xBF, 0xC6, 0x25, 0x86, 0xED, 0x43,
    0x36, 0x7D, 0x42, 0xC5, 0x43, 0x55, 0xD5, 0xC6, 0x58, 0x51, 0x72, 0x45, 0x48, 0x03, 0x0F, 0xC5,
    0x6C, 0x93, 0xC0, 0xC6, 0xDB, 0x74, 0x90, 0x45, 0x5A, 0x84, 0xE0, 0xC4, 0xA7, 0xE5, 0xB5, 0xC6,
    0xA4, 0xD8, 0x77, 0xC4, 0x3D, 0xFA, 0x47, 0xC4, 0xF6, 0xB0, 0x8A, 0xC6, 0x5C, 0x39, 0x46, 0xC5,
    0x7D, 0xCF, 0xD1, 0xC3, 0x2A, 0x3B, 0x2C, 0xC6, 0xE1, 0x2B, 0x86, 0xC5, 0x93, 0x50, 0x17, 0xC4,
    0x85, 0x1B, 0x3B, 0xC5, 0xF1, 0x0C, 0x1C, 0xC6, 0x8B, 0x4C, 0x50, 0xC4, 0x0A, 0x27, 0x62, 0x44,
};
constexpr BYTE ShortPath[] = {
    0xED, 0x01, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x75, 0x48, 0xA7, 0xC5, 0x00, 0x00, 0xFA, 0xC3,
    0x3D, 0x56, 0xD2, 0xC4, 0xB7, 0x06, 0x93, 0xC6, 0x00, 0xC0, 0xDA, 0xC5, 0x71, 0x48, 0xDD, 0x45,
    0x13, 0xA8, 0xCA, 0xC6, 0x00, 0x58, 0xC8, 0xC5, 0x43, 0x1D, 0x32, 0x46,
};
using field_snapshot::SampleRegions;
using field_snapshot::Read;
using field_snapshot::Link;
struct Values { int segment, target, direction; };

bool FindActorPath(SampleRegions& memory, uintptr_t& found, uintptr_t& group) {
    uintptr_t node = At<uintptr_t>(Actors), paths[MaxActors]{};
    unsigned count = 0;
    found = 0;
    // Keep only paths with live Actor references, on the stack for this sample.
    // An ambiguous owner cannot produce a valid report even if the registry is intact.
    while (node) {
        if (count == MaxActors || !memory.Covers(node, 2708)) return false;
        const uintptr_t path = Read<uintptr_t>(node, 1584);
        paths[count++] = path;
        if (path && !(Read<unsigned>(node, 288) & 0x10080000) && !(Read<unsigned>(node, 2488) & 4)) {
            uintptr_t object;
            if (!Link(node, 8, object) || !memory.Covers(object, 96)) return false;
            if (Read<unsigned>(object, 0) == 1593) {
                if (found || DecodePacked(Read<uint32_t>(node, 4)) != node || !player_role::ObjectMember(object, [&memory](uintptr_t address, SIZE_T length) { return memory.Covers(address, length); }) ||
                    memcmp(reinterpret_cast<const void*>(object), JafarObject, sizeof(JafarObject))) return false;
                found = path;
                group = Read<uintptr_t>(node, 2536);
            }
        }
        if (!Link(node, 2704, node)) return false;
    }
    if (!found) return false;
    unsigned owners = 0;
    for (unsigned i = 0; i < count; ++i) if (paths[i] == found) ++owners;
    return owners == 1;
}

bool Registered(SampleRegions& memory, uintptr_t head, uintptr_t tail, uintptr_t wanted) {
    if (!head || !tail) return false;
    uintptr_t last = 0;
    unsigned count = 0;
    bool found = false;
    for (uintptr_t path = head; path;) {
        if (++count > MaxPaths || !memory.Covers(path, 176)) return false;
        found |= path == wanted;
        last = path;
        if (!Link(path, 168, path)) return false;
    }
    return found && last == tail;
}

bool Observe(const TrainerContext& c, Values& result) {
    if (!g_base || c.base != g_base || !c.sceneReady || At<BYTE>(0x717008) != 7 || At<BYTE>(0x717009) != 14) return false;
    const auto head = At<uintptr_t>(PathHead), tail = At<uintptr_t>(PathTail);
    if (!head || !tail || !combat::PhaseReady()) return false;
    const uintptr_t scheduler = At<uintptr_t>(0x716868);
    if (Read<uintptr_t>(scheduler, 32)) return false;
    SampleRegions memory{};
    uintptr_t path = 0, group = 0;
    if (!FindActorPath(memory, path, group) || !Registered(memory, head, tail, path) || !memory.Covers(group, 72)) return false;
    if (Read<BYTE>(path, 139) || Read<int>(path, 4) != 0) return false;
    const int count = Read<int>(path, 8);
    const uintptr_t source = Read<uintptr_t>(path, 160);
    if ((count != 3 && count != 14) || count != Read<int>(path, 12) ||
        !memory.Covers(Read<uintptr_t>(path, 128), SIZE_T(count) * 32)) return false;
    // 3FF460/3FF4A0 resolve the original spawn group's raw walk-path table.
    const uintptr_t groupDefinition = Read<uintptr_t>(group, 8);
    if (!memory.Covers(groupDefinition, 10) || Read<uint16_t>(groupDefinition, 8) != 1 ||
        Read<uintptr_t>(group, 64) != source) return false;
    const SIZE_T sourceSize = 8 + SIZE_T(count) * 12;
    if (!memory.Covers(source, sourceSize) ||
        memcmp(reinterpret_cast<const void*>(source), count == 14 ? CarpetPath : ShortPath, sourceSize)) return false;
    const BYTE forward = Read<BYTE>(path, 136), locked = Read<BYTE>(path, 138);
    if (Read<BYTE>(path, 16) || forward > 1 || locked > 1) return false;
    const float cursor = Read<float>(path, 24);
    const int target = Read<int>(path, 152);
    if (!isfinite(cursor) || cursor < 0 || cursor > float(count - 1) || target < -1 || target >= count) return false;
    result = {static_cast<int>(cursor), target, int(forward) + int(locked) * 2};
    return true;
}
}

void JafarRouteSnapshot(const TrainerContext& c) {
    jafar_route::Values values{};
    if (jafar_route::Observe(c, values)) {
        SnapshotValue(jafar_route::SegmentSlot, values.segment);
        SnapshotValue(jafar_route::TargetSlot, values.target);
        SnapshotValue(jafar_route::DirectionSlot, values.direction);
    }
}
