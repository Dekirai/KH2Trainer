#include "FinalUnlockSupport.inl"

// 421D60 reads the sixth saved form record's DWORD for the native Anti-Form roll.
namespace anti_points {
constexpr unsigned SetSlot = 1010, RaiseSlot = 1011, MissionFactorSlot = 1012, ClearSlot = 1016;
constexpr uintptr_t CounterRva = 0x9ACCC0;

bool SavedSora(const TrainerContext& c, const gameplay_state::State& state) {
    return c.sceneReady && state.known && state.role == player_role::Role::Sora &&
        !(state.blockers & (gameplay_state::Loading | gameplay_state::Transition | gameplay_state::NoPlayer)) &&
        At<uint64_t>(progression::SaveRva) == 0x0000003A4A32484BULL &&
        PlayerSave(c) == progression::Character(c, 1);
}

void Snapshot(const TrainerContext& c, const gameplay_state::State& state) {
    if (!SavedSora(c, state)) return;
    const int value = At<int32_t>(CounterRva);
    if (value >= 0) SnapshotValue(SetSlot, value);

    final_unlock::Roll roll{};
    if (final_unlock::Read(c, roll)) {
        SnapshotValue(final_unlock::AttemptsSlot, roll.attempts);
        SnapshotValue(final_unlock::ThresholdSlot, roll.threshold);
        SnapshotValue(final_unlock::BoostSlot, fmaxf(0, roll.next - roll.threshold));
    }

    // 3A3950 returns one without a mission, otherwise one byte from the mission resource.
    const auto mission = At<uintptr_t>(mission_features::kMission);
    if (!mission) { SnapshotValue(MissionFactorSlot, 1); return; }
    if (mission != c.base + mission_features::kStorage) return;
    const auto resource = mission_features::Field<uintptr_t>(mission, 8);
    if (resource == At<uintptr_t>(mission_features::kDescriptor) && mission_features::Range(resource, 15))
        SnapshotValue(MissionFactorSlot, mission_features::Field<BYTE>(resource, 14));
}

void Handle(const TrainerContext& c, const gameplay_state::State& state, unsigned slot, const double args[8], TrainerResult& result) {
    const bool set = slot == SetSlot;
    if (!set && slot != RaiseSlot && slot != ClearSlot && slot != final_unlock::BoostSlot) {
        result = {2, L"Unknown Drive point action."}; return;
    }
    result = {2, L"Choose whole Anti Points from 0 to 10. Drive point actions take no arguments."};
    if (set && !IsInteger(args[0], 0, 10)) return;
    for (unsigned i = set ? 1 : 0; i < 8; ++i) if (args[i] != 0) return;

    result = {3, L"Drive point actions require a loaded save and living, controllable base Sora outside a Drive transition or game over."};
    if (!state.controllable || state.form != 0 || !SavedSora(c, state) || At<BYTE>(0x9ACDD4) != 0 ||
        drive_features::queue.phase != drive_features::Idle ||
        At<uintptr_t>(rescue_features::GameOverRva)) return;

    if (slot == final_unlock::BoostSlot) {
        final_unlock::Roll roll{};
        if (!final_unlock::Read(c, roll) || roll.next <= roll.threshold ||
            !Writable(reinterpret_cast<void*>(c.base + final_unlock::AttemptsRva), sizeof(int32_t))) {
            result = {3, L"An eligible, unowned Final Form with a higher next roll threshold is required."}; return;
        }
        At<int32_t>(final_unlock::AttemptsRva) = roll.attempts + 1;
        result = {0, L"Advanced the pending Final Form roll by one step. Saving can retain it."}; return;
    }
    if (!Writable(reinterpret_cast<void*>(c.base + CounterRva), sizeof(int32_t))) return;
    // Inspect the current counter during dispatch, including changes since the last publication.
    auto& value = At<int32_t>(CounterRva);
    if (value < 0) { result = {3, L"The saved Anti Points value is invalid."}; return; }
    if (slot == RaiseSlot && value >= 10) { result = {3, L"Sora already has at least 10 Anti Points."}; return; }
    if (slot == ClearSlot && value < 5) { result = {3, L"The ordinary Anti Points tier is already at its minimum."}; return; }
    value = slot == RaiseSlot ? 10 : static_cast<int32_t>(args[0]);
    result = {0, L"Anti Points updated. The next eligible native roll uses this value. Saving can retain it."};
}
}
