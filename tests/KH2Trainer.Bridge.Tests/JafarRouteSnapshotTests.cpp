// Observe synthetic encounter memory with the production registry/identity code.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <limits>
#define KH2DEV_PAYLOAD_TESTS
#include "../../src/KH2Trainer.Bridge/TrainerBridge.cpp"

namespace {
namespace route = jafar_route;
constexpr uintptr_t Actor = 0x100000, Other = 0x102000, Objects = 0x104000;
constexpr uintptr_t Path = 0x106000, SecondPath = 0x107000, Points = 0x108000;
constexpr uintptr_t Source = 0x109000, Group = 0x10A000, Definition = 0x10B000, Scheduler = 0x10C000;
SharedState shared{};
unsigned checks = 0, failures = 0;

void Check(bool expected, const char* description) {
    ++checks;
    if (!expected) { ++failures; printf("FAIL %s\n", description); }
}
uint32_t Packed(uintptr_t rva) {
    const uintptr_t p = g_base + rva;
    const unsigned slot = unsigned((p >> 25) & 63);
    At<uintptr_t>(0x2B0D720 + 8 * slot) = p & ~uintptr_t(0x1FFFFFF);
    return 0x80000000u | (slot << 25) | (p & 0x1FFFFFFu);
}
void Setup(int count = 14) {
    memset(reinterpret_cast<void*>(g_base + Actor), 0, 0xD000);
    g_shared = &shared;
    At<BYTE>(0x9BA8D0) = 1;
    At<int>(0x716884) = 1;
    At<BYTE>(0x717008) = 7; At<BYTE>(0x717009) = 14;
    At<uintptr_t>(0x716868) = g_base + Scheduler;
    At<uintptr_t>(route::Actors) = g_base + Actor;
    At<uintptr_t>(route::PathHead) = g_base + Path;
    At<uintptr_t>(route::PathTail) = g_base + Path;
    At<uintptr_t>(0x2A25030) = g_base + Objects;
    At<int>(Objects + 4) = 1;
    memcpy(reinterpret_cast<void*>(g_base + Objects + 8), route::JafarObject, sizeof(route::JafarObject));
    At<uint32_t>(Actor + 4) = Packed(Actor);
    At<uint32_t>(Actor + 8) = Packed(Objects + 8);
    At<uintptr_t>(Actor + 1584) = g_base + Path;
    At<uintptr_t>(Actor + 2536) = g_base + Group;
    At<uintptr_t>(Group + 8) = g_base + Definition;
    At<uint16_t>(Definition + 8) = 1;
    At<uintptr_t>(Group + 64) = g_base + Source;
    At<uintptr_t>(Path + 160) = g_base + Source;
    At<uintptr_t>(Path + 128) = g_base + Points;
    At<int>(Path + 8) = At<int>(Path + 12) = count;
    memcpy(reinterpret_cast<void*>(g_base + Source), count == 14 ? route::CarpetPath : route::ShortPath, 8 + count * 12);
    At<float>(Path + 24) = 1.75f; At<int>(Path + 152) = -1; At<BYTE>(Path + 136) = 1;
}
bool Valid(unsigned slot) {
    return (shared.validValues[slot / 64] & (uint64_t(1) << (slot % 64))) != 0;
}
void Snapshot(bool scene = true) {
    memset(shared.validValues, 0, sizeof(shared.validValues));
    JafarRouteSnapshot({g_base, 0, 0, scene});
}
void Hidden(const char* why, bool scene = true) {
    Snapshot(scene);
    Check(!Valid(1007) && !Valid(1008) && !Valid(1009), why);
}
void Values(int index, int target, int direction, const char* why) {
    Snapshot();
    Check(Valid(1007) && Valid(1008) && Valid(1009) && shared.values[1007] == index &&
        shared.values[1008] == target && shared.values[1009] == direction, why);
}
void Run() {
    Check(sizeof(route::JafarObject) == 96 && route::JafarObject[85] == 2 && route::JafarObject[87] == 11,
        "retail object bytes at the previously incorrect positions");
    Setup(); DWORD protection = 0;
    Check(VirtualProtect(reinterpret_cast<void*>(g_base), kImageSize, PAGE_READONLY, &protection) != FALSE,
        "protect the entire simulated game image against writes");
    Values(1, -1, 1, "read-only image; registered untargeted actor, source and fractional cursor");
    Check(VirtualProtect(reinterpret_cast<void*>(g_base), kImageSize, PAGE_READWRITE, &protection) != FALSE,
        "restore fixture for mutations");
    Setup(3); At<float>(Path + 24) = 2; At<int>(Path + 152) = 0;
    for (unsigned i = 0; i < 4; ++i) {
        At<BYTE>(Path + 136) = BYTE(i & 1); At<BYTE>(Path + 138) = BYTE(i >> 1);
        Values(2, 0, i, "short route, endpoint, exact target and native direction flags");
    }
    Setup(); At<float>(Path + 24) = 13; At<int>(Path + 152) = 13; Values(13, 13, 1, "long route endpoint");
    At<float>(Path + 24) = 13.01f; Hidden("cursor overshoots final endpoint");
    Setup(3); At<int>(Path + 152) = 3; Hidden("short-route target checked against actual count");
    Setup(); At<int>(Path + 152) = -2; Hidden("invalid negative target");
    Setup(); At<float>(Path + 24) = std::numeric_limits<float>::quiet_NaN(); Hidden("NaN cursor");
    Setup(); At<float>(Path + 24) = -0.5f; Hidden("negative cursor");
    Setup(); At<BYTE>(0x717008) = 1; Hidden("other world");
    Setup(); At<BYTE>(0x717009) = 13; Hidden("other Agrabah room");
    Setup(); Hidden("scene teardown", false); At<uintptr_t>(Scheduler + 32) = 1; Hidden("active scheduler task");
    Setup(); At<int>(0x716884) = 2; Hidden("field pause");
    Setup(); At<uintptr_t>(route::PathHead) = 0; Hidden("registry removed");
    Setup(); At<uintptr_t>(Actor + 1584) = 0; Hidden("actor unbound");
    Setup(); At<unsigned>(Actor + 288) = 0x10000000; Hidden("retiring actor");
    Setup(); At<unsigned>(Actor + 2488) = 4; Hidden("marked actor");
    Setup(); At<uint32_t>(Actor + 4) = 0; Hidden("wrong actor identity");
    Setup(); At<uintptr_t>(0x2A25030) = 0; Hidden("object outside registered tables");
    Setup(); At<BYTE>(Objects + 8 + 85) ^= 1; Hidden("same object ID with different fingerprint");
    Setup(); At<uint32_t>(Actor + 2704) = Packed(Other); At<uintptr_t>(Other + 1584) = g_base + Path;
    At<uint32_t>(Other + 8) = Packed(Objects + 8); Hidden("two active Jafar actors");
    At<unsigned>(Other + 2488) = 4; Hidden("borrowed path aliases rejected");
    Setup(); At<uint32_t>(Actor + 2704) = Packed(Actor); Hidden("cyclic actor list");
    Setup(); At<uint32_t>(Path + 168) = Packed(SecondPath); At<uintptr_t>(route::PathTail) = g_base + SecondPath;
    Values(1, -1, 1, "whole multi-path registry checked");
    At<uintptr_t>(route::PathTail) = g_base + Path; Hidden("tail differs from final node");
    At<uint32_t>(SecondPath + 168) = Packed(SecondPath); Hidden("cyclic path registry");
    Setup(); At<uintptr_t>(route::PathHead) = At<uintptr_t>(route::PathTail) = g_base + SecondPath; Hidden("unregistered path");
    Setup(); At<int>(Path + 12) = 3; Hidden("capacity mismatch");
    Setup(); At<int>(Path + 4) = 1; Hidden("unexpected start index");
    Setup(); At<BYTE>(Path + 139) = 1; Hidden("dynamic route");
    Setup(); At<BYTE>(Path + 16) = 1; Hidden("unexpected loop");
    Setup(); At<BYTE>(Path + 136) = 2; Hidden("invalid direction");
    Setup(); At<BYTE>(Path + 138) = 2; Hidden("invalid lock");
    Setup(); At<uintptr_t>(Path + 128) = 0; Hidden("freed points");
    Setup(); At<uintptr_t>(Path + 160) = 0; Hidden("missing original route");
    Setup(); At<BYTE>(Source + 23) ^= 1; Hidden("different route with same point count");
    Setup(); At<uintptr_t>(Group + 64) += 4; Hidden("source not owned by actor's spawn group");
    Setup(); At<uint16_t>(Definition + 8) = 2; Hidden("ambiguous spawn group");
    Setup(); At<uintptr_t>(Actor + 2536) = 0; Hidden("missing spawn group");

    Setup();
    constexpr uintptr_t extraActors = 0x150000, extraPaths = 0x250000;
    At<uint32_t>(Actor + 2704) = Packed(extraActors);
    for (unsigned i = 0; i < route::MaxActors - 2; ++i)
        At<uint32_t>(extraActors + 4096 * i + 2704) = Packed(extraActors + 4096 * (i + 1));
    At<uint32_t>(Path + 168) = Packed(extraPaths);
    for (unsigned i = 0; i < route::MaxPaths - 2; ++i)
        At<uint32_t>(extraPaths + 256 * i + 168) = Packed(extraPaths + 256 * (i + 1));
    const uintptr_t lastActor = extraActors + 4096 * (route::MaxActors - 2);
    const uintptr_t lastPath = extraPaths + 256 * (route::MaxPaths - 2);
    At<uintptr_t>(route::PathTail) = g_base + lastPath;
    Values(1, -1, 1, "full supported registry and actor list including the last node");
    auto measure = [](const char* label) {
        LARGE_INTEGER before{}, after{}, frequency{};
        LONGLONG total = 0, peak = 0;
        QueryPerformanceFrequency(&frequency);
        for (int i = 0; i < 100; ++i) {
            QueryPerformanceCounter(&before); Snapshot(); QueryPerformanceCounter(&after);
            const LONGLONG ticks = after.QuadPart - before.QuadPart;
            total += ticks;
            if (ticks > peak) peak = ticks;
        }
        printf("Offline %s: mean %.4f ms, maximum measured %.4f ms (100 observations)\n", label,
            total * 10.0 / frequency.QuadPart, peak * 1000.0 / frequency.QuadPart);
    };
    measure("full lists (192 actors, 96 paths)");
    At<BYTE>(0x717009) = 13;
    measure("other room");
    At<BYTE>(0x717009) = 14;
    DWORD old = 0;
    for (unsigned i = 0; i < route::SampleRegions::Limit; ++i)
        Check(VirtualProtect(reinterpret_cast<void*>(g_base + extraActors + 8192 * i), 4096, PAGE_READONLY, &old),
            "split heap region for budget test");
    Hidden("fragmented lists exhaust the memory-query budget; never publish partial values");
    measure("budget-exhausting fragmentation");
    for (unsigned i = 0; i < route::SampleRegions::Limit; ++i)
        Check(VirtualProtect(reinterpret_cast<void*>(g_base + extraActors + 8192 * i), 4096, PAGE_READWRITE, &old),
            "restore fixture heap permissions");
    At<uint32_t>(lastActor + 2704) = Packed(lastActor + 4096);
    Hidden("one actor over the safety limit");
    At<uint32_t>(lastActor + 2704) = 0;
    At<uint32_t>(lastPath + 168) = Packed(lastPath + 256);
    At<uintptr_t>(route::PathTail) = g_base + lastPath + 256;
    Hidden("one registry entry over the safety limit");
}
}
int main() {
    g_base = reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr, kImageSize, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (!g_base) return 2;
    Run();
    VirtualFree(reinterpret_cast<void*>(g_base), 0, MEM_RELEASE);
    printf("JafarRouteSnapshotTests: %u checks, %u failures\n", checks, failures);
    return failures ? 1 : 0;
}
