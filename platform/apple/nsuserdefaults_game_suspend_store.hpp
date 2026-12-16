#pragma once

// Concrete Apple Foundation adapter. Objective-C types remain in the .mm
// implementation; portable code depends only on GameSuspendPreferenceDataStore.

#include "../../core/engine/game_suspend_preference_store.hpp"

namespace hills_and_rivers::platform::apple {

class NSUserDefaultsGameSuspendPreferenceDataStore final
    : public engine::GameSuspendPreferenceDataStore {
public:
    [[nodiscard]] engine::GameSuspendPreferenceReadResult readDataForKey(
        std::string_view key) override;

    void removeObjectForKey(std::string_view key) noexcept override;

    [[nodiscard]] bool synchronize() noexcept override;
};

} // namespace hills_and_rivers::platform::apple
