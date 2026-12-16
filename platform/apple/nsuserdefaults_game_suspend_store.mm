#import <Foundation/Foundation.h>

#include "nsuserdefaults_game_suspend_store.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <vector>

namespace hills_and_rivers::platform::apple {

std::shared_ptr<engine::GameSuspendPreferenceDataStore>
makeNSUserDefaultsGameSuspendPreferenceDataStore() {
    return std::make_shared<NSUserDefaultsGameSuspendPreferenceDataStore>();
}

namespace {

NSString* makeNSStringKey(std::string_view key) {
    return [[NSString alloc] initWithBytes:key.data()
                                    length:key.size()
                                  encoding:NSUTF8StringEncoding];
}

} // namespace

engine::GameSuspendPreferenceReadResult
NSUserDefaultsGameSuspendPreferenceDataStore::readDataForKey(
    std::string_view key) {
    engine::GameSuspendPreferenceReadResult result{};
    result.status = engine::GameSuspendPreferenceReadStatus::failure;

    @autoreleasepool {
        NSString* preferenceKey = makeNSStringKey(key);
        if (preferenceKey == nil) {
            return result;
        }

        NSData* storedData =
            [[NSUserDefaults standardUserDefaults] dataForKey:preferenceKey];
        if (storedData == nil) {
            result.status = engine::GameSuspendPreferenceReadStatus::not_found;
            return result;
        }

        const NSUInteger length = storedData.length;
        const void* source = storedData.bytes;
        if ((length != 0u && source == nullptr) ||
            static_cast<std::uintmax_t>(length) >
                static_cast<std::uintmax_t>(result.bytes.max_size())) {
            return result;
        }

        result.bytes.resize(static_cast<std::size_t>(length));
        if (length != 0u) {
            std::memcpy(result.bytes.data(), source,
                        static_cast<std::size_t>(length));
        }
        result.status = engine::GameSuspendPreferenceReadStatus::found;
    }

    return result;
}

void NSUserDefaultsGameSuspendPreferenceDataStore::removeObjectForKey(
    std::string_view key) noexcept {
    @autoreleasepool {
        NSString* preferenceKey = makeNSStringKey(key);
        if (preferenceKey != nil) {
            [[NSUserDefaults standardUserDefaults]
                removeObjectForKey:preferenceKey];
        }
    }
}

bool NSUserDefaultsGameSuspendPreferenceDataStore::synchronize() noexcept {
    @autoreleasepool {
        return [[NSUserDefaults standardUserDefaults] synchronize] == YES;
    }
}

} // namespace hills_and_rivers::platform::apple
