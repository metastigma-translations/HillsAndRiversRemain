#pragma once

// Injected access interface for the native outer Game suspend preferences.
// The concrete NSUserDefaults/SDL/platform backend is deliberately external.

#include <cstdint>
#include <string_view>
#include <vector>

namespace hills_and_rivers::engine {

enum class GameSuspendResumeMode : std::int32_t {
    story = 0,
    free_map = 1
};

inline constexpr std::string_view kStoryGameSuspendPreferenceKey{
    "story_suspend_data.dat"};
inline constexpr std::string_view kFreeGameSuspendPreferenceKey{
    "free_suspend_data.dat"};

[[nodiscard]] constexpr std::string_view gameSuspendPreferenceKey(
    GameSuspendResumeMode mode) noexcept {
    switch (mode) {
    case GameSuspendResumeMode::story:
        return kStoryGameSuspendPreferenceKey;
    case GameSuspendResumeMode::free_map:
        return kFreeGameSuspendPreferenceKey;
    }
    return {};
}

enum class GameSuspendPreferenceReadStatus {
    found,
    not_found,
    failure
};

struct GameSuspendPreferenceReadResult {
    GameSuspendPreferenceReadStatus status{
        GameSuspendPreferenceReadStatus::failure};
    std::vector<std::uint8_t> bytes{};
};

// Mirrors NSUserDefaults::dataForKey: at the portable boundary. Implementors
// return the value bytes for the exact key; they must not reinterpret the key
// as a filename or silently synthesize bytes when a value is absent.
class GameSuspendPreferenceDataStore {
public:
    virtual ~GameSuspendPreferenceDataStore() = default;

    [[nodiscard]] virtual GameSuspendPreferenceReadResult readDataForKey(
        std::string_view key) = 0;

    // Mirrors NSUserDefaults::removeObjectForKey:. The caller follows it
    // with synchronize(), only after a successful two-phase Game restore.
    virtual void removeObjectForKey(std::string_view key) noexcept = 0;

    // Mirrors NSUserDefaults::synchronize:. Native clearSuspendSaveData()
    // ignores the returned BOOL, so the portable caller deliberately does too.
    [[nodiscard]] virtual bool synchronize() noexcept = 0;
};

} // namespace hills_and_rivers::engine
