#import <Foundation/Foundation.h>

#include "../../platform/apple/nsuserdefaults_game_suspend_store.hpp"

#include <array>
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

namespace {

bool expect(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        return false;
    }
    return true;
}

} // namespace

int main() {
    bool passed = true;
    @autoreleasepool {
        auto store = hills_and_rivers::platform::apple::
            makeNSUserDefaultsGameSuspendPreferenceDataStore();
        passed = expect(store != nullptr,
                        "Apple composition factory returns a shared preference-store owner")
            && passed;
        if (store == nullptr) return 1;
        NSUserDefaults* defaults = [NSUserDefaults standardUserDefaults];

        NSString* nativeKey = [NSString stringWithFormat:
            @"hrm.preference-store.test.%@", [[NSUUID UUID] UUIDString]];
        const std::string key([nativeKey UTF8String]);

        const std::array<std::uint8_t, 7> expected{{
            0x48u, 0x52u, 0x52u, 0x00u, 0x01u, 0x80u, 0xFFu
        }};
        NSData* bytes = [NSData dataWithBytes:expected.data()
                                       length:expected.size()];
        [defaults setObject:bytes forKey:nativeKey];
        (void)[defaults synchronize];

        const auto loaded = store->readDataForKey(key);
        passed = expect(
            loaded.status ==
                hills_and_rivers::engine::GameSuspendPreferenceReadStatus::found,
            "NSUserDefaults NSData value is found") && passed;
        passed = expect(
            loaded.bytes ==
                std::vector<std::uint8_t>(expected.begin(), expected.end()),
            "NSData bytes are copied losslessly, including zero and high-bit bytes")
            && passed;

        store->removeObjectForKey(key);
        (void)store->synchronize();

        const auto missing = store->readDataForKey(key);
        passed = expect(
            missing.status ==
                hills_and_rivers::engine::GameSuspendPreferenceReadStatus::not_found,
            "removeObjectForKey followed by synchronize clears the exact preference")
            && passed;
    }

    if (!passed) return 1;
    std::cout << "[PASS] Apple NSUserDefaults suspend preference adapter\n";
    return 0;
}
