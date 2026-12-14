// Called only for a loaded Sora save. Item 29 switches this record from
// the pre-unlock roll count to Final Form experience.
namespace final_unlock {
constexpr unsigned AttemptsSlot = 1021, ThresholdSlot = 1022, BoostSlot = 1023;
constexpr uintptr_t AttemptsRva = 0x9ACC88;
constexpr uintptr_t StoryWordRva = 0x9AB788;  // 39A980 reads flag 0x4842.
constexpr unsigned StoryMask = 1u << 2;

struct Roll {
    int attempts;
    float threshold, next;
};

bool Read(const TrainerContext& c, Roll& roll) {
    if (!(At<uint32_t>(StoryWordRva) & StoryMask)) return false;
    progression::ItemTable items{};
    if (!progression::Items(c, items)) return false;
    const BYTE* item = progression::FindItem(items, 29);
    if (!item || item[2] != 21 || !(item[3] & 1)) return false;
    const unsigned bit = progression::ItemSlot(item);
    const unsigned capacity = (progression::Experience - progression::Unique) * 8;
    if (bit >= capacity || (At<BYTE>(progression::SaveRva + progression::Unique + bit / 8) & (1u << (bit % 8)))) return false;

    const int count = At<int32_t>(AttemptsRva);
    const auto parameters = At<uintptr_t>(0x2AE5760);
    if (count < 0 || !rescue_features::Range(parameters, 164)) return false;
    const float base = rescue_features::Field<float>(parameters, 152);
    const float growth = rescue_features::Field<float>(parameters, 156);
    const float cap = rescue_features::Field<float>(parameters, 160);
    if (!isfinite(base) || !isfinite(growth) || !isfinite(cap) || base <= 0 || growth <= 0 || cap < 0 || cap > 100) return false;
    const auto threshold = [&](int n) {
        return fminf(cap, base * powf(growth, static_cast<float>(n)));
    };
    roll = {count, threshold(count), count == INT_MAX ? threshold(count) : threshold(count + 1)};
    return true;
}
}
