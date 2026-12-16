#pragma once

// Concrete Apple Foundation adapter. Objective-C types remain in the .mm
// implementation; portable code depends only on GameSuspendPreferenceDataStore.

#include "../../core/engine/game_suspend_preference_store.hpp"

#include <memory>

namespace hills_and_rivers::platform::apple {

// Composition helper for Apple application/scene hosts. The returned shared
// owner can be passed directly to GameApplication's lifetime-safe overload.
[[nodiscard]] std::shared_ptr<engine::GameSuspendPreferenceDataStore>
makeNSUserDefaultsGameSuspendPreferenceDataStore();

class NSUserDefaultsGameSuspendPreferenceDataStore final
    : public engine::GameSuspendPreferenceDataStore {
public:
    [[nodiscard]] engine::GameSuspendPreferenceReadResult readDataForKey(
        std::string_view key) override;

    void removeObjectForKey(std::string_view key) noexcept override;

    [[nodiscard]] bool synchronize() noexcept override;
};

} // namespace hills_and_rivers::platform::apple
